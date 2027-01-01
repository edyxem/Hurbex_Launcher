// Tests of the notifications of the friends (src/services/notifications/FriendsNotifier.cpp),
// with the fake friends of --demo.
#include "MemoryStorage.h"
#include "hurbex/core/EventBus.h"
#include "hurbex/notifications/FriendsNotifier.h"
#include "hurbex/social/DemoFriends.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>

using namespace hurbex;
using namespace std::chrono_literals;
using Kind = NotificationKind;

namespace {

// Hurbex with its fake friends; `restart` = a new FriendsNotifier on the same database.
struct World {
    Clock::time_point now = Clock::time_point(std::chrono::hours(24 * 20000));
    test::MemoryStorage storage;
    EventBus bus;
    NotificationService service{storage, bus, [this] { return now; }};
    DemoFriends friends{{"G1", "G2", "G3", "G4", "G5", "G6", "G7"}, [](const std::string& key) { return key; }, [this] { return now; }};
    std::unique_ptr<FriendsNotifier> notifier;
    std::vector<Notification> news; // of the last check that had some
    int alerts = 0;
    std::optional<Clock::time_point> wakeAt;

    World() {
        restart();
        friends.onChanged([this] { notifier->check(); });
        notifier->check();
    }
    void restart() {
        notifier = std::make_unique<FriendsNotifier>(friends, service, storage, [this] { return now; });
        notifier->setOnNews([this](const std::vector<Notification>& n) {
            news = n;
            ++alerts;
        });
        notifier->setWakeAt([this](std::optional<Clock::time_point> at) { wakeAt = at; });
    }
    [[nodiscard]] std::vector<Notification> of(Kind kind, const std::string& source) const {
        std::vector<Notification> found;
        for (const auto& n : service.latest(200)) {
            if (n.kind == kind && n.source == source) {
                found.push_back(n);
            }
        }
        return found;
    }
};

} // namespace

TEST_CASE("Friends notifier: tells what waits at the start, in one go") {
    const World w;
    CHECK(w.alerts == 1);
    CHECK(w.of(Kind::FriendRequest, "noah").size() == 1);
    CHECK(w.of(Kind::FriendRequest, "ines").size() == 1);
    REQUIRE(w.of(Kind::FriendMessage, "moussa").size() == 1);
    CHECK(w.of(Kind::FriendMessage, "moussa")[0].count == 1);
    REQUIRE(w.of(Kind::GroupMessage, "group-night").size() == 1);
    CHECK(w.of(Kind::GroupMessage, "group-night")[0].count == 2);
    REQUIRE(w.of(Kind::FriendInvite, "aya").size() == 1);
    CHECK(w.of(Kind::FriendInvite, "aya")[0].game == "G1");
    CHECK(w.of(Kind::GroupInvite, "group-squad").size() == 1);
    CHECK(w.of(Kind::FriendMessage, "yann").empty()); // already read
}

TEST_CASE("Friends notifier: told once, even after a restart or a deleted notification") {
    World w;
    w.service.clear(); // the player empties the panel
    w.notifier->check();
    w.restart();
    w.notifier->check();
    CHECK(w.alerts == 1);
    CHECK(w.service.latest().empty());
}

TEST_CASE("Friends notifier: several messages of a friend make one line, with the right count") {
    World w;
    w.friends.receive("yann", "a");
    w.friends.receive("yann", "b");
    CHECK(w.alerts == 3);
    const auto lines = w.of(Kind::FriendMessage, "yann");
    REQUIRE(lines.size() == 1);
    CHECK(lines[0].count == 2);
    CHECK_FALSE(lines[0].read);
}

TEST_CASE("Friends notifier: never the text of a message") {
    World w;
    w.friends.receive("yann", "a secret");
    for (const auto& n : w.service.latest(200)) {
        CHECK(n.detail.find("secret") == std::string::npos);
        CHECK(n.game.find("secret") == std::string::npos);
    }
    CHECK(w.storage.setting("friends.told").value_or("").find("secret") == std::string::npos);
}

