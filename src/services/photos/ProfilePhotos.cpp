#include "hurbex/photos/ProfilePhotos.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <memory>
#include <system_error>
#include <utility>

namespace hurbex {
namespace {

constexpr const char* kPhoto = "profile.photo";           // the fingerprint; empty = none
constexpr const char* kFrom = "profile.photo_from";       // "player" (chosen or taken away), "discord:<address>"
constexpr const char* kAgreed = "profile.photo_agreed";   // "<account>:<fingerprint>": the last one the server had too
constexpr const char* kJpeg = ".jpg", * kRound = ".tga", * kMyRound = "-me.tga";
constexpr std::size_t kAskedAtOnce = 20, kLargestPhoto = 40960;

std::string readAll(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

bool writeAll(const std::filesystem::path& file, const std::string& bytes) {
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    return static_cast<bool>(out.flush());
}

// It becomes the name of a file: exactly 32 letters of a hexadecimal number, nothing else.
bool isFingerprint(std::string_view text) {
    return text.size() == 32 && std::ranges::all_of(text, [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}

std::string fingerprint(const std::string& sha) {
    std::string out;
    for (std::size_t i = 0; i < 16 && i < sha.size(); ++i) {
        const auto byte = static_cast<unsigned char>(sha[i]);
        out += "0123456789abcdef"[byte >> 4U];
        out += "0123456789abcdef"[byte & 15U];
    }
    return out;
}

} // namespace

ProfilePhotos::ProfilePhotos(IPhotoImages& images, IStorage& storage, std::filesystem::path folder, PhotoLinks links)
    : images_(images), storage_(storage), folder_(std::move(folder)), links_(std::move(links)), mine_(setting(kPhoto)) {
    std::error_code ec;
    if (!isFingerprint(mine_) || !std::filesystem::exists(file(mine_, kMyRound), ec)) {
        mine_.clear(); // the files were deleted by hand: the initials
    }
}

std::filesystem::path ProfilePhotos::file(const std::string& hash, const char* end) const { return folder_ / (hash + end); }
std::string ProfilePhotos::setting(const char* key) const { return storage_.setting(key).value_or(""); }

std::filesystem::path ProfilePhotos::mine() const { return mine_.empty() ? std::filesystem::path() : file(mine_, kMyRound); }

std::filesystem::path ProfilePhotos::of(const FriendId& who) const {
    const auto it = of_.find(who);
    return it != of_.end() && here_.contains(it->second) ? file(it->second, kRound) : std::filesystem::path();
}

void ProfilePhotos::changed() const {
    for (const auto& listener : listeners_) {
        listener();
    }
}

// ---------- The player's own photo ----------

void ProfilePhotos::choose(const std::filesystem::path& picture, std::function<void(bool)> done) {
    make([this, picture](const std::filesystem::path& jpeg) { return images_.makePhoto(picture, jpeg); }, "player", std::move(done));
}

void ProfilePhotos::remove() {
    ++making_; // one being made is no longer wanted
    take("", "player");
    settle();
}

void ProfilePhotos::accountDeleted() { storage_.setSetting(kAgreed, ""); }

void ProfilePhotos::make(std::function<bool(const std::filesystem::path&)> prepare, std::string from, std::function<void(bool)> done) {
    auto hash = std::make_shared<std::string>();
    ++beingMade_;
    links_.run(
        [this, prepare = std::move(prepare), hash] {
            std::error_code ec;
            std::filesystem::create_directories(folder_, ec);
            const auto fresh = folder_ / "new.jpg";
            if (prepare(fresh)) {
                const std::string name = fingerprint(links_.sha256(readAll(fresh)));
                if (isFingerprint(name) && images_.makeRound(fresh, file(name, kMyRound), kMySize)) {
                    std::filesystem::rename(fresh, file(name, kJpeg), ec);
                    if (!ec) {
                        *hash = name;
                    }
                }
            }
            std::filesystem::remove(fresh, ec);
        },
        [this, hash, from = std::move(from), done = std::move(done), number = ++making_] {
            --beingMade_;
            if (number != making_) {
                done(true); // another one was chosen meanwhile: this one is dropped
            } else {
                if (!hash->empty()) {
                    take(*hash, from);
                }
                done(!hash->empty());
            }
            tidy();
            settle();
        });
}

void ProfilePhotos::take(const std::string& hash, const std::string& from) {
    mine_ = hash;
    storage_.setSetting(kPhoto, hash);
    storage_.setSetting(kFrom, from);
    tidy();
    changed();
}

void ProfilePhotos::settle() {
    if (settling_ || !state_ || state_->link != FriendsLink::Ready || account_.empty() || !links_.send) {
        return;
    }
    const std::string server = state_->myPhoto.value_or("");
    const std::string agreed = setting(kAgreed);
    const bool sameAccount = agreed.starts_with(account_ + ":");
    if (mine_ != server) {
        // Which of the two is the newer one? The last photo both had says which side moved.
        // A photo already there for an account new to this PC, or another account than the last
        // time: the server's. Otherwise the photo chosen here goes to the new account.
        const std::string before = sameAccount                          ? agreed.substr(account_.size() + 1)
                                   : !agreed.empty() || !server.empty() ? mine_
                                                                        : server;
        if (mine_ != before) {
            if (sendRefused_ == "=" + mine_) {
                return;
            }
            settling_ = true;
            auto jpeg = std::make_shared<std::string>();
            links_.run([this, jpeg, path = mine_.empty() ? std::filesystem::path() : file(mine_, kJpeg)] {
                *jpeg = path.empty() ? std::string() : readAll(path);
            }, [this, jpeg, hash = mine_, account = account_] {
                if (account != account_ || hash != mine_) {
                    settling_ = false;
                    settle();
                    return;
                }
                links_.send(*jpeg, [this, hash, account](const std::string& error) {
                    settling_ = false;
                    if (error.empty()) {
                        storage_.setSetting(kAgreed, account + ":" + hash);
                        if (account == account_ && state_) {
                            state_->myPhoto = hash;
                        }
                    } else if (error != "offline") {
                        sendRefused_ = "=" + hash; // not again and again
                    } else {
                        return; // with the next answer of the server
                    }
                    settle();
                });
            });
            return;
        }
        if (server.empty()) {
            storage_.setSetting(kAgreed, account_ + ":");
            take("", state_->myPhoto ? "player" : "");
        } else {
            if (!isFingerprint(server) || refused_.contains(server)) {
                return;
            }
            settling_ = true;
            links_.ask({account_}, [this, server, account = account_](const std::optional<std::vector<OnlinePhoto>>& photos) {
                if (!photos || account != account_) {
                    settling_ = false;
                    return;
                }
                const auto it = std::ranges::find(*photos, server, &OnlinePhoto::hash);
                if (it == photos->end() || it->jpeg.size() > kLargestPhoto || fingerprint(links_.sha256(it->jpeg)) != server) {
                    refused_.insert(server);
                    settling_ = false;
                    return;
                }
                make([jpeg = it->jpeg](const std::filesystem::path& to) { return writeAll(to, jpeg); }, "player", [this, server, account](bool ok) {
                    settling_ = false;
                    if (ok) {
                        storage_.setSetting(kAgreed, account + ":" + server);
                    } else {
                        refused_.insert(server);
                    }
                });
            });
            return;
        }
    }
    if (agreed != account_ + ":" + mine_) {
        storage_.setSetting(kAgreed, account_ + ":" + mine_);
        if (!sameAccount && !agreed.empty() && !state_->myPhoto) {
            storage_.setSetting(kFrom, ""); // what the last account decided does not count for this one
        }
    }
    // The photo of Discord, when nobody decided anything, or when it changed there.
    const std::string from = setting(kFrom);
    const bool fromDiscord = from.starts_with("discord:");
    if (discordPhoto_.empty() || links_.discordPhotos.empty() || !discordPhoto_.starts_with(links_.discordPhotos) || !links_.download ||
        discordTried_ == discordPhoto_ || from == "player" || from == "discord:" + discordPhoto_ || (!fromDiscord && state_->myPhoto)) {
        return;
    }
    discordTried_ = discordPhoto_;
    links_.download(discordPhoto_, [this, url = discordPhoto_, number = making_](const std::string& bytes) {
        if (bytes.empty() || url != discordPhoto_ || number != making_) {
            return; // signed out, or the player chose one meanwhile
        }
        make([this, bytes](const std::filesystem::path& jpeg) {
            const auto raw = folder_ / "discord.tmp";
            const bool ok = writeAll(raw, bytes) && images_.makePhoto(raw, jpeg);
            std::error_code ec;
            std::filesystem::remove(raw, ec);
            return ok;
        }, "discord:" + url, [](bool) {});
    });
}

// ---------- The photos of the friends ----------

void ProfilePhotos::update(const FriendsState& state, const FriendId& account, const std::string& discordPhoto) {
    account_ = account;
    discordPhoto_ = discordPhoto;
    if (state.link != FriendsLink::Ready && state.link != FriendsLink::SignedOut) {
        if (state_) {
            state_->link = state.link; // the photos already here stay
        }
        return;
    }
    state_ = FriendsState{};
    state_->link = state.link;
    state_->myPhoto = state.myPhoto;
    std::map<FriendId, std::string> now;
    if (state.link == FriendsLink::Ready) {
        for (const auto& group : state.groups) {
            for (const auto& member : group.members) {
                now[member.id] = member.photo;
            }
        }
        for (const auto& f : state.friends) {
            now[f.id] = f.photo;
        }
        std::erase_if(now, [](const auto& entry) { return !isFingerprint(entry.second); });
    }
    if (!looked_ || now != of_) {
        of_ = std::move(now);
        tidy();
    }
    askMissing();
    settle();
}

void ProfilePhotos::askMissing() {
    if (asking_ || !looked_ || !links_.ask || !state_ || state_->link != FriendsLink::Ready) {
        return;
    }
    std::vector<FriendId> who;
    for (const auto& [id, hash] : of_) {
        if (who.size() < kAskedAtOnce && !here_.contains(hash) && !refused_.contains(hash)) {
            who.push_back(id);
        }
    }
    if (who.empty()) {
        return;
    }
    asking_ = true;
    links_.ask(who, [this, who](const std::optional<std::vector<OnlinePhoto>>& photos) {
        if (!photos) {
            asking_ = false; // with the next answer of the server
            return;
        }
        // Whatever does not come right this time is not asked again before the photo changes.
        std::set<std::string> wanted;
        for (const auto& id : who) {
            if (const auto it = of_.find(id); it != of_.end()) {
                wanted.insert(it->second);
            }
        }
        auto made = std::make_shared<std::set<std::string>>();
        links_.run([this, photos = *photos, wanted, made] {
            std::error_code ec;
            std::filesystem::create_directories(folder_, ec);
            const auto raw = folder_ / "friend.tmp";
            for (const auto& photo : photos) {
                if (wanted.contains(photo.hash) && photo.jpeg.size() <= kLargestPhoto && photo.jpeg.starts_with("\xFF\xD8\xFF") &&
                    fingerprint(links_.sha256(photo.jpeg)) == photo.hash && writeAll(raw, photo.jpeg) &&
                    images_.makeRound(raw, file(photo.hash, kRound), kFriendSize)) {
                    made->insert(photo.hash);
                }
            }
            std::filesystem::remove(raw, ec);
        }, [this, wanted, made] {
            asking_ = false;
            here_.insert(made->begin(), made->end());
            std::ranges::set_difference(wanted, *made, std::inserter(refused_, refused_.end()));
            if (!made->empty()) {
                changed();
            }
            askMissing(); // the next ones
        });
    });
}

void ProfilePhotos::tidy() {
    if (beingMade_ > 0) {
        return; // its files have no owner yet: afterwards
    }
    std::set<std::string> keep; // names of files
    if (!mine_.empty()) {
        keep = {mine_ + kJpeg, mine_ + kMyRound};
    }
    for (const auto& [id, hash] : of_) {
        keep.insert(hash + kRound);
    }
    auto found = std::make_shared<std::set<std::string>>();
    links_.run([folder = folder_, keep, found] {
        std::error_code ec;
        std::vector<std::filesystem::path> old;
        for (const auto& entry : std::filesystem::directory_iterator(folder, ec)) {
            const std::string name = entry.path().filename().string();
            if (keep.contains(name)) {
                if (name.size() == 36 && name.ends_with(kRound)) {
                    found->insert(name.substr(0, 32));
                }
            } else if (name.size() >= 36 && isFingerprint(std::string_view(name).substr(0, 32))) {
                old.push_back(entry.path());
            }
        }
        for (const auto& path : old) {
            std::filesystem::remove(path, ec);
        }
    }, [this, found] {
        const bool first = !looked_;
        looked_ = true;
        here_ = *found;
        if (first && !here_.empty()) {
            changed();
        }
        askMissing();
    });
}

} // namespace hurbex
