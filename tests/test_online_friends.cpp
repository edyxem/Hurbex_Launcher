// Tests of the online friends (src/services/social/OnlineFriends.cpp): a fake server answers,
// nothing goes on the network.
#include "FakeNetwork.h"
#include "FakeSecretStore.h"
#include "MemoryStorage.h"
#include "hurbex/core/FriendsRules.h"
#include "hurbex/social/OnlineFriends.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <deque>
#include <memory>
#include <string>

using namespace hurbex;
using namespace std::chrono_literals;

namespace {

const std::string kBase = "https://demo.supabase.co";
const std::string kRpc = kBase + "/rest/v1/rpc/";
const std::string kSession = R"({"access_token":"A","refresh_token":"R","expires_at":9000,"user":{"id":"me","email":"a@example.com"}})";

struct Setup {
    test::FakeNetwork network;
    test::FakeSecretStore store;
    test::MemoryStorage pc; // the database of this PC
    AccountService accounts{network, store, AccountConfig{kBase, "anon", [] { return std::int64_t{1000}; }}};
    std::deque<std::function<void()>> ui; // the UI thread: what waits to run there
    std::chrono::seconds wake{0};
    int keys = 0, changes = 0;
    Clock::time_point clock{5000s};
    std::vector<std::string> told;
    std::unique_ptr<OnlineFriends> friends;

    // Hurbex starts (again): what was only in memory is gone.
    void start() {
        friends = std::make_unique<OnlineFriends>(
            network, accounts,
            OnlineFriendsConfig{.baseUrl = kBase, .anonKey = "anon",
                                .onUi = [this](std::function<void()> work, bool) { ui.push_back(std::move(work)); },
                                .wakeAfter = [this](std::chrono::seconds s) { wake = s; },
                                .now = [this] { return clock; },
                                .newKey = [this] { return "key-" + std::to_string(++keys); },
                                .storage = &pc});
        friends->onChanged([this] { ++changes; });
        friends->onTold([this](const std::string& key, const std::string&) { told.push_back(key); });
    }
    explicit Setup(bool signedIn = true) {
        start();
        if (signedIn) {
            store.save(kSession);
            accounts.restore();
        }
    }
    void run() {
        while (!ui.empty()) {
            auto work = std::move(ui.front());
            ui.pop_front();
            work();
        }
    }
    void answer(const std::string& function, int status, const std::string& body = {}) { network.answers[kRpc + function] = {status, body}; }
    void syncWith(const std::string& body) {
        answer("sync_friends", 200, body);
        friends->sync();
        run();
    }
    [[nodiscard]] const Friend& first() const { return friends->state().friends.at(0); }
    [[nodiscard]] std::vector<std::string> bodiesOf(const std::string& function) const {
        std::vector<std::string> found;
        for (std::size_t i = 0; i < network.asked.size(); ++i) {
            if (network.asked[i] == kRpc + function) {
                found.push_back(network.bodies[i]);
            }
        }
        return found;
    }
    [[nodiscard]] std::string lastBodyOf(const std::string& function) const {
        for (std::size_t i = network.asked.size(); i-- > 0;) { // every request here is a POST: same places
            if (network.asked[i] == kRpc + function) {
                return network.bodies[i];
            }
        }
        return {};
    }
};

std::string world(const std::string& mark, const std::string& messages, int unread = 0, const std::string& more = {}) {
    return R"({"name":"aya","sharing":true,"playing":null,"mark":")" + mark +
           R"(","friends":[{"id":"bob","name":"bob","online":true,"playing":"Iron Vale","since":1000000,"last_seen":null,"unread":)" +
           std::to_string(unread) + R"(}],"messages":[)" + messages + "]" + more + "}";
}
const std::string kHello = R"({"id":7,"with":"bob","mine":false,"text":"Salut","at":2000000,"key":null})";

} // namespace

TEST_CASE("Online friends: signed out, nothing is asked; signed in without a name, one is needed") {
    Setup s(false);
    s.friends->sync();
    s.run();
    CHECK(s.friends->state().link == FriendsLink::SignedOut);
    CHECK(s.network.asked.empty());

    s.store.save(kSession);
    s.accounts.restore();
    s.syncWith(R"({"name":null})");
    CHECK(s.friends->state().link == FriendsLink::NameNeeded);

    s.answer("choose_name", 200, R"("name_taken")");
    s.friends->chooseName("aya", false);
    s.run();
    CHECK(s.told == std::vector<std::string>{"name_taken"});
    const std::string expected = R"({"name":"aya","sharing":false})";
    CHECK(s.lastBodyOf("choose_name") == expected);
}

TEST_CASE("Online friends: a name chosen from the account screens is known at once") {
    Setup s;
    s.syncWith(R"({"name":null})");
    std::vector<std::string> answers;
    const auto done = [&](const std::string& error) { answers.push_back(error + "|" + s.friends->state().me); };
    s.answer("choose_name", 200, R"("name_taken")");
    s.friends->chooseName("aya", true, done);
    s.run();
    s.answer("choose_name", 0);
    s.friends->chooseName("aya", true, done);
    s.run();
    s.answer("choose_name", 200, R"("ok")");
    s.friends->chooseName("aya_k", false, done);
    s.run();
    CHECK(answers == std::vector<std::string>{"name_taken|", "offline|", "|aya_k"});
    CHECK_FALSE(s.friends->state().sharing);
    CHECK(s.told.empty()); // the answer is for the screen that asked
}