TEST_CASE("Friends notifier: what is dealt with goes away, wherever it was done") {
    World w;
    w.friends.markRead("moussa");
    CHECK(w.of(Kind::FriendMessage, "moussa").empty());
    w.friends.markGroupRead("group-night");
    CHECK(w.of(Kind::GroupMessage, "group-night").empty());
    w.friends.decline("ines");
    CHECK(w.of(Kind::FriendRequest, "ines").empty());
    const auto& aya = w.friends.state().friends[0];
    w.friends.answerInvite("aya", aya.messages.back().id, FriendMessage::Answer::Later);
    CHECK(w.of(Kind::FriendInvite, "aya").empty());
    w.friends.leaveGroup("group-squad");
    CHECK(w.of(Kind::GroupInvite, "group-squad").empty());
    CHECK(w.alerts == 1); // nothing of that is news
}

TEST_CASE("Friends notifier: the player's own messages and invitations tell nothing") {
    World w;
    w.friends.send("aya", "hello");
    w.friends.sendToGroup("group-night", "hello");
    w.friends.invite("yann", "G3");
    CHECK(w.alerts == 1);
}

TEST_CASE("Friends notifier: a planned game is told 15 minutes before, once, then goes away") {
    World w;
    const auto start = w.now + 3h;
    w.friends.plan("yann", "G3", start, {});
    CHECK(w.alerts == 1);
    REQUIRE(w.wakeAt);
    CHECK(*w.wakeAt == start - 15min);

    w.now = *w.wakeAt;
    w.notifier->check();
    CHECK(w.alerts == 2);
    REQUIRE(w.of(Kind::PlanSoon, "yann").size() == 1);
    CHECK(w.of(Kind::PlanSoon, "yann")[0].count == 15);
    REQUIRE(w.wakeAt);
    CHECK(*w.wakeAt == start);

    w.now += 5min;
    w.notifier->check();
    CHECK(w.alerts == 2);

    w.now = start;
    w.notifier->check();
    CHECK(w.of(Kind::PlanSoon, "yann").empty());
    CHECK((!w.wakeAt || *w.wakeAt > start)); // only for the end of an invitation
}

TEST_CASE("Friends notifier: a game planned a moment before its start is told at once; a past one never") {
    World w;
    w.friends.plan("yann", "G3", w.now + 5min, {});
    REQUIRE(w.of(Kind::PlanSoon, "yann").size() == 1);
    CHECK(w.of(Kind::PlanSoon, "yann")[0].count == 5);
    w.friends.plan("yann", "G3", w.now - 1min, {}); // the PC was asleep at that time
    CHECK(w.of(Kind::PlanSoon, "yann").empty());
}

namespace {
// Friends whose state the test writes itself (what a server would send).
struct GivenFriends final : IFriends {
    FriendsState s;
    [[nodiscard]] const FriendsState& state() const override { return s; }
    void onChanged(std::function<void()>) override {}
    void onTold(std::function<void(const std::string&, const std::string&)>) override {}
    void chooseName(const std::string&, bool) override {}
    void setSharing(bool) override {}
    void askLibrary(const FriendId&) override {}
    void ask(const std::string&) override {}
    void accept(const FriendId&) override {}
    void decline(const FriendId&) override {}
    void cancel(const FriendId&) override {}
    void askSuggested(const FriendId&) override {}
    void remove(const FriendId&) override {}
    void block(const FriendId&) override {}
    void makeInviteLink(std::function<void(const std::string&)>) override {}
    void stopInviteLink() override {}
    void openInviteLink(const std::string&) override {}
    void send(const FriendId&, const std::string&) override {}
    void erase(const FriendId&, std::int64_t) override {}
    void markRead(const FriendId&) override {}
    void invite(const FriendId&, const std::string&) override {}
    void answerInvite(const FriendId&, std::int64_t, FriendMessage::Answer) override {}
    void plan(const FriendId&, const std::string&, Clock::time_point, Done) override {}
    void createGroup(const std::string&, const std::vector<FriendId>&, const std::string&, Done) override {}
    void addToGroup(const std::string&, const FriendId&, Done) override {}
    void leaveGroup(const std::string&) override {}
    void sendToGroup(const std::string&, const std::string&) override {}
    void eraseInGroup(const std::string&, std::int64_t) override {}
    void markGroupRead(const std::string&) override {}
    void inviteGroup(const std::string&, const std::string&) override {}
    void answerGroupInvite(const std::string&, std::int64_t, FriendMessage::Answer) override {}
    void planWithGroup(const std::string&, const std::string&, Clock::time_point, Done) override {}
};
} // namespace

