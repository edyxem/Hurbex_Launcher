#include "hurbex/social/OnlineFriends.h"

#include "FriendsJson.h"
#include "Outbox.h"
#include "hurbex/core/FriendsRules.h"

#include <algorithm>
#include <random>
#include <tuple>
#include <utility>

namespace hurbex {
namespace {

using namespace friends_json;
using std::chrono::seconds;

constexpr seconds kUsualPace{20};
constexpr seconds kFirstRetry{10}, kLongestRetry{300}; // the network is down: less and less often
constexpr seconds kBreath{30};                         // messages written too fast wait this long
constexpr seconds kUnavailableRetry{600};
constexpr seconds kWithoutServer{60}; // the server of Hurbex does not answer: done without it meanwhile

// A text answer of a function: "asked" (with its quotes) -> asked.
std::string wordOf(const HttpResponse& response) {
    const Doc doc = parse(response.body);
    const char* text = doc ? yyjson_get_str(yyjson_doc_get_root(doc.get())) : nullptr;
    return text != nullptr ? text : "";
}

// Base64: how the pictures travel inside JSON.
constexpr std::string_view kLetters = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

std::string toBase64(const std::string& bytes) {
    std::string out;
    out.reserve((bytes.size() + 2) / 3 * 4);
    for (std::size_t i = 0; i < bytes.size(); i += 3) {
        const auto at = [&](std::size_t n) { return n < bytes.size() ? static_cast<unsigned>(static_cast<unsigned char>(bytes[n])) : 0U; };
        const unsigned three = (at(i) << 16U) | (at(i + 1) << 8U) | at(i + 2);
        out += kLetters[three >> 18U];
        out += kLetters[(three >> 12U) & 63U];
        out += i + 1 < bytes.size() ? kLetters[(three >> 6U) & 63U] : '=';
        out += i + 2 < bytes.size() ? kLetters[three & 63U] : '=';
    }
    return out;
}

std::string fromBase64(const std::string& text) {
    std::string out;
    unsigned held = 0;
    int bits = 0;
    for (const char c : text) {
        const auto value = kLetters.find(c);
        if (value == std::string_view::npos) {
            continue; // the ends of lines, and the "=" at the end
        }
        held = ((held << 6U) | static_cast<unsigned>(value)) & 0xFFFFFFU;
        if ((bits += 6) >= 8) {
            bits -= 8;
            out += static_cast<char>((held >> static_cast<unsigned>(bits)) & 0xFFU);
        }
    }
    return out;
}

FriendMessage::Answer answerOf(const std::string& word) {
    return word.empty()      ? FriendMessage::Answer::Waiting
           : word == "join"  ? FriendMessage::Answer::Accepted
           : word == "later" ? FriendMessage::Answer::Later
                             : FriendMessage::Answer::Declined;
}
const char* wordFor(FriendMessage::Answer answer) {
    return answer == FriendMessage::Answer::Accepted ? "join" : answer == FriendMessage::Answer::Later ? "later" : "no";
}

bool good(const HttpResponse& r) { return r.status >= 200 && r.status < 300; }
// Worth another try later: no network, the server in trouble or too busy, a sign-in to renew.
bool passing(const HttpResponse& r) {
    return r.status == 0 || r.status >= 500 || r.status == 401 || r.status == 408 || r.status == 429;
}

// The server of Hurbex did not do it, and never will: not there, too old to know this request, or
// stopped by its host (the free quota of the day). Hurbex does it without it. When it may have
// done it (an answer lost on the way), no: the same group would be made twice.
bool serverAway(const HttpResponse& r) {
    if (r.status == 0) {
        return !r.unsure;
    }
    const Doc doc = parse(r.body);
    const std::string word = doc ? textOf(yyjson_doc_get_root(doc.get()), "error") : std::string(); // its own refusals have one
    return !good(r) && (word.empty() || word == "not_found");
}

// More than a player does by hand (supabase/migrations/…_limits.sql): nothing was done.
bool tooFast(const HttpResponse& r) { return r.status == 429; }
// Why something was not done: the text of a toast ("friends." + key)…
const char* problem(const HttpResponse& r) { return tooFast(r) ? "too_fast" : passing(r) ? "action_offline" : "action_failed"; }
// …or the answer for the screen that asked: "" = done.
std::string answerFor(const HttpResponse& r) { return good(r) ? "" : passing(r) && !tooFast(r) ? "offline" : problem(r); }

// The texts and the invitations of a friend are in two tables, each with its own numbers. Here
// they are lines of the same conversation, so: even numbers for the texts, odd for the invitations.
std::int64_t textId(std::int64_t id) { return id * 2; }
std::int64_t inviteId(std::int64_t id) { return id * 2 + 1; }
std::int64_t serverId(std::int64_t id) { return id / 2; }

template <typename Message>
void inOrder(std::vector<Message>& messages) {
    std::ranges::sort(messages, {}, [](const Message& m) { return std::tuple(m.at, m.id); });
}

// Adds a message received, unless it is already there (the server sends the last ones twice).
template <typename Message>
void addOnce(std::vector<Message>& messages, Message message) {
    if (std::ranges::find(messages, message.id, &Message::id) == messages.end()) {
        messages.push_back(std::move(message));
    }
}

std::string randomKey() {
    std::random_device random;
    std::string key;
    for (int i = 0; i < 32; ++i) {
        key += "0123456789abcdef"[random() % 16];
    }
    return key;
}

} // namespace

OnlineFriends::OnlineFriends(INetwork& network, AccountService& accounts, OnlineFriendsConfig config)
    : network_(network), accounts_(accounts), config_(std::move(config)), outbox_(std::make_unique<Outbox>(config_.storage)) {
    if (!config_.newKey) {
        config_.newKey = randomKey;
    }
    server_.link = state_.link = FriendsLink::Connecting; // until sync() is called
}

OnlineFriends::~OnlineFriends() = default; // here, where Outbox is known

// ---------- Talking to the server ----------

void OnlineFriends::withAnswer(Then then, bool quietly,
                               std::function<void(const std::string&, std::function<void(HttpResponse)>)> ask) {
    // On the network thread `this` is only carried, never used: it may be gone. `back` returns to
    // the UI thread, and looks there if it still lives.
    auto back = [this, alive = std::weak_ptr<int>(alive_), onUi = config_.onUi, then = std::move(then), quietly](HttpResponse r) {
        onUi([this, alive, then, r = std::move(r)] {
            if (!alive.expired()) {
                then(r);
            }
        }, quietly);
    };
    accounts_.withToken([ask = std::move(ask), back = std::move(back)](const std::string& token, AccountError error) {
        if (token.empty()) {
            back({error == AccountError::WrongCredentials ? 401 : 0, {}});
            return;
        }
        ask(token, back);
    });
}

void OnlineFriends::call(const std::string& function, std::string body, Then then, bool quietly) {
    withAnswer(std::move(then), quietly,
               [&network = network_, url = config_.baseUrl + "/rest/v1/rpc/" + function, key = config_.anonKey,
                body = std::move(body)](const std::string& token, std::function<void(HttpResponse)> back) {
        network.post(url, {{"apikey", key}, {"Authorization", "Bearer " + token}, {"Content-Type", "application/json"}}, body, std::move(back));
    });
}

void OnlineFriends::toServer(Verb verb, const std::string& route, std::string body, Then then) {
    withAnswer(std::move(then), false,
               [&network = network_, verb, url = config_.serverUrl + "/v1/" + route, body = std::move(body)](
                   const std::string& token, std::function<void(HttpResponse)> back) {
        (network.*verb)(url, {{"Authorization", "Bearer " + token}, {"Content-Type", "application/json"}}, body, std::move(back));
    });
}

void OnlineFriends::through(const std::string& route, const std::string& function, std::string body, Then then) {
    if (config_.serverUrl.empty() || config_.now() < withoutServerUntil_) {
        call(function, std::move(body), std::move(then));
        return;
    }
    toServer(&INetwork::post, route, body, [this, function, body, then = std::move(then)](const HttpResponse& r) {
        if (!serverAway(r)) {
            then(r);
            return;
        }
        if (r.status == 0) {
            withoutServerUntil_ = config_.now() + kWithoutServer; // no use waiting for it at each message
        }
        call(function, body, then);
    });
}

OnlineFriends::Then OnlineFriends::thenSync(Done done, const char* refused) {
    return [this, refused, done = std::move(done)](const HttpResponse& r) {
        if (done) {
            done(good(r) ? "" : r.status == 403 ? refused : problem(r));
        } else if (!good(r)) {
            tell(problem(r));
        }
        sync();
    };
}
void OnlineFriends::act(const std::string& function, std::string body) { call(function, std::move(body), thenSync()); }
void OnlineFriends::actLive(const std::string& route, const std::string& function, std::string body, Done done, const char* refused) {
    through(route, function, std::move(body), thenSync(std::move(done), refused));
}

void OnlineFriends::sync() {
    const auto who = accounts_.account();
    if (config_.baseUrl.empty() || !who) {
        forget();
        setLink(config_.baseUrl.empty() ? FriendsLink::Unavailable : FriendsLink::SignedOut);
        return; // nothing to ask before a sign-in: sync() is called again then
    }
    if (who->userId != account_) {
        forget();
        account_ = who->userId;
        outbox_->open(account_);
        setLink(FriendsLink::Connecting);
    }
    if (asking_) {
        askAgain_ = true; // one question at a time
        return;
    }
    asking_ = true;
    askAgain_ = false;
    call("sync_friends",
         Json().textOrNull("seen", mark_).number("after_message", lastMessage_).number("after_group_message", lastGroupMessage_).str(),
         [this, account = account_](const HttpResponse& r) { answered(r, account); }, true);
}

void OnlineFriends::answered(const HttpResponse& response, const std::string& account) {
    asking_ = false;
    if (account != account_ || !accounts_.account()) {
        sync(); // signed out, or in with another account, while the answer was coming
        return;
    }
    const auto wake = [this](seconds after) {
        if (config_.wakeAfter) {
            config_.wakeAfter(after);
        }
    };
    if (!good(response)) {
        const bool later = passing(response);
        setLink(later ? FriendsLink::Offline : FriendsLink::Unavailable);
        wake(later ? std::min(kFirstRetry * (1 << std::min(failures_++, 5)), kLongestRetry) : kUnavailableRetry);
        return;
    }
    failures_ = 0;
    const Doc doc = parse(response.body);
    yyjson_val* root = doc ? yyjson_doc_get_root(doc.get()) : nullptr;
    if (!yyjson_is_obj(root)) {
        setLink(FriendsLink::Offline);
        wake(kLongestRetry);
        return;
    }
    if (yyjson_get_bool(yyjson_obj_get(root, "same"))) {
        setLink(FriendsLink::Ready);
    } else if (textOf(root, "name").empty()) {
        setLink(FriendsLink::NameNeeded);
        return; // nothing can happen before a name is chosen
    } else {
        // Somebody who was not a friend at the last answer: what was said before with them (they
        // were friends once) was never received, so everything is asked again, once.
        bool someoneNew = false;
        FriendsState s;
        s.link = FriendsLink::Ready;
        s.me = textOf(root, "name");
        s.sharing = yyjson_get_bool(yyjson_obj_get(root, "sharing"));
        s.shown = {.library = yyjson_get_bool(yyjson_obj_get(root, "library_shown")),
                   .figures = yyjson_get_bool(yyjson_obj_get(root, "figures_shown"))};
        s.page = textOf(root, "page");
        if (yyjson_is_str(yyjson_obj_get(root, "photo"))) {
            s.myPhoto = textOf(root, "photo");
        }
        serverPlaying_ = textOf(root, "playing");
        each(root, "friends", [&](yyjson_val* v) {
            Friend f{.id = textOf(v, "id"), .name = textOf(v, "name"), .online = yyjson_get_bool(yyjson_obj_get(v, "online")),
                     .playing = textOf(v, "playing"), .since = timeOf(v, "since"), .lastSeen = timeOf(v, "last_seen"),
                     .unread = static_cast<int>(numberOf(v, "unread")), .byLink = yyjson_get_bool(yyjson_obj_get(v, "by_link")),
                     .photo = textOf(v, "photo"), .library = textOf(v, "library")};
            if (yyjson_val* n = yyjson_obj_get(v, "figures"); yyjson_is_obj(n)) {
                f.figures = FriendFigures{.level = static_cast<int>(numberOf(n, "level")), .hours = static_cast<int>(numberOf(n, "hours")),
                                          .badges = static_cast<int>(numberOf(n, "badges"))};
            }
            if (!f.playing.empty()) {
                f.games.push_back({.name = f.playing}); // their library, if they show it, comes with askLibrary()
            }
            someoneNew = someoneNew || (!mark_.empty() && std::ranges::find(server_.friends, f.id, &Friend::id) == server_.friends.end());
            s.friends.push_back(std::move(f));
        });
        each(root, "requests", [&](yyjson_val* v) { s.requests.push_back({.id = textOf(v, "id"), .name = textOf(v, "name")}); });
        each(root, "sent", [&](yyjson_val* v) { s.sent.push_back({.id = textOf(v, "id"), .name = textOf(v, "name")}); });
        each(root, "blocked", [&](yyjson_val* v) { s.blocked.push_back({.id = textOf(v, "id"), .name = textOf(v, "name")}); });
        each(root, "messages", [&](yyjson_val* v) {
            const std::int64_t id = numberOf(v, "id");
            lastMessage_ = std::max(lastMessage_, id);
            if (const std::string key = textOf(v, "key"); !key.empty() && !outbox_->arrived(key)) {
                takeBack(id, false);
                return;
            }
            addOnce(texts_[textOf(v, "with")], FriendMessage{.id = textId(id), .mine = yyjson_get_bool(yyjson_obj_get(v, "mine")),
                                                             .text = textOf(v, "text"), .at = timeOf(v, "at")});
        });
        each(root, "invites", [&](yyjson_val* v) {
            const auto f = std::ranges::find(s.friends, textOf(v, "with"), &Friend::id);
            if (f != s.friends.end()) {
                f->messages.push_back({.id = inviteId(numberOf(v, "id")), .mine = yyjson_get_bool(yyjson_obj_get(v, "mine")),
                                       .inviteGame = textOf(v, "game"), .answer = answerOf(textOf(v, "answer")), .at = timeOf(v, "at")});
            }
        });
        const auto friendName = [&s](const std::string& id) {
            const auto f = std::ranges::find(s.friends, id, &Friend::id);
            return f != s.friends.end() ? f->name : std::string();
        };
        each(root, "plans", [&](yyjson_val* v) {
            const std::string with = textOf(v, "with");
            if (const std::string name = friendName(with); !name.empty()) {
                s.plans.push_back({with, name, textOf(v, "game"), timeOf(v, "at")});
            }
        });
        each(root, "groups", [&](yyjson_val* v) {
            FriendGroup g{.id = textOf(v, "id"), .name = textOf(v, "name"), .game = textOf(v, "game"),
                          .unread = static_cast<int>(numberOf(v, "unread"))};
            each(v, "members", [&](yyjson_val* m) { g.members.push_back({textOf(m, "id"), textOf(m, "name"), textOf(m, "photo")}); });
            if (yyjson_val* plan = yyjson_obj_get(v, "plan"); yyjson_is_obj(plan)) {
                s.plans.push_back({g.id, g.name, textOf(plan, "game"), timeOf(plan, "at")});
            }
            s.groups.push_back(std::move(g));
        });
        std::ranges::sort(s.plans, {}, &PlannedGame::at);
        each(root, "group_messages", [&](yyjson_val* v) {
            const std::int64_t id = numberOf(v, "id");
            lastGroupMessage_ = std::max(lastGroupMessage_, id);
            if (const std::string key = textOf(v, "key"); !key.empty() && !outbox_->arrived(key)) {
                takeBack(id, true);
                return;
            }
            addOnce(groupTexts_[textOf(v, "group")], GroupMessage{.id = id, .from = textOf(v, "from"), .fromName = textOf(v, "from_name"),
                                                                  .text = textOf(v, "text"), .at = timeOf(v, "at")});
        });
        each(root, "group_invites", [&](yyjson_val* v) {
            const auto g = std::ranges::find(s.groups, textOf(v, "group"), &FriendGroup::id);
            if (g != s.groups.end()) {
                g->messages.push_back({.id = numberOf(v, "id"), .from = textOf(v, "from"), .fromName = textOf(v, "from_name"),
                                       .inviteGame = textOf(v, "game"), .answer = answerOf(textOf(v, "answer")),
                                       .accepted = static_cast<int>(numberOf(v, "accepted")), .at = timeOf(v, "at")});
            }
        });
        for (const bool group : {false, true}) {
            std::set<std::int64_t> erased;
            each(root, group ? "group_erased" : "erased", [&](yyjson_val* v) { erased.insert(yyjson_get_sint(v)); });
            forgetTexts(erased, group);
        }
        mark_ = textOf(root, "mark");
        // Private again, or no longer a friend: their games are forgotten here too.
        std::erase_if(libraries_, [&s](const auto& one) {
            const auto f = std::ranges::find(s.friends, one.first, &Friend::id);
            return f == s.friends.end() || f->library.empty();
        });
        server_ = std::move(s);
        if (someoneNew) {
            lastMessage_ = 0;
            askAgain_ = true;
        }
        rebuild();
    }
    flush();
    tellPlaying();
    tellMine();
    lookInvitation();
    wake(pace_ ? pace_() : kUsualPace);
    if (askAgain_) {
        sync();
    }
}

// ---------- What is shown ----------

void OnlineFriends::rebuild() {
    FriendsState s = server_;
    for (Friend& f : s.friends) {
        if (const auto it = libraries_.find(f.id); it != libraries_.end() && !it->second.hash.empty()) {
            f.gamesKnown = true;
            f.games.clear();
            for (const auto& name : it->second.games) {
                f.games.push_back({.name = name});
            }
        }
        const auto& texts = texts_[f.id];
        f.messages.insert(f.messages.end(), texts.begin(), texts.end());
        inOrder(f.messages);
        Read newest;
        for (const auto& m : f.messages) {
            if (!m.mine) {
                std::int64_t& last = m.inviteGame.empty() ? newest.text : newest.invite;
                last = std::max(last, serverId(m.id));
            }
        }
        if (const auto it = read_.find(f.id); it != read_.end() && it->second.text >= newest.text && it->second.invite >= newest.invite) {
            f.unread = 0;
        }
    }
    for (FriendGroup& g : s.groups) {
        const auto& texts = groupTexts_[g.id];
        g.messages.insert(g.messages.end(), texts.begin(), texts.end());
        // Received before they were blocked.
        std::erase_if(g.messages, [&s](const GroupMessage& m) { return isBlocked(s, m.from); });
        inOrder(g.messages);
        std::int64_t newest = 0;
        for (const auto& m : g.messages) {
            newest = m.from.empty() ? newest : std::max(newest, m.id);
        }
        if (const auto it = read_.find(g.id); it != read_.end() && it->second.text >= newest) {
            g.unread = 0;
        }
    }
    // After the sort: the clock of this PC may be late, but what was just written comes last.
    for (const Outbox::Message& m : outbox_->messages()) {
        if (m.group) {
            if (const auto g = std::ranges::find(s.groups, m.with, &FriendGroup::id); g != s.groups.end()) {
                g->messages.push_back({.id = m.id, .text = m.text, .at = m.at, .late = outbox_->late(m)});
            }
        } else if (const auto f = std::ranges::find(s.friends, m.with, &Friend::id); f != s.friends.end()) {
            f->messages.push_back({.id = m.id, .mine = true, .text = m.text, .at = m.at, .late = outbox_->late(m)});
        }
    }
    // The person whose link was opened is one more request, unless they are there already.
    s.linkWaiting = !invitation_.code.empty() && invitation_.id.empty();
    if (!invitation_.id.empty()) {
        const auto same = [this](const auto& other) { return other.id == invitation_.id; };
        if (std::ranges::any_of(s.friends, same) || std::ranges::any_of(s.requests, same)) {
            invitation_ = {};
        } else {
            s.requests.insert(s.requests.begin(), {.id = invitation_.id, .name = invitation_.name, .byLink = true});
        }
    }
    state_ = std::move(s);
    for (const auto& listener : listeners_) {
        listener();
    }
}

void OnlineFriends::setLink(FriendsLink link) {
    if (server_.link != link) {
        server_.link = link;
        rebuild();
    }
}

void OnlineFriends::forget() {
    const FriendsLink link = server_.link;
    server_ = {};
    server_.link = link;
    texts_.clear();
    groupTexts_.clear();
    outbox_->close();
    holdUntil_ = {};
    toldTooFast_ = false;
    read_.clear();
    account_.clear();
    mark_.clear();
    lastMessage_ = lastGroupMessage_ = 0;
    serverPlaying_.reset();
    libraries_.clear();
    sentGames_.reset();
    sentFigures_.reset();
    failures_ = 0;
    invitation_ = {.code = invitation_.code, .id = {}, .name = {}}; // a link opened before the sign-in waits for it
}

void OnlineFriends::tell(const std::string& key, const std::string& name) const {
    if (told_) {
        told_(key, name);
    }
}

// ---------- The player ----------

void OnlineFriends::chooseName(const std::string& name, bool sharing) {
    chooseName(name, sharing, [this](const std::string& error) {
        if (!error.empty()) {
            tell(error == "offline" ? "action_offline" : error);
        }
    });
}

void OnlineFriends::chooseName(const std::string& name, bool sharing, std::function<void(std::string)> done) {
    call("choose_name", Json().text("name", name).yes("sharing", sharing).str(),
         [this, name, sharing, account = account_, done = std::move(done)](const HttpResponse& r) {
        const std::string answer = good(r) ? wordOf(r) : answerFor(r);
        if (answer == "ok" && account == account_) { // at once, without waiting for the next sync
            server_.me = name;
            server_.sharing = sharing;
            if (server_.link == FriendsLink::NameNeeded) {
                server_.link = FriendsLink::Connecting; // the friends come with the next answer
            }
            rebuild();
        }
        done(answer == "ok" ? std::string() : answer);
        sync();
    });
}

void OnlineFriends::sendPhoto(const std::string& jpeg, std::function<void(std::string)> done) {
    call("set_photo", Json().textOrNull("photo", toBase64(jpeg)).str(), [this, account = account_, done = std::move(done)](const HttpResponse& r) {
        if (good(r) && account == account_) {
            server_.myPhoto = wordOf(r); // at once, like the name
            rebuild();
        }
        done(answerFor(r));
    });
}

void OnlineFriends::askPhotos(const std::vector<FriendId>& who, std::function<void(std::optional<std::vector<OnlinePhoto>>)> done) {
    call("get_photos", Json().texts("players", who).str(), [done = std::move(done)](const HttpResponse& r) {
        if (passing(r)) {
            done(std::nullopt);
            return;
        }
        std::vector<OnlinePhoto> photos;
        const Doc doc = parse(r.body);
        yyjson_val* root = doc && good(r) ? yyjson_doc_get_root(doc.get()) : nullptr;
        std::size_t i = 0, n = 0;
        yyjson_val* v = nullptr;
        yyjson_arr_foreach(root, i, n, v) {
            photos.push_back({textOf(v, "id"), textOf(v, "photo"), fromBase64(textOf(v, "image"))});
        }
        done(std::move(photos));
    }, true);
}

void OnlineFriends::setSharing(bool on) {
    server_.sharing = on; // at once: a game that starts now must not be told
    rebuild();
    call("set_sharing", Json().yes("sharing", on).str(), [this, on, account = account_](const HttpResponse& r) {
        if (!good(r) && account == account_) {
            server_.sharing = !on; // the screen must say what is true
            rebuild();
            tell(problem(r));
        }
        sync();
    });
}

// ---------- What the friends may see of the player, and the player of them ----------

void OnlineFriends::setMine(std::function<std::vector<std::string>()> games, std::function<FriendFigures()> figures) {
    myGames_ = std::move(games);
    myFigures_ = std::move(figures);
}

void OnlineFriends::setShown(ShownToFriends shown, std::function<void(std::string)> done) {
    const ShownToFriends before = server_.shown;
    server_.shown = shown;
    rebuild();
    call("set_shown", Json().yes("library", shown.library).yes("figures", shown.figures).str(),
         [this, before, account = account_, done = std::move(done)](const HttpResponse& r) {
        if (account == account_) {
            sentGames_.reset(); // what left before this answer may have been refused
            sentFigures_.reset();
            if (!good(r)) {
                server_.shown = before;
                rebuild();
            }
            sync(); // its answer sends what is now shown
        }
        done(answerFor(r));
    });
}

void OnlineFriends::setPage(bool on, std::function<void(std::string)> done) {
    call("set_public_page", Json().yes("shown", on).str(), [this, account = account_, done = std::move(done)](const HttpResponse& r) {
        if (good(r) && account == account_) {
            server_.page = wordOf(r); // null once turned off: empty
            rebuild();
        }
        done(answerFor(r));
    });
}

void OnlineFriends::tellMine() {
    if (!server_.shown.library) {
        sentGames_.reset();
    } else if (myGames_) {
        if (std::string games = libraryText(myGames_()); sentGames_ != games) {
            call("set_library", Json().text("games", games).str(), [this](const HttpResponse& r) {
                if (!good(r)) {
                    sentGames_.reset(); // sent again after the next answer
                }
            }, true);
            sentGames_ = std::move(games);
        }
    }
    if (!server_.shown.figures) {
        sentFigures_.reset();
    } else if (myFigures_) {
        if (const FriendFigures mine = myFigures_(); sentFigures_ != mine) {
            sentFigures_ = mine;
            call("set_figures", Json().number("level", mine.level).number("hours", mine.hours).number("badges", mine.badges).str(),
                 [this](const HttpResponse& r) {
                if (!good(r)) {
                    sentFigures_.reset();
                }
            }, true);
        }
    }
}

void OnlineFriends::askLibrary(const FriendId& who) {
    const auto f = std::ranges::find(server_.friends, who, &Friend::id);
    if (f == server_.friends.end() || f->library.empty()) {
        return; // private
    }
    Library& known = libraries_[who];
    if (known.asking || known.hash == f->library) {
        return;
    }
    known.asking = true;
    call("get_library", Json().text("player", who).str(), [this, who, hash = f->library](const HttpResponse& r) {
        const auto it = libraries_.find(who);
        if (it == libraries_.end()) {
            return; // private again meanwhile, or signed out
        }
        it->second.asking = false;
        const Doc doc = good(r) ? parse(r.body) : nullptr;
        const char* games = doc ? yyjson_get_str(yyjson_doc_get_root(doc.get())) : nullptr;
        if (games != nullptr) {
            it->second.hash = hash;
            it->second.games = libraryNames(games);
            rebuild();
        }
    }, true);
}

void OnlineFriends::setPlaying(const std::string& game, Clock::time_point since) {
    playing_ = game;
    playingSince_ = since;
    tellPlaying();
}

void OnlineFriends::tellPlaying() {
    const std::string wanted = server_.sharing ? playing_ : std::string();
    if (server_.link != FriendsLink::Ready || serverPlaying_ == wanted) {
        return;
    }
    serverPlaying_ = wanted;
    if (config_.serverUrl.empty()) {
        writePlaying(wanted);
        return;
    }
    toServer(&INetwork::put, "presence", Json().textOrNull("game", wanted).number("since", millis(playingSince_)).str(), [this, wanted](const HttpResponse& r) {
        if (good(r)) {
            return;
        }
        if (tooFast(r) && !serverAway(r)) {
            serverPlaying_.reset(); // told again after the next answer
        } else if (serverPlaying_ == wanted) {
            writePlaying(wanted); // the server is down: the friends see it at their next question
        }
    });
}

void OnlineFriends::writePlaying(const std::string& game) {
    call("set_playing", Json().text("game", game).number("since_ms", millis(playingSince_)).str(), [this](const HttpResponse& r) {
        if (!good(r)) {
            serverPlaying_.reset(); // told again after the next answer
        }
    });
}

// ---------- Friend requests ----------

void OnlineFriends::ask(const std::string& name) {
    call("ask_friend", Json().text("name", name).str(), [this, name](const HttpResponse& r) {
        static constexpr std::pair<std::string_view, const char*> kSaid[] = {
            {"asked", "asked_toast"}, {"accepted", "accepted"}, {"already", "already_friend"},
            {"unknown", "unknown_player"}, {"blocked", "blocked_first"}, {"yourself", "yourself"}, {"too_many", "too_many_requests"}};
        const char* key = problem(r);
        if (good(r)) {
            const std::string word = wordOf(r);
            for (const auto& [answer, text] : kSaid) {
                key = word == answer ? text : key;
            }
        }
        tell(key, name);
        sync();
    });
}

void OnlineFriends::accept(const FriendId& request) {
    if (!invitation_.id.empty() && request == invitation_.id) {
        acceptInvitation();
        return;
    }
    act("accept_friend", Json().text("player", request).str());
}
void OnlineFriends::decline(const FriendId& request) {
    if (!invitation_.id.empty() && request == invitation_.id) {
        invitation_ = {}; // the server knows nothing about it: nobody is told
        rebuild();
        return;
    }
    act("end_friendship", Json().text("player", request).str());
}
void OnlineFriends::cancel(const FriendId& sentRequest) { act("end_friendship", Json().text("player", sentRequest).str()); }
void OnlineFriends::askSuggested(const FriendId&) {} // no suggestion yet (friends of the stores: F-AM-03)

// ---------- Removing, blocking, leaving ----------

void OnlineFriends::actOn(const std::string& function, const FriendId& who, const char* told) {
    call(function, Json().text("player", who).str(), [this, told, name = nameOf(state_, who)](const HttpResponse& r) {
        tell(good(r) ? told : problem(r), name);
        sync();
    });
}

void OnlineFriends::remove(const FriendId& who) { actOn("end_friendship", who, "removed_toast"); }

void OnlineFriends::block(const FriendId& who) {
    actOn("block_player", who, "blocked_toast");
    if (!invitation_.id.empty() && who == invitation_.id) {
        invitation_ = {}; // it was the person whose link was opened
        rebuild();
    }
}

void OnlineFriends::unblock(const FriendId& who, std::function<void(std::string)> done) {
    call("unblock_player", Json().text("player", who).str(), [this, who, account = account_, done = std::move(done)](const HttpResponse& r) {
        if (good(r) && account == account_) {
            std::erase_if(server_.blocked, [&who](const BlockedPlayer& p) { return p.id == who; });
            lastGroupMessage_ = 0; // what they wrote meanwhile in a group was never received
            mark_.clear();
            rebuild();
            sync();
        }
        done(answerFor(r));
    });
}

void OnlineFriends::deleteAccount(std::function<void(std::string)> done) {
    call("delete_account", "{}", [this, account = account_, done = std::move(done)](const HttpResponse& r) {
        if (good(r)) {
            if (const auto who = accounts_.account(); who && who->userId == account) {
                outbox_->forget();
                accounts_.signOut(); // the session on this PC goes too
            }
            sync(); // signed out: everything received is forgotten
        }
        done(answerFor(r));
    });
}

// ---------- The invitation link ----------

void OnlineFriends::makeInviteLink(std::function<void(const std::string&)> then) {
    call("my_invite_link", "{}", [this, then = std::move(then)](const HttpResponse& r) {
        const std::string code = good(r) ? wordOf(r) : std::string();
        if (code.empty()) {
            tell(problem(r));
        } else {
            then(code);
        }
    });
}

void OnlineFriends::stopInviteLink() {
    call("stop_invite_link", "{}", [this](const HttpResponse& r) {
        tell(good(r) ? "invite_stopped" : problem(r));
    });
}

void OnlineFriends::openInviteLink(const std::string& code) {
    if (code.empty()) {
        return;
    }
    invitation_ = {.code = code, .id = {}, .name = {}};
    rebuild(); // signed out, the page now says that an invitation waits
    lookInvitation();
}

// Asks whose link it is. Not possible now (signed out, no name, no network): tried again after
// each answer of the server.
void OnlineFriends::lookInvitation() {
    if (server_.link != FriendsLink::Ready || invitation_.code.empty() || !invitation_.id.empty() || invitation_.looking) {
        return;
    }
    invitation_.looking = true;
    call("look_invite_link", Json().text("link", invitation_.code).str(), [this, code = invitation_.code, account = account_](const HttpResponse& r) {
        if (code != invitation_.code || account != account_) {
            return; // another link, or another account, since
        }
        invitation_.looking = false;
        if (passing(r)) {
            return;
        }
        const Doc doc = parse(r.body);
        yyjson_val* root = good(r) && doc ? yyjson_doc_get_root(doc.get()) : nullptr;
        const std::string state = textOf(root, "state"), name = textOf(root, "name");
        if (state == "open") {
            invitation_.id = textOf(root, "id");
            invitation_.name = name;
        } else {
            invitation_ = {};
            tell(state == "yourself" ? "invite_yourself" : state == "friends" ? "already_friend" : "invite_unknown", name);
        }
        rebuild();
    });
}

void OnlineFriends::acceptInvitation() {
    call("accept_invite_link", Json().text("link", invitation_.code).str(), [this, code = invitation_.code](const HttpResponse& r) {
        const std::string word = good(r) ? wordOf(r) : std::string();
        if (passing(r)) {
            tell(problem(r)); // the request stays there
        } else {
            if (code == invitation_.code) {
                invitation_ = {};
            }
            if (word != "accepted" && word != "already") {
                tell(word == "unknown" ? "invite_unknown" : "action_failed");
            }
            rebuild();
        }
        sync();
    });
}

// ---------- Messages ----------

void OnlineFriends::write(std::string with, bool group, const std::string& text) {
    const Clock::time_point now = config_.now();
    outbox_->add(config_.newKey(), std::move(with), group, text, now, server_.link == FriendsLink::Offline || now < holdUntil_);
    rebuild();
    flush();
}

void OnlineFriends::flush() {
    if (config_.now() < holdUntil_) {
        return; // all of them wait, or they would leave in the wrong order
    }
    for (const Outbox::Message& m : outbox_->next()) {
        Json body;
        body.text(m.group ? "the_group" : "player", m.with).text("message", m.text).text("key", m.key);
        through(m.group ? "groups/send" : "messages/send", m.group ? "send_group_message" : "send_message", body.str(), [this, key = m.key](const HttpResponse& r) {
            if (good(r)) {
                toldTooFast_ = false;
                sendingFails_ = 0;
                if (outbox_->sent(key)) {
                    rebuild();
                }
            } else if (passing(r)) { // it stays on the screen, and leaves later
                const bool waits = outbox_->waits(key);
                if (waits && tooFast(r)) {
                    holdUntil_ = config_.now() + kBreath;
                    if (!std::exchange(toldTooFast_, true)) {
                        tell("message_too_fast");
                    }
                } else if (waits) {
                    if (server_.link == FriendsLink::Ready && ++sendingFails_ > 1) {
                        holdUntil_ = config_.now() + kBreath; // it answers everything but this: not in a loop
                    }
                    setLink(FriendsLink::Offline);
                }
                rebuild();
                sync();
                return; // not at once: the next answer of the server sends what waits
            } else if (outbox_->drop(key)) { // refused: no longer friends, for example
                rebuild();
                tell("message_not_sent");
            }
            flush(); // the one written after it
            sync();
        });
    }
}

void OnlineFriends::send(const FriendId& to, const std::string& text) { write(to, false, text); }
void OnlineFriends::sendToGroup(const std::string& group, const std::string& text) { write(group, true, text); }

void OnlineFriends::erase(const FriendId&, std::int64_t message) {
    if (message < 0) {
        outbox_->takeBack(message);
        rebuild();
        flush();
    } else {
        takeBack(serverId(message), false);
    }
}
void OnlineFriends::eraseInGroup(const std::string&, std::int64_t message) {
    if (message < 0) {
        erase({}, message);
    } else {
        takeBack(message, true);
    }
}

void OnlineFriends::takeBack(std::int64_t id, bool group) {
    through(group ? "groups/delete" : "messages/delete", group ? "delete_group_message" : "delete_message", Json().number("message", id).str(),
            [this, id, group](const HttpResponse& r) {
        if (good(r)) {
            forgetTexts({id}, group); // at once, without waiting for the next answer
            rebuild();
        } else {
            tell(problem(r));
        }
        sync();
    });
}

void OnlineFriends::forgetTexts(const std::set<std::int64_t>& ids, bool group) {
    if (ids.empty()) {
        return;
    }
    if (group) {
        for (auto& [with, texts] : groupTexts_) {
            std::erase_if(texts, [&ids](const GroupMessage& m) { return ids.contains(m.id); });
        }
    } else {
        for (auto& [with, texts] : texts_) {
            std::erase_if(texts, [&ids](const FriendMessage& m) { return ids.contains(serverId(m.id)); });
        }
    }
}

void OnlineFriends::markRead(const FriendId& from) {
    const auto f = std::ranges::find(state_.friends, from, &Friend::id);
    if (f == state_.friends.end() || f->unread == 0) {
        return;
    }
    Read& read = read_[from];
    for (const auto& m : f->messages) {
        if (!m.mine) {
            std::int64_t& last = m.inviteGame.empty() ? read.text : read.invite;
            last = std::max(last, serverId(m.id));
        }
    }
    call("read_chat", Json().text("player", from).number("message", read.text).number("invite", read.invite).str(), [](const HttpResponse&) {});
    rebuild();
}

void OnlineFriends::markGroupRead(const std::string& group) {
    const auto g = std::ranges::find(state_.groups, group, &FriendGroup::id);
    if (g == state_.groups.end() || g->unread == 0) {
        return;
    }
    Read& read = read_[group];
    for (const auto& m : g->messages) {
        read.text = m.from.empty() ? read.text : std::max(read.text, m.id);
    }
    call("read_group", Json().text("the_group", group).number("message", read.text).str(), [](const HttpResponse&) {});
    rebuild();
}

// ---------- Playing together ----------

void OnlineFriends::invite(const FriendId& to, const std::string& game) {
    actLive("messages/invite", "send_invite", Json().text("player", to).text("game", game).str());
}
void OnlineFriends::answerInvite(const FriendId&, std::int64_t message, FriendMessage::Answer answer) {
    actLive("messages/answer", "answer_invite", Json().number("invite", serverId(message)).text("answer", wordFor(answer)).str());
}
void OnlineFriends::plan(const FriendId& with, const std::string& game, Clock::time_point at, Done done) {
    actLive("messages/plan", "plan_game", Json().text("player", with).text("game", game).number("at_ms", millis(at)).str(), std::move(done));
}

// ---------- Groups ----------

void OnlineFriends::createGroup(const std::string& name, const std::vector<FriendId>& members, const std::string& game, Done done) {
    if (const std::string problem = groupProblem(state_, name, members, game); problem.empty()) {
        actLive("groups/create", "create_group", Json().text("name", name).texts("members", members).textOrNull("game", game).str(), std::move(done), "group_refused");
    } else if (done) {
        done(problem);
    }
}
void OnlineFriends::addToGroup(const std::string& group, const FriendId& who, Done done) {
    actLive("groups/add", "add_to_group", Json().text("the_group", group).text("player", who).str(), std::move(done), "group_refused");
}
void OnlineFriends::leaveGroup(const std::string& group) { actLive("groups/leave", "leave_group", Json().text("the_group", group).str()); }
void OnlineFriends::inviteGroup(const std::string& group, const std::string& game) {
    actLive("groups/invite", "invite_group", Json().text("the_group", group).text("game", game).str());
}
void OnlineFriends::answerGroupInvite(const std::string&, std::int64_t message, FriendMessage::Answer answer) {
    actLive("groups/answer", "answer_group_invite", Json().number("message", message).text("answer", wordFor(answer)).str());
}
void OnlineFriends::planWithGroup(const std::string& group, const std::string& game, Clock::time_point at, Done done) {
    actLive("groups/plan", "plan_group_game", Json().text("the_group", group).text("game", game).number("at_ms", millis(at)).str(), std::move(done));
}

} // namespace hurbex