TEST_CASE("Online friends: the answer becomes the state; the same answer changes nothing") {
    Setup s;
    s.syncWith(world("m1", kHello, 1, R"(,"invites":[{"id":7,"with":"bob","mine":false,"game":"Iron Vale","answer":null,"at":1500000}],
        "requests":[{"id":"zoe","name":"zoe"}],"sent":[{"id":"max","name":"max"}],"plans":[{"with":"bob","game":"Kassia","at":9000000}],
        "groups":[{"id":"g1","name":"Trio","game":null,"unread":1,"members":[{"id":"bob","name":"bob"},{"id":"eva","name":"eva"}],"plan":null}],
        "group_messages":[{"id":3,"group":"g1","from":"eva","from_name":"eva","text":"On joue ?","at":3000000,"key":null}],
        "group_invites":[{"id":4,"group":"g1","from":null,"from_name":null,"game":"Iron Vale","at":4000000,"answer":null,"accepted":1}])"));
    const auto& state = s.friends->state();
    CHECK(state.link == FriendsLink::Ready);
    CHECK(state.me == "aya");
    CHECK(s.first().playing == "Iron Vale");
    REQUIRE(s.first().messages.size() == 2); // the invitation came first, and they share the number 7
    CHECK(s.first().messages[0].inviteGame == "Iron Vale");
    CHECK(s.first().messages[1].text == "Salut");
    CHECK(s.first().messages[0].id != s.first().messages[1].id);
    CHECK(state.requests.at(0).name == "zoe");
    CHECK(state.sent.at(0).name == "max");
    CHECK(state.plans.at(0).withName == "bob");
    REQUIRE(state.groups.at(0).messages.size() == 2);
    CHECK(state.groups[0].messages[0].fromName == "eva");
    CHECK(state.groups[0].messages[1].accepted == 1);
    CHECK(s.wake == 20s);

    const int before = s.changes;
    s.syncWith(R"({"same":true})");
    CHECK(s.changes == before);
    const std::string expected = R"({"seen":"m1","after_message":7,"after_group_message":3})";
    CHECK(s.lastBodyOf("sync_friends") == expected);

    s.answer("answer_invite", 204);
    s.friends->answerInvite("bob", s.first().messages[0].id, FriendMessage::Answer::Accepted);
    s.run();
    const std::string yes = R"({"invite":7,"answer":"join"})";
    CHECK(s.lastBodyOf("answer_invite") == yes);
    s.friends->answerInvite("bob", s.first().messages[0].id, FriendMessage::Answer::Later);
    s.run();
    const std::string later = R"({"invite":7,"answer":"later"})";
    CHECK(s.lastBodyOf("answer_invite") == later);
}

TEST_CASE("Online friends: my message shows at once, then the server's takes its place") {
    Setup s;
    s.syncWith(world("m1", kHello));
    s.answer("send_message", 204);
    s.answer("sync_friends", 200, R"({"same":true})");
    s.friends->send("bob", "Ça va ?");
    REQUIRE(s.first().messages.size() == 2);
    CHECK(s.first().messages[1].text == "Ça va ?");
    CHECK(s.first().messages[1].mine);
    s.run();
    CHECK(s.first().messages.size() == 2);
    // The server sends it back, with the last one again: neither appears twice.
    s.syncWith(world("m2", kHello + R"(,{"id":8,"with":"bob","mine":true,"text":"Ça va ?","at":5100000,"key":"key-1"})"));
    REQUIRE(s.first().messages.size() == 2);
    CHECK(s.first().messages[1].id > 0);
}

TEST_CASE("Online friends: without a network, a message waits and leaves later, once") {
    Setup s;
    s.syncWith(world("m1", kHello));
    s.answer("send_message", 0);
    s.answer("sync_friends", 0);
    s.friends->send("bob", "Tu es là ?");
    s.run();
    CHECK(s.friends->state().link == FriendsLink::Offline);
    CHECK(s.first().messages.size() == 2); // the friends stay shown
    CHECK(s.wake == 10s);
    s.friends->sync();
    s.run();
    CHECK(s.wake > 10s); // less and less often

    s.answer("send_message", 204);
    s.syncWith(R"({"same":true})");
    CHECK(s.friends->state().link == FriendsLink::Ready);
    const std::string expected = R"({"player":"bob","message":"Tu es là ?","key":"key-1"})";
    CHECK(s.lastBodyOf("send_message") == expected); // the same key: the server would keep it once
    CHECK(std::ranges::count(s.network.asked, kRpc + "send_message") == 2);
    CHECK(s.told.empty());
}

TEST_CASE("Online friends: a refused message goes away, and the player is told") {
    Setup s;
    s.syncWith(world("m1", kHello));
    s.answer("send_message", 403, R"({"code":"42501"})");
    s.answer("sync_friends", 200, R"({"same":true})");
    s.friends->send("bob", "?");
    s.run();
    CHECK(s.first().messages.size() == 1);
    CHECK(s.told == std::vector<std::string>{"message_not_sent"});
}

TEST_CASE("Online friends: what was read stays read, even if an older answer says otherwise") {
    Setup s;
    s.syncWith(world("m1", kHello, 1));
    CHECK(s.first().unread == 1);
    s.friends->markRead("bob");
    CHECK(s.first().unread == 0);
    const std::string expected = R"({"player":"bob","message":7,"invite":0})";
    CHECK(s.lastBodyOf("read_chat") == expected);
    s.syncWith(world("m2", kHello, 1));
    CHECK(s.first().unread == 0);
    s.syncWith(world("m3", R"({"id":9,"with":"bob","mine":false,"text":"Alors ?","at":6000000,"key":null})", 1));
    CHECK(s.first().unread == 1); // a new one
}

TEST_CASE("Online friends: the game played is told, never when the player does not share") {
    Setup s;
    s.answer("set_playing", 204);
    s.friends->setPlaying("Iron Vale", Clock::time_point(4000s)); // before the first answer
    CHECK(s.network.asked.empty());
    s.syncWith(world("m1", ""));
    const std::string expected = R"({"game":"Iron Vale","since_ms":4000000})";
    CHECK(s.lastBodyOf("set_playing") == expected);

    Setup quiet;
    quiet.answer("set_playing", 204);
    quiet.friends->setPlaying("Iron Vale", Clock::time_point(4000s));
    quiet.syncWith(R"({"name":"aya","sharing":false,"playing":null,"mark":"m1"})");
    quiet.friends->setPlaying("Kassia", Clock::time_point(4500s));
    quiet.run();
    CHECK(quiet.lastBodyOf("set_playing").empty());
}

TEST_CASE("Online friends: with the server of Hurbex, the game played goes through it; server down, straight to the database") {
    Setup s;
    s.friends = std::make_unique<OnlineFriends>(
        s.network, s.accounts,
        OnlineFriendsConfig{.baseUrl = kBase, .anonKey = "anon", .serverUrl = "https://server.example",
                            .onUi = [&s](std::function<void()> work, bool) { s.ui.push_back(std::move(work)); }});
    const std::string address = "https://server.example/v1/presence";
    const auto times = [&s](const std::string& url) { return std::ranges::count(s.network.asked, url); };
    s.answer("set_playing", 204);
    s.network.answers[address] = {204, ""};
    s.syncWith(world("m1", ""));
    s.friends->setPlaying("Iron Vale", Clock::time_point(4000s));
    s.run();
    const std::string expected = R"({"game":"Iron Vale","since":4000000})";
    CHECK(s.network.bodies.back() == expected);
    CHECK(s.network.headersSent.back().at(0) == std::pair<std::string, std::string>("Authorization", "Bearer A"));
    CHECK(times(address) == 1);
    CHECK(times(kRpc + "set_playing") == 0);

    s.network.answers[address] = {503, ""};
    s.friends->setPlaying("", {});
    s.run();
    CHECK(times(kRpc + "set_playing") == 1);
    CHECK(s.lastBodyOf("set_playing").starts_with(R"({"game":"")"));

    s.network.answers[address] = {429, R"({"error":"too_fast"})"}; // later, and not by another way
    s.friends->setPlaying("Kassia", Clock::time_point(5000s));
    s.run();
    CHECK(times(kRpc + "set_playing") == 1);
    s.network.answers[address] = {204, ""};
    s.syncWith(R"({"same":true})");
    CHECK(times(address) == 4);
}

TEST_CASE("Online friends: messages and groups go through the server of Hurbex, and without it when it is away") {
    Setup s;
    s.friends = std::make_unique<OnlineFriends>(
        s.network, s.accounts,
        OnlineFriendsConfig{.baseUrl = kBase, .anonKey = "anon", .serverUrl = "https://server.example",
                            .onUi = [&s](std::function<void()> work, bool) { s.ui.push_back(std::move(work)); },
                            .now = [&s] { return s.clock; }, .newKey = [&s] { return "key-" + std::to_string(++s.keys); }});
    s.friends->onTold([&s](const std::string& key, const std::string&) { s.told.push_back(key); });
    const std::string server = "https://server.example/v1/";
    const auto times = [&s](const std::string& url) { return std::ranges::count(s.network.asked, url); };
    s.syncWith(world("m1", ""));

    // It is there: it alone is asked, with the same body as the database.
    s.network.answers[server + "messages/send"] = {204, ""};
    s.friends->send("bob", "hello");
    const std::string sent = R"({"player":"bob","message":"hello","key":"key-1"})";
    CHECK(std::ranges::count(s.network.bodies, sent) == 1);
    s.run();
    CHECK(times(server + "messages/send") == 1);
    CHECK(times(kRpc + "send_message") == 0);

    // It refuses, in its own words: final.
    s.network.answers[server + "messages/invite"] = {403, R"({"error":"refused"})"};
    s.friends->invite("bob", "Iron Vale");
    s.run();
    CHECK(times(kRpc + "send_invite") == 0);
    CHECK(s.told == std::vector<std::string>{"action_failed"});

    // Its answer got lost: it may have made the group. Not a second time by the other way.
    s.network.answers[server + "groups/leave"] = {.status = 0, .body = {}, .unsure = true};
    s.friends->leaveGroup("trio");
    s.run();
    CHECK(times(kRpc + "leave_group") == 0);
    CHECK(s.told.back() == "action_offline");

    // Stopped by its host (the quota of the day), or older than this Hurbex: without it.
    s.answer("plan_game", 204);
    for (const HttpResponse& away : {HttpResponse{429, "<html>error 1027</html>"}, HttpResponse{404, R"({"error":"not_found"})"}}) {
        s.network.answers[server + "messages/plan"] = away;
        s.friends->plan("bob", "Iron Vale", s.clock + 1h, {});
        s.run();
    }
    CHECK(times(kRpc + "plan_game") == 2);

    // Not there at all: without it, and it is left alone for a minute.
    s.network.answers[server + "messages/send"] = {0, ""};
    s.answer("send_message", 204);
    s.friends->send("bob", "two");
    s.run();
    s.friends->send("bob", "three");
    s.run();
    CHECK(times(server + "messages/send") == 2);
    CHECK(times(kRpc + "send_message") == 2);
    s.clock += 61s;
    s.friends->send("bob", "four");
    s.run();
    CHECK(times(server + "messages/send") == 3);
    CHECK(times(kRpc + "send_message") == 3);
    CHECK(s.told.size() == 2);
}

TEST_CASE("Online friends: asking somebody tells what became of it") {
    Setup s;
    s.syncWith(world("m1", ""));
    for (const auto& [word, key] : {std::pair{"\"asked\"", "asked_toast"}, {"\"unknown\"", "unknown_player"}, {"\"accepted\"", "accepted"}}) {
        s.told.clear();
        s.answer("ask_friend", 200, word);
        s.friends->ask("zoe");
        s.run();
        CHECK(s.told == std::vector<std::string>{key});
    }
}

TEST_CASE("Online friends: signing out forgets everybody, a late answer is ignored") {
    Setup s;
    s.syncWith(world("m1", kHello));
    s.friends->sync(); // the answer waits for the UI thread…
    s.accounts.signOut();
    s.friends->sync();
    CHECK(s.friends->state().friends.empty());
    s.run(); // …and comes after the sign-out
    CHECK(s.friends->state().link == FriendsLink::SignedOut);
    CHECK(s.friends->state().friends.empty());

    Setup closed;
    closed.syncWith(world("m1", kHello));
    closed.friends->sync();
    closed.friends.reset(); // Hurbex closes while an answer is on its way
    closed.run();
    CHECK(closed.ui.empty());
}

TEST_CASE("Online friends: a server without this service is asked rarely") {
    Setup s;
    s.answer("sync_friends", 404, R"({"code":"PGRST202"})");
    s.friends->sync();
    s.run();
    CHECK(s.friends->state().link == FriendsLink::Unavailable);
    CHECK(s.wake == 600s);
}

namespace {
const std::string kCode = "0a1b2c3d4e5f6789";
const std::string kOpen = R"({"state":"open","id":"zoe","name":"zoe"})";
} // namespace

TEST_CASE("Online friends: the invitation link is asked to the server, a problem is told") {
    Setup s;
    s.syncWith(world("m1", ""));
    std::string code;
    s.answer("my_invite_link", 200, '"' + kCode + '"');
    s.friends->makeInviteLink([&](const std::string& c) { code = c; });
    s.run();
    CHECK(code == kCode);
    s.answer("stop_invite_link", 204);
    s.friends->stopInviteLink();
    s.run();
    s.answer("my_invite_link", 0);
    s.friends->makeInviteLink([&](const std::string&) { FAIL("no link was made"); });
    s.run();
    CHECK(s.told == std::vector<std::string>{"invite_stopped", "action_offline"});
}

TEST_CASE("Online friends: an opened link becomes a request, accepted or forgotten") {
    Setup s;
    s.syncWith(world("m1", ""));
    s.answer("look_invite_link", 200, kOpen);
    s.friends->openInviteLink(kCode);
    CHECK(s.friends->state().linkWaiting);
    s.run();
    CHECK_FALSE(s.friends->state().linkWaiting);
    REQUIRE(s.friends->state().requests.size() == 1);
    CHECK(s.friends->state().requests[0].name == "zoe");
    CHECK(s.friends->state().requests[0].byLink);

    s.answer("accept_invite_link", 0); // no network: it stays
    s.friends->accept("zoe");
    s.run();
    CHECK(s.told == std::vector<std::string>{"action_offline"});
    CHECK(s.friends->state().requests.size() == 1);

    s.answer("accept_invite_link", 200, R"("accepted")");
    s.friends->accept("zoe");
    s.run();
    CHECK(s.lastBodyOf("accept_invite_link") == R"({"link":")" + kCode + R"("})");
    CHECK(s.friends->state().requests.empty());

    s.friends->openInviteLink(kCode);
    s.run();
    s.friends->decline("zoe");
    s.run();
    CHECK(s.friends->state().requests.empty());
    CHECK(s.lastBodyOf("end_friendship").empty()); // the server is told nothing
}

TEST_CASE("Online friends: a link opened before the sign-in waits for it; a dead one is told") {
    Setup s(false);
    s.friends->sync();
    s.run();
    s.friends->openInviteLink(kCode);
    CHECK(s.friends->state().linkWaiting);
    CHECK(s.network.asked.empty());

    s.answer("look_invite_link", 200, kOpen);
    s.store.save(kSession);
    s.accounts.restore();
    s.syncWith(R"({"name":null})");
    CHECK(s.lastBodyOf("look_invite_link").empty()); // no Hurbex name yet
    s.syncWith(world("m1", ""));
    REQUIRE(s.friends->state().requests.size() == 1);

    // They asked the usual way meanwhile: one request, not two.
    s.syncWith(world("m2", "", 0, R"(,"requests":[{"id":"zoe","name":"zoe"}])"));
    REQUIRE(s.friends->state().requests.size() == 1);
    CHECK_FALSE(s.friends->state().requests[0].byLink);

    s.answer("look_invite_link", 200, R"({"state":"unknown"})");
    s.friends->openInviteLink(kCode);
    s.run();
    CHECK(s.told == std::vector<std::string>{"invite_unknown"});
    CHECK_FALSE(s.friends->state().linkWaiting);
}

TEST_CASE("Online friends: photos leave and come back as base64, and are known at once") {
    Setup s;
    s.syncWith(R"({"name":"me_","photo":null,"mark":"1","friends":[{"id":"a","name":"aya","photo":"0123456789abcdef0123456789abcdef"}]})");
    CHECK_FALSE(s.friends->state().myPhoto.has_value());
    CHECK(s.first().photo == "0123456789abcdef0123456789abcdef");
    std::string error = "?";
    s.answer("set_photo", 200, R"("fresh")");
    s.friends->sendPhoto("\xFF\xD8\xFF" "a", [&](const std::string& e) { error = e; });
    s.run();
    CHECK(error.empty());
    CHECK(s.lastBodyOf("set_photo") == R"({"photo":"/9j/YQ=="})");
    CHECK(s.friends->state().myPhoto == "fresh");
    s.answer("set_photo", 200, R"("")");
    s.friends->sendPhoto("", [&](const std::string& e) { error = e; });
    s.run();
    CHECK(s.lastBodyOf("set_photo") == R"({"photo":null})");
    CHECK(s.friends->state().myPhoto == "");

    // PostgreSQL cuts its base64 into lines.
    std::optional<std::vector<OnlinePhoto>> got;
    s.answer("get_photos", 200, R"([{"id":"a","photo":"h","image":"/9j/\nYQ=="}])");
    s.friends->askPhotos({"a", "b"}, [&](auto photos) { got = std::move(photos); });
    s.run();
    CHECK(s.lastBodyOf("get_photos") == R"({"players":["a","b"]})");
    REQUIRE(got);
    REQUIRE(got->size() == 1);
    CHECK(got->at(0).jpeg == "\xFF\xD8\xFF" "a");
    s.answer("get_photos", 0);
    s.friends->askPhotos({"a"}, [&](auto photos) { got = std::move(photos); });
    s.run();
    CHECK_FALSE(got.has_value());
}

namespace {
// A server where the player shows `library` and `figures`, and Bob the library `hash`.
std::string shelf(const std::string& mark, bool library, bool figures, const std::string& hash = {}) {
    const auto word = [](bool yes) { return std::string(yes ? "true" : "false"); };
    return R"({"name":"aya","sharing":true,"playing":null,"library_shown":)" + word(library) + R"(,"figures_shown":)" + word(figures) +
           R"(,"mark":")" + mark + R"(","friends":[{"id":"bob","name":"bob","online":true,"playing":"Iron Vale","since":1000000,"unread":0,"library":)" +
           (hash.empty() ? "null" : "\"" + hash + "\"") + R"(,"figures":)" + (hash.empty() ? "null" : R"({"level":7,"hours":120,"badges":4})") + "}]}";
}
int timesAsked(const Setup& s, const std::string& function) {
    return static_cast<int>(std::ranges::count(s.network.asked, kRpc + function));
}
} // namespace

TEST_CASE("Online friends: private, nothing of the library or the figures is read or sent") {
    Setup s;
    int read = 0;
    s.friends->setMine([&] { ++read; return std::vector<std::string>{"Ember Rift"}; }, [&] { ++read; return FriendFigures{}; });
    s.syncWith(shelf("a", false, false));
    CHECK(read == 0);
    CHECK(timesAsked(s, "set_library") == 0);
    CHECK(timesAsked(s, "set_figures") == 0);
    CHECK(s.friends->state().shown == ShownToFriends{});
}

TEST_CASE("Online friends: the library is sent once shown, again when it changes, and no more once private") {
    Setup s;
    std::vector<std::string> games = {"Iron Vale", "Ember Rift"};
    s.friends->setMine([&] { return games; }, [] { return FriendFigures{.level = 3, .hours = 20, .badges = 1}; });
    s.syncWith(shelf("a", false, false));

    s.answer("set_shown", 204);
    s.answer("set_library", 204);
    s.answer("sync_friends", 200, shelf("b", true, false));
    std::vector<std::string> answers;
    s.friends->setShown({.library = true}, [&](const std::string& error) { answers.push_back(error); });
    CHECK(s.friends->state().shown.library); // at once
    CHECK(timesAsked(s, "set_library") == 0); // but nothing leaves before the server agreed
    s.run();
    CHECK(answers == std::vector<std::string>{""});
    const std::string sent = R"({"games":"Ember Rift\nIron Vale"})";
    CHECK(s.lastBodyOf("set_library") == sent);
    CHECK(timesAsked(s, "set_figures") == 0); // the other choice stays private

    s.syncWith(R"({"same":true})");
    CHECK(timesAsked(s, "set_library") == 1); // nothing changed
    games.pop_back(); // hidden, or uninstalled
    s.syncWith(R"({"same":true})");
    CHECK(timesAsked(s, "set_library") == 2);
    const std::string less = R"({"games":"Iron Vale"})";
    CHECK(s.lastBodyOf("set_library") == less);

    s.answer("sync_friends", 200, shelf("c", false, false));
    s.friends->setShown({}, [](const std::string&) {});
    s.run();
    games.emplace_back("Another");
    s.syncWith(R"({"same":true})");
    CHECK(timesAsked(s, "set_library") == 2);
}

TEST_CASE("Online friends: a library that could not be sent is sent again") {
    Setup s;
    s.friends->setMine([] { return std::vector<std::string>{"Iron Vale"}; }, [] { return FriendFigures{.level = 3, .hours = 20, .badges = 1}; });
    s.answer("set_library", 0);
    s.answer("set_figures", 500);
    s.syncWith(shelf("a", true, true));
    s.syncWith(R"({"same":true})");
    CHECK(timesAsked(s, "set_library") == 2);
    const std::string figures = R"({"level":3,"hours":20,"badges":1})";
    CHECK(s.lastBodyOf("set_figures") == figures);
    CHECK(timesAsked(s, "set_figures") == 2);
}

TEST_CASE("Online friends: a choice the server did not take comes back as it was") {
    Setup s;
    s.syncWith(shelf("a", true, false));
    s.answer("set_shown", 0);
    s.answer("sync_friends", 200, R"({"same":true})");
    std::string said;
    s.friends->setShown({}, [&](const std::string& error) { said = error; });
    CHECK_FALSE(s.friends->state().shown.library);
    s.run();
    CHECK(said == "offline");
    CHECK(s.friends->state().shown.library); // still public: the screen must not say otherwise

    s.answer("set_sharing", 500);
    s.friends->setSharing(false);
    s.run();
    CHECK(s.friends->state().sharing);
    CHECK(s.told == std::vector<std::string>{"action_offline"});
}

TEST_CASE("Online friends: the library of a friend, asked when it is needed only") {
    Setup s;
    s.syncWith(shelf("a", false, false));
    CHECK(s.first().library.empty());
    CHECK_FALSE(s.first().figures);
    s.friends->askLibrary("bob");
    s.friends->askLibrary("nobody");
    s.run();
    CHECK(timesAsked(s, "get_library") == 0); // private

    s.syncWith(shelf("b", false, false, "h1"));
    CHECK(s.first().figures == FriendFigures{.level = 7, .hours = 120, .badges = 4});
    CHECK_FALSE(s.first().gamesKnown);
    s.answer("get_library", 200, R"("Ember Rift\nIron Vale")");
    s.friends->askLibrary("bob");
    s.friends->askLibrary("bob"); // already on its way
    s.run();
    CHECK(timesAsked(s, "get_library") == 1);
    REQUIRE(s.first().gamesKnown);
    REQUIRE(s.first().games.size() == 2);
    CHECK(s.first().games[0].name == "Ember Rift");
    s.friends->askLibrary("bob");
    CHECK(timesAsked(s, "get_library") == 1); // known

    s.syncWith(shelf("c", false, false, "h2")); // it changed: the old one stays until the new one comes
    CHECK(s.first().games.size() == 2);
    s.answer("get_library", 200, R"("Iron Vale")");
    s.friends->askLibrary("bob");
    s.run();
    CHECK(s.first().games.size() == 1);

    s.syncWith(shelf("d", false, false)); // private again: forgotten, only the game being played is known
    CHECK_FALSE(s.first().gamesKnown);
    REQUIRE(s.first().games.size() == 1);
    CHECK(s.first().games[0].name == "Iron Vale");
}

TEST_CASE("Online friends: a friend removed or a player blocked: the server is told, then the player") {
    Setup s;
    s.syncWith(world("m1", ""));
    s.answer("end_friendship", 204);
    s.friends->remove("bob");
    s.run();
    CHECK(s.lastBodyOf("end_friendship") == R"({"player":"bob"})");
    s.answer("block_player", 204);
    s.friends->block("bob");
    s.run();
    CHECK(s.lastBodyOf("block_player") == R"({"player":"bob"})");
    s.answer("block_player", 0); // no network: nothing happened, and it is said
    s.friends->block("bob");
    s.run();
    CHECK(s.told == std::vector<std::string>{"removed_toast", "blocked_toast", "action_offline"});
    CHECK(s.friends->state().friends.size() == 1); // the server decides who is a friend
}

TEST_CASE("Online friends: what a blocked player wrote in a group is hidden, and comes back once unblocked") {
    const std::string groups = R"(,"groups":[{"id":"g","name":"Trio","members":[{"id":"zed","name":"zed"}],"unread":0}])";
    const std::string line = R"(,"group_messages":[{"id":4,"group":"g","from":"zed","from_name":"zed","text":"Yo","at":2000000}])";
    Setup s;
    s.syncWith(world("m1", "", 0, groups + line));
    REQUIRE(s.friends->state().groups.at(0).messages.size() == 1);
    s.syncWith(world("m2", "", 0, groups + R"(,"blocked":[{"id":"zed","name":"zed"}])"));
    CHECK(s.friends->state().groups.at(0).messages.empty());
    CHECK(isBlocked(s.friends->state(), "zed"));

    std::string error = "?";
    s.answer("unblock_player", 0);
    s.friends->unblock("zed", [&](const std::string& e) { error = e; });
    s.run();
    CHECK(error == "offline");
    CHECK(isBlocked(s.friends->state(), "zed"));
    s.answer("unblock_player", 204);
    s.answer("sync_friends", 200, world("m3", "", 0, groups + line));
    s.friends->unblock("zed", [&](const std::string& e) { error = e; });
    s.run();
    CHECK(error.empty());
    CHECK_FALSE(isBlocked(s.friends->state(), "zed"));
    CHECK(s.friends->state().groups.at(0).messages.size() == 1); // once, not twice
    // Everything is asked again: the lines written while they were blocked were never received.
    CHECK(s.lastBodyOf("sync_friends").find(R"("after_group_message":0)") != std::string::npos);
}

TEST_CASE("Online friends: deleting the account signs out and forgets everything, only when the server did it") {
    Setup s;
    s.syncWith(world("m1", kHello));
    std::string error = "?";
    s.friends->deleteAccount([&](const std::string& e) { error = e; }); // no network
    s.run();
    CHECK(error == "offline");
    CHECK(s.accounts.account());
    CHECK(s.friends->state().friends.size() == 1);
    s.answer("delete_account", 400, "{}");
    s.friends->deleteAccount([&](const std::string& e) { error = e; });
    s.run();
    CHECK(error == "action_failed");
    CHECK(s.accounts.account());

    s.answer("delete_account", 204);
    s.friends->deleteAccount([&](const std::string& e) { error = e; });
    s.run();
    CHECK(error.empty());
    CHECK_FALSE(s.accounts.account());
    CHECK_FALSE(s.store.load()); // the session kept on the PC too
    CHECK(s.friends->state().link == FriendsLink::SignedOut);
    CHECK(s.friends->state().friends.empty());
}

TEST_CASE("Online friends: written too fast, the messages wait and leave by themselves, in order") {
    Setup s;
    s.syncWith(world("m1", ""));
    s.answer("send_message", 429, R"({"code":"PT429","message":"too_fast"})");
    s.friends->send("bob", "one");
    s.friends->send("bob", "two");
    s.run();
    CHECK(s.told == std::vector<std::string>{"message_too_fast"}); // once, not for each message
    CHECK(s.friends->state().link == FriendsLink::Ready);          // not "no connection"
    CHECK(s.first().messages.size() == 2);                        // nothing written is lost

    const auto sent = [&s] { return std::ranges::count(s.network.asked, kRpc + "send_message"); };
    const auto before = sent();
    s.answer("send_message", 204);
    s.syncWith(world("m2", ""));
    s.friends->send("bob", "three");
    s.run();
    CHECK(sent() == before); // too early, for the new one as well
    s.clock += 31s;
    s.syncWith(world("m3", ""));
    CHECK(sent() == before + 3);
    const std::string last = R"({"player":"bob","message":"three","key":"key-3"})";
    CHECK(s.lastBodyOf("send_message") == last);
}

TEST_CASE("Online friends: messages written without a network are still there after a restart, and leave once, in order") {
    Setup s;
    s.syncWith(world("m1", kHello));
    s.answer("send_message", 0);
    s.answer("sync_friends", 0);
    for (const char* text : {"one", "two \"quoted\"", "three"}) {
        s.friends->send("bob", text);
        s.run();
    }
    REQUIRE(s.first().messages.size() == 4);
    CHECK_FALSE(s.first().messages[0].late);
    CHECK(s.first().messages[1].late); // the player sees that it waits
    CHECK(s.first().messages[3].late);
    const auto tries = s.bodiesOf("send_message").size();

    s.start(); // closed, then opened again, still without a network, then with it
    s.friends->sync();
    s.run();
    CHECK(s.bodiesOf("send_message").size() == tries);
    s.answer("send_message", 204);
    s.syncWith(world("m2", kHello));
    REQUIRE(s.first().messages.size() == 4);
    CHECK(s.first().messages[1].text == "one");
    CHECK_FALSE(s.first().messages[1].late);
    const auto sent = s.bodiesOf("send_message");
    REQUIRE(sent.size() == tries + 3);
    const std::string second = R"({"player":"bob","message":"two \"quoted\"","key":"key-2"})";
    CHECK(sent[tries].find("key-1") != std::string::npos); // the same key as before the restart
    CHECK(sent[tries + 1] == second);
    CHECK(sent[tries + 2].find("key-3") != std::string::npos);

    s.start();
    s.syncWith(world("m3", kHello));
    CHECK(s.bodiesOf("send_message").size() == tries + 3); // nothing is left to send
    CHECK(s.first().messages.size() == 1);
}