TEST_CASE("Friends notifier: an accepted request is told, even when it was accepted while Hurbex was closed") {
    test::MemoryStorage storage;
    EventBus bus;
    NotificationService service(storage, bus);
    GivenFriends friends;
    friends.s.sent = {{"sent-1", "Lina"}, {"sent-2", "Omar"}};
    FriendsNotifier(friends, service, storage).check();
    CHECK(service.latest().empty());

    friends.s.sent.clear(); // Lina said yes, the request to Omar was cancelled
    friends.s.friends = {{.id = "lina-id", .name = "Lina"}};
    FriendsNotifier(friends, service, storage).check();
    FriendsNotifier(friends, service, storage).check();
    const auto list = service.latest();
    REQUIRE(list.size() == 1);
    CHECK(list[0].kind == Kind::FriendAccepted);
    CHECK(list[0].source == "lina-id");
}

TEST_CASE("Friends notifier: an unread invitation is not also counted as a message") {
    test::MemoryStorage storage;
    EventBus bus;
    NotificationService service(storage, bus);
    GivenFriends friends;
    friends.s.friends = {{.id = "a", .name = "A", .messages = {{.id = 1, .text = "x"}, {.id = 2, .inviteGame = "G", .at = Clock::now()}}, .unread = 1}};
    FriendsNotifier(friends, service, storage).check();
    const auto list = service.latest();
    REQUIRE(list.size() == 1);
    CHECK(list[0].kind == Kind::FriendInvite);
}

TEST_CASE("Friends notifier: before the first answer of the server, nothing is forgotten") {
    test::MemoryStorage storage;
    EventBus bus;
    NotificationService service(storage, bus);
    GivenFriends friends;
    friends.s.requests = {{.id = "zoe", .name = "Zoe"}};
    FriendsNotifier(friends, service, storage).check();
    REQUIRE(service.latest().size() == 1);

    GivenFriends starting; // Hurbex starts again: the list is empty because nobody answered yet
    starting.s.link = FriendsLink::Connecting;
    FriendsNotifier(starting, service, storage).check();
    CHECK(service.latest().size() == 1);
    FriendsNotifier(friends, service, storage).check();
    CHECK(service.latest().size() == 1); // told once
}

TEST_CASE("Friends notifier: signed out, what waited for an answer goes away, and is told again after a sign-in") {
    test::MemoryStorage storage;
    EventBus bus;
    NotificationService service(storage, bus);
    GivenFriends friends;
    friends.s.requests = {{.id = "zoe", .name = "Zoe"}};
    friends.s.friends = {{.id = "lina", .name = "Lina", .byLink = true}};
    FriendsNotifier(friends, service, storage).check();
    REQUIRE(service.latest().size() == 2);

    GivenFriends out; // signed out, or the account was deleted
    out.s.link = FriendsLink::SignedOut;
    FriendsNotifier(out, service, storage).check();
    REQUIRE(service.latest().size() == 1);
    CHECK(service.latest()[0].kind == Kind::FriendAccepted); // good news stays

    FriendsNotifier(friends, service, storage).check();
    CHECK(service.latest().size() == 2); // the request again, not the good news
}

