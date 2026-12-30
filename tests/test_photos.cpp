// Tests of the profile photos (src/services/photos): which photo wins between this PC, the server
// and Discord, and what is accepted from the server. The pictures are fake: a few letters.
#include "MemoryStorage.h"
#include "TempDir.h"
#include "hurbex/photos/ProfilePhotos.h"

#include <catch2/catch_test_macros.hpp>

#include <fstream>
#include <iterator>
#include <map>

using namespace hurbex;
using hurbex::test::MemoryStorage;
using hurbex::test::TempDir;

namespace {

std::string read(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// "Decodes" by copying; a text with "bad" in it is not a picture.
struct FakeImages final : IPhotoImages {
    int rounds = 0;
    bool makePhoto(const std::filesystem::path& picture, const std::filesystem::path& jpeg) override {
        const std::string text = read(picture);
        std::ofstream(jpeg, std::ios::binary) << "\xFF\xD8\xFF" << text;
        return !text.empty() && text.find("bad") == std::string::npos;
    }
    bool makeRound(const std::filesystem::path& jpeg, const std::filesystem::path& round, int size) override {
        ++rounds;
        std::ofstream(round, std::ios::binary) << size;
        return read(jpeg).find("bad") == std::string::npos;
    }
};

// Not a real SHA-256: 32 bytes that depend on the text, enough here.
std::string sha(std::string_view text) {
    std::string out(32, '\0');
    for (std::size_t i = 0; i < text.size(); ++i) {
        out[i % 16] = static_cast<char>(out[i % 16] * 31 + text[i]);
    }
    return out;
}
std::string hashOf(const std::string& jpeg) {
    std::string out;
    const std::string bytes = sha(jpeg);
    for (std::size_t i = 0; i < 16; ++i) {
        out += "0123456789abcdef"[static_cast<unsigned char>(bytes[i]) >> 4];
        out += "0123456789abcdef"[static_cast<unsigned char>(bytes[i]) & 15];
    }
    return out;
}
std::string jpeg(const std::string& text) { return "\xFF\xD8\xFF" + text; }

// One Hurbex: its storage and its folder. The server is shared by several (two PCs).
struct Server {
    std::map<FriendId, std::string> photos; // JPEG; empty = taken away
    bool reachable = true;
    int asked = 0, sent = 0;
};

struct Pc {
    TempDir dir;
    MemoryStorage storage;
    FakeImages images;
    Server& server;
    FriendId me;
    std::string discord;
    std::vector<std::string> downloads;
    FriendsState state;
    std::unique_ptr<ProfilePhotos> photos;

    explicit Pc(Server& s, FriendId account = "me") : server(s), me(std::move(account)) { open(); }
    void open() {
        photos = std::make_unique<ProfilePhotos>(images, storage, dir.path() / "photos", PhotoLinks{
            .run = [](std::function<void()> work, std::function<void()> done) { work(); done(); },
            .sha256 = sha,
            .send = [this](const std::string& bytes, std::function<void(std::string)> done) {
                if (server.reachable) {
                    ++server.sent;
                    server.photos[me] = bytes;
                }
                done(server.reachable ? "" : "offline");
            },
            .ask = [this](const std::vector<FriendId>& who, std::function<void(std::optional<std::vector<OnlinePhoto>>)> done) {
                ++server.asked;
                if (!server.reachable) {
                    done(std::nullopt);
                    return;
                }
                std::vector<OnlinePhoto> all;
                for (const auto& id : who) {
                    if (const auto it = server.photos.find(id); it != server.photos.end() && !it->second.empty()) {
                        all.push_back({id, hashOf(it->second), it->second});
                    }
                }
                done(all);
            },
            .download = [this](const std::string& url, std::function<void(std::string)> done) {
                downloads.push_back(url);
                done("from " + url);
            },
            .discordPhotos = "https://discord/",
        });
    }
    // The server answers: what it says of me and of my friends.
    void sync() {
        state.link = FriendsLink::Ready;
        state.myPhoto.reset();
        if (const auto it = server.photos.find(me); it != server.photos.end()) {
            state.myPhoto = it->second.empty() ? "" : hashOf(it->second);
        }
        for (auto& f : state.friends) {
            const auto it = server.photos.find(f.id);
            f.photo = it == server.photos.end() || it->second.empty() ? "" : hashOf(it->second);
        }
        photos->update(state, me, discord);
    }
    void signOut() {
        state = {};
        state.link = FriendsLink::SignedOut;
        photos->update(state, "", "");
    }
    bool choose(const std::string& text) {
        dir.write("picture.png", text);
        bool good = false;
        photos->choose(dir.path() / "picture.png", [&](bool ok) { good = ok; });
        return good;
    }
    [[nodiscard]] bool shows(const std::string& text) const {
        return photos->mine() == dir.path() / "photos" / (hashOf(jpeg(text)) + "-me.tga") && std::filesystem::exists(photos->mine());
    }
    [[nodiscard]] std::size_t files() const {
        return static_cast<std::size_t>(std::distance(std::filesystem::directory_iterator(dir.path() / "photos"), {}));
    }
};

} // namespace

TEST_CASE("Photos: without an account, a photo is chosen, kept, changed and removed") {
    Server server;
    Pc pc(server);
    CHECK(pc.photos->mine().empty());
    CHECK_FALSE(pc.choose("bad file"));
    CHECK(pc.photos->mine().empty());
    CHECK(pc.choose("cat"));
    CHECK(pc.shows("cat"));
    pc.open(); // Hurbex closed and opened again
    CHECK(pc.shows("cat"));
    CHECK(pc.choose("dog"));
    CHECK(pc.shows("dog"));
    CHECK(pc.files() == 2); // the photo and its disc: nothing left of the cat
    CHECK_FALSE(pc.choose("bad again"));
    CHECK(pc.shows("dog")); // the last good one stays
    pc.photos->remove();
    CHECK(pc.photos->mine().empty());
    CHECK(pc.files() == 0);
    CHECK(server.sent == 0);
}

TEST_CASE("Photos: chosen before the account, it goes there; the last change wins on two PCs") {
    Server server;
    Pc first(server);
    first.choose("cat");
    first.sync();
    CHECK(server.photos["me"] == jpeg("cat"));

    Pc second(server); // another PC of the same player
    second.sync();
    CHECK(second.shows("cat"));
    CHECK(server.sent == 1); // received, not sent back
    second.choose("dog");
    CHECK(server.photos["me"] == jpeg("dog"));
    first.sync();
    CHECK(first.shows("dog"));
    first.photos->remove();
    CHECK(server.photos["me"].empty());
    second.sync();
    CHECK(second.photos->mine().empty());
    CHECK(server.sent == 3);
}

TEST_CASE("Photos: chosen while offline, sent later") {
    Server server;
    Pc pc(server);
    pc.sync();
    server.reachable = false;
    pc.choose("cat");
    CHECK(pc.shows("cat"));
    CHECK(server.photos.empty());
    server.reachable = true;
    pc.sync();
    CHECK(server.photos["me"] == jpeg("cat"));
}

TEST_CASE("Photos: another account on the same PC never receives the photo of the first one") {
    Server server;
    Pc pc(server);
    pc.choose("cat");
    pc.sync();
    pc.signOut();
    CHECK(pc.shows("cat")); // the profile of this PC keeps it
    pc.me = "other";
    pc.sync();
    CHECK_FALSE(server.photos.contains("other"));
    CHECK(pc.photos->mine().empty());
}

TEST_CASE("Photos: after the account is deleted, the photo stays on the PC and goes to the next account") {
    Server server;
    Pc pc(server);
    pc.choose("cat");
    pc.sync();
    server.photos.clear();
    pc.signOut();
    pc.photos->accountDeleted();
    CHECK(pc.shows("cat"));
    pc.me = "again";
    pc.sync();
    CHECK(pc.shows("cat"));
    CHECK(server.photos["again"] == jpeg("cat"));
}

TEST_CASE("Photos: the one of Discord comes by itself, and never against the player") {
    Server server;
    Pc pc(server);
    pc.discord = "https://elsewhere/a.png";
    pc.sync();
    CHECK(pc.downloads.empty()); // only from Discord
    pc.discord = "https://discord/a.png";
    pc.sync();
    CHECK(pc.shows("from https://discord/a.png"));
    CHECK(server.photos["me"] == jpeg("from https://discord/a.png"));
    pc.sync();
    CHECK(pc.downloads.size() == 1);

    pc.discord = "https://discord/b.png"; // changed on Discord
    pc.sync();
    CHECK(pc.shows("from https://discord/b.png"));

    SECTION("a photo chosen by the player stays") {
        pc.choose("cat");
        pc.discord = "https://discord/c.png";
        pc.sync();
        CHECK(pc.shows("cat"));
    }
    SECTION("taken away, it does not come back, here or on another PC") {
        pc.photos->remove();
        pc.discord = "https://discord/c.png";
        pc.sync();
        CHECK(pc.photos->mine().empty());
        Pc second(server);
        second.discord = "https://discord/c.png";
        second.sync();
        CHECK(second.photos->mine().empty());
        CHECK(second.downloads.empty());
    }
}

TEST_CASE("Photos: the friends' ones are asked once, checked, and forgotten with the friend") {
    Server server;
    Pc pc(server);
    server.photos = {{"aya", jpeg("aya")}, {"bob", jpeg("bad bob")}};
    pc.state.friends = {{.id = "aya", .name = "aya"}, {.id = "bob", .name = "bob"}, {.id = "cleo", .name = "cleo"}};
    int changes = 0;
    pc.photos->onChanged([&] { ++changes; });
    pc.sync();
    CHECK(std::filesystem::exists(pc.photos->of("aya")));
    CHECK(pc.photos->of("bob").empty()); // cannot be read: the initials
    CHECK(pc.photos->of("cleo").empty());
    CHECK(changes == 1);
    pc.sync();
    CHECK(server.asked == 1); // neither the good one nor the bad one again

    pc.open(); // from the disk
    pc.sync();
    CHECK_FALSE(pc.photos->of("aya").empty());

    // A name of file made up by the server, or a photo that is not the one announced: refused.
    pc.state.friends[2].photo = "../../evil";
    pc.photos->update(pc.state, "me", "");
    CHECK(pc.photos->of("cleo").empty());
    pc.state.friends[2].photo = std::string(32, 'a');
    server.photos["cleo"] = jpeg("another");
    pc.photos->update(pc.state, "me", "");
    CHECK(pc.photos->of("cleo").empty());

    FriendsState offline = pc.state;
    offline.link = FriendsLink::Offline;
    pc.photos->update(offline, "me", "");
    CHECK_FALSE(pc.photos->of("aya").empty()); // still shown

    pc.signOut();
    CHECK(pc.photos->of("aya").empty());
    CHECK(pc.files() == 0);
}

TEST_CASE("Photos: many friends are asked 20 at a time") {
    Server server;
    Pc pc(server);
    for (int i = 0; i < 45; ++i) {
        const std::string id = "friend" + std::to_string(i);
        server.photos[id] = jpeg(id);
        pc.state.friends.push_back({.id = id, .name = id});
    }
    pc.sync();
    CHECK(server.asked == 3);
    CHECK(pc.files() == 45);
}