TEST_CASE("Online friends: a server that answers everything but the messages is not asked in a loop") {
    Setup s;
    s.syncWith(world("m1", ""));
    s.answer("sync_friends", 200, R"({"same":true})");
    s.answer("send_message", 503);
    s.friends->send("bob", "one");
    s.run(); // would never end
    CHECK(s.bodiesOf("send_message").size() == 2);
    s.answer("send_message", 204);
    s.clock += 31s;
    s.friends->sync();
    s.run();
    CHECK(s.bodiesOf("send_message").size() == 3);
}

TEST_CASE("Online friends: one message at a time leaves for a conversation, the other conversations do not wait") {
    Setup s;
    s.syncWith(world("m1", "", 0, R"(,"groups":[{"id":"g1","name":"Trio","game":null,"unread":0,"members":[],"plan":null}])"));
    s.network.hold = true;
    s.friends->send("bob", "one");
    s.friends->send("bob", "two");
    s.friends->sendToGroup("g1", "hello");
    CHECK(s.bodiesOf("send_message").size() == 1);
    CHECK(s.bodiesOf("send_group_message").size() == 1);
    s.answer("send_message", 204);
    REQUIRE(s.network.answerNext());
    s.run();
    CHECK(s.bodiesOf("send_message").size() == 2);
    CHECK_FALSE(s.first().messages[1].late); // it only waits for its turn
}