TEST_CASE("Friends notifier: an invitation the friend accepts is told once, a refused one is not") {
    test::MemoryStorage storage;
    EventBus bus;
    NotificationService service(storage, bus);
    GivenFriends friends;
    friends.s.friends = {{.id = "a", .name = "A", .messages = {{.id = 1, .mine = true, .inviteGame = "Old", .answer = FriendMessage::Answer::Accepted},
                                                               {.id = 3, .mine = true, .inviteGame = "G"},
                                                               {.id = 5, .mine = true, .inviteGame = "H"}}}};
    FriendsNotifier(friends, service, storage).check();
    CHECK(service.latest().empty()); // "Old" was answered before this Hurbex knew it: old news

    friends.s.friends[0].messages[1].answer = FriendMessage::Answer::Accepted; // Hurbex was closed meanwhile
    friends.s.friends[0].messages[2].answer = FriendMessage::Answer::Declined;
    FriendsNotifier(friends, service, storage).check();
    FriendsNotifier(friends, service, storage).check();
    const auto list = service.latest();
    REQUIRE(list.size() == 1);
    CHECK(list[0].kind == Kind::InviteAccepted);
    CHECK(list[0].game == "G");
    CHECK(list[0].source == "a");
}

TEST_CASE("Friends notifier: somebody who came through the player's link is told once") {
    test::MemoryStorage storage;
    EventBus bus;
    NotificationService service(storage, bus);
    GivenFriends friends;
    friends.s.friends = {{.id = "zoe", .name = "Zoe", .byLink = true}, {.id = "bob", .name = "Bob"}};
    FriendsNotifier(friends, service, storage).check();
    FriendsNotifier(friends, service, storage).check(); // Hurbex restarted
    const auto list = service.latest();
    REQUIRE(list.size() == 1);
    CHECK(list[0].kind == Kind::FriendAccepted);
    CHECK(list[0].detail == "Zoe");
}

TEST_CASE("Friends notifier: an invitation put off, then accepted, is told") {
    test::MemoryStorage storage;
    EventBus bus;
    NotificationService service(storage, bus);
    GivenFriends friends;
    friends.s.friends = {{.id = "a", .name = "A", .messages = {{.id = 3, .mine = true, .inviteGame = "G"}}}};
    FriendsNotifier notifier(friends, service, storage);
    notifier.check();
    friends.s.friends[0].messages[0].answer = FriendMessage::Answer::Later;
    notifier.check();
    CHECK(service.latest().empty()); // "later" is not news
    friends.s.friends[0].messages[0].answer = FriendMessage::Answer::Accepted;
    notifier.check();
    REQUIRE(service.latest().size() == 1);
    CHECK(service.latest()[0].kind == Kind::InviteAccepted);
}

TEST_CASE("Friends notifier: an invitation goes away once it is over, by itself") {
    test::MemoryStorage storage;
    EventBus bus;
    Clock::time_point now{std::chrono::hours(24 * 20000)};
    NotificationService service(storage, bus, [&now] { return now; });
    GivenFriends friends;
    friends.s.friends = {{.id = "a", .name = "A", .messages = {{.id = 3, .inviteGame = "G", .at = now}, {.id = 1, .inviteGame = "Old", .at = now - 24h}}}};
    FriendsNotifier notifier(friends, service, storage, [&now] { return now; });
    std::optional<Clock::time_point> wake;
    notifier.setWakeAt([&wake](std::optional<Clock::time_point> at) { wake = at; });
    notifier.check();
    REQUIRE(service.latest().size() == 1);
    CHECK(service.latest()[0].game == "G");
    REQUIRE(wake);
    CHECK(*wake == now + 4h);
    now = *wake;
    notifier.check();
    CHECK(service.latest().empty());
    CHECK_FALSE(wake);
}

TEST_CASE("Friends notifier: the last message taken back does not tell the ones before again") {
    test::MemoryStorage storage;
    EventBus bus;
    NotificationService service(storage, bus);
    GivenFriends friends;
    friends.s.friends = {{.id = "a", .name = "A", .messages = {{.id = 9, .text = "x"}, {.id = 10, .text = "y"}}, .unread = 2}};
    FriendsNotifier notifier(friends, service, storage);
    notifier.check();
    service.clear(); // the player saw it
    friends.s.friends[0].messages.pop_back();
    friends.s.friends[0].unread = 1;
    notifier.check();
    CHECK(service.latest().empty());
    friends.s.friends[0].messages.push_back({.id = 11, .text = "z"});
    friends.s.friends[0].unread = 2;
    notifier.check();
    CHECK(service.latest().size() == 1);
}