TEST_CASE("Online friends: what waits belongs to one account, and goes away with it") {
    Setup s;
    s.syncWith(world("m1", ""));
    s.answer("send_message", 0);
    s.answer("sync_friends", 0);
    s.friends->send("bob", "for bob");
    s.run();
    s.accounts.signOut();
    s.friends->sync();
    s.run();

    s.store.save(R"({"access_token":"A","refresh_token":"R","expires_at":9000,"user":{"id":"other","email":"o@example.com"}})");
    s.accounts.restore();
    s.answer("send_message", 204);
    const auto tries = s.bodiesOf("send_message").size();
    s.syncWith(world("m1", ""));
    CHECK(s.first().messages.empty()); // somebody else, on the same PC
    CHECK(s.bodiesOf("send_message").size() == tries);
    s.accounts.signOut();
    s.friends->sync();
    s.run();

    s.store.save(kSession); // the first one is back
    s.accounts.restore();
    s.answer("send_message", 0);
    s.syncWith(world("m1", ""));
    REQUIRE(s.first().messages.size() == 1);
    CHECK(s.first().messages[0].text == "for bob");
    s.answer("delete_account", 204);
    s.friends->deleteAccount([](const std::string&) {});
    s.run();
    for (const auto& [name, value] : s.pc.settings) {
        CHECK(value.find("for bob") == std::string::npos);
    }
}

TEST_CASE("Online friends: a message of the player is taken back, here and on the server") {
    Setup s;
    s.syncWith(world("m1", kHello + R"(,{"id":8,"with":"bob","mine":true,"text":"Oups","at":5100000,"key":null})", 0,
                     R"(,"groups":[{"id":"g1","name":"Trio","game":null,"unread":0,"members":[],"plan":null}],
        "group_messages":[{"id":3,"group":"g1","from":null,"from_name":null,"text":"Oups","at":3000000,"key":null}])"));
    REQUIRE(s.first().messages.size() == 2);
    s.answer("sync_friends", 200, R"({"same":true})");
    s.answer("delete_message", 0);
    s.friends->erase("bob", s.first().messages[1].id);
    s.run();
    CHECK(s.first().messages.size() == 2); // still there for the friend: still there for the player
    CHECK(s.told == std::vector<std::string>{"action_offline"});

    s.answer("delete_message", 200, R"("bob")");
    s.friends->erase("bob", s.first().messages[1].id);
    s.run();
    const std::string eight = R"({"message":8})", three = R"({"message":3})";
    CHECK(s.lastBodyOf("delete_message") == eight);
    CHECK(s.first().messages.size() == 1);

    s.answer("delete_group_message", 200, R"("g1")");
    s.friends->eraseInGroup("g1", s.friends->state().groups.at(0).messages.at(0).id);
    s.run();
    CHECK(s.lastBodyOf("delete_group_message") == three);
    CHECK(s.friends->state().groups[0].messages.empty());
}

TEST_CASE("Online friends: a message erased by who wrote it goes away") {
    Setup s;
    const std::string group = R"("groups":[{"id":"g1","name":"Trio","game":null,"unread":0,"members":[],"plan":null}])";
    s.syncWith(world("m1", kHello, 1, "," + group + R"(,"group_messages":[{"id":3,"group":"g1","from":"eva","from_name":"eva","text":"Oups","at":3000000,"key":null}])"));
    REQUIRE(s.first().messages.size() == 1);
    s.syncWith(world("m2", "", 0, "," + group + R"(,"erased":[7],"group_erased":[3])"));
    CHECK(s.first().messages.empty());
    CHECK(s.friends->state().groups.at(0).messages.empty());
}

TEST_CASE("Online friends: a message that did not leave yet can be taken back, even when it is on its way") {
    Setup s;
    s.syncWith(world("m1", ""));
    s.answer("send_message", 0);
    s.answer("sync_friends", 0);
    s.friends->send("bob", "never");
    s.run();
    s.friends->erase("bob", s.first().messages.at(0).id);
    s.run();
    CHECK(s.first().messages.empty());
    CHECK(s.bodiesOf("delete_message").empty()); // the server never had it
    const auto tries = s.bodiesOf("send_message").size();
    s.syncWith(world("m2", ""));
    CHECK(s.bodiesOf("send_message").size() == tries);

    s.network.hold = true;
    s.friends->send("bob", "too late");
    s.friends->erase("bob", s.first().messages.at(0).id);
    CHECK(s.first().messages.empty());
    s.network.hold = false;
    s.answer("send_message", 204);
    s.answer("delete_message", 200, R"("bob")");
    while (s.network.answerNext()) {
    }
    s.run();
    s.network.hold = true;
    s.answer("sync_friends", 200, world("m3", R"({"id":9,"with":"bob","mine":true,"text":"too late","at":5100000,"key":"key-2"})"));
    s.friends->sync();
    REQUIRE(s.network.answerNext());
    s.run();
    CHECK(s.first().messages.empty());
    s.network.hold = false;
    s.answer("sync_friends", 200, R"({"same":true})"); // the server sends it once
    while (s.network.answerNext()) {
    }
    s.run();
    CHECK(s.first().messages.empty());
    const std::string nine = R"({"message":9})";
    CHECK(s.lastBodyOf("delete_message") == nine);
}

TEST_CASE("Online friends: a message taken back while it leaves stays taken back after a restart") {
    Setup s;
    s.syncWith(world("m1", ""));
    s.network.hold = true;
    s.friends->send("bob", "oops");
    s.friends->erase("bob", s.first().messages.at(0).id);
    s.network.waiting.clear(); // closed before the server answered; it has the message
    s.network.hold = false;
    for (const auto& [name, value] : s.pc.settings) {
        CHECK(value.find("oops") == std::string::npos); // its text does not stay on the PC
    }

    s.start();
    s.network.hold = true;
    s.answer("delete_message", 200, R"("bob")");
    s.answer("sync_friends", 200, world("m2", R"({"id":9,"with":"bob","mine":true,"text":"oops","at":5100000,"key":"key-1"})"));
    s.friends->sync();
    REQUIRE(s.network.answerNext());
    s.run();
    CHECK(s.first().messages.empty());
    const std::string nine = R"({"message":9})";
    CHECK(s.lastBodyOf("delete_message") == nine);
}

TEST_CASE("Online friends: the screen that plans a game or makes a group is told what became of it") {
    Setup s;
    s.syncWith(R"({"name":"aya","sharing":true,"playing":null,"mark":"m1","friends":[
        {"id":"bob","name":"bob","online":true,"playing":null,"since":null,"last_seen":null,"unread":0},
        {"id":"eva","name":"eva","online":true,"playing":null,"since":null,"last_seen":null,"unread":0}],"messages":[]})");
    s.answer("sync_friends", 200, R"({"same":true})");
    std::vector<std::string> said;
    const auto done = [&said](const std::string& problem) { said.push_back(problem); };
    s.friends->createGroup("Trio", {"bob"}, "", done); // one friend only: nothing is asked
    CHECK(s.bodiesOf("create_group").empty());
    REQUIRE(said.size() == 1);
    CHECK_FALSE(said[0].empty());
    said.clear();

    s.answer("create_group", 403, R"({"code":"42501","message":"not_together"})"); // one of them blocked the other
    s.friends->createGroup("Trio", {"bob", "eva"}, "", done);
    s.run();
    s.answer("create_group", 0);
    s.friends->createGroup("Trio", {"bob", "eva"}, "", done);
    s.run();
    s.answer("create_group", 200, R"("g1")");
    s.friends->createGroup("Trio", {"bob", "eva"}, "", done);
    s.run();
    s.answer("plan_game", 403, "{}");
    s.friends->plan("bob", "Iron Vale", s.clock + 1h, done);
    s.run();
    CHECK(said == std::vector<std::string>{"group_refused", "action_offline", "", "action_failed"});
    CHECK(s.told.empty()); // said by the screen, not twice
}

TEST_CASE("Online friends: any other action done too fast says so, and is not taken for a lost connection") {
    Setup s;
    s.syncWith(world("m1", ""));
    for (const char* function : {"ask_friend", "send_invite", "choose_name"}) {
        s.answer(function, 429, R"({"code":"PT429","message":"too_fast"})");
    }
    s.friends->ask("carl");
    s.friends->invite("bob", "Iron Vale");
    s.run();
    CHECK(s.told == std::vector<std::string>{"too_fast", "too_fast"});
    std::string said;
    s.friends->chooseName("aya2", true, [&said](const std::string& error) { said = error; });
    s.run();
    CHECK(said == "too_fast");
    CHECK(s.friends->state().link == FriendsLink::Ready);
}

TEST_CASE("Online friends: the public page has a link once the server gave it, and none once turned off") {
    Setup s;
    s.syncWith(shelf("a", true, false));
    CHECK(s.friends->state().page.empty());

    std::vector<std::string> said;
    const auto keep = [&](const std::string& error) { said.push_back(error); };
    s.answer("set_public_page", 200, R"("0123456789abcdef")");
    s.friends->setPage(true, keep);
    CHECK(s.friends->state().page.empty()); // not before the answer
    s.run();
    CHECK(s.friends->state().page == "0123456789abcdef");

    s.answer("set_public_page", 0);
    s.friends->setPage(false, keep);
    s.run();
    CHECK(s.friends->state().page == "0123456789abcdef"); // still on: the screen must not say otherwise

    s.answer("set_public_page", 200, "null");
    s.friends->setPage(false, keep);
    s.run();
    CHECK(s.friends->state().page.empty());
    const std::vector<std::string> expected{"", "offline", ""};
    CHECK(said == expected);
}
