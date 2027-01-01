// Tests of the fake friends of --demo (src/services/social/DemoFriends.cpp).
#include "hurbex/core/FriendsRules.h"
#include "hurbex/social/DemoFriends.h"

#include <catch2/catch_test_macros.hpp>

#include <set>

using namespace hurbex;
using namespace std::chrono_literals;

namespace {
const Clock::time_point kNow = Clock::time_point(std::chrono::hours(24 * 20000));

DemoFriends make() {
    return DemoFriends({"G1", "G2", "G3", "G4", "G5", "G6", "G7"}, [](const std::string& key) { return key; },
                       [] { return kNow; });
}
} // namespace

TEST_CASE("Demo friends: the ones of the mockup, playing games of the library") {
    const DemoFriends friends = make();
    const auto& s = friends.state();
    REQUIRE(s.friends.size() == 5);
    CHECK(s.friends[0].playing == "G1");
    CHECK(s.friends[3].playing.empty());
    CHECK(s.requests.size() == 2);
    REQUIRE(s.plans.size() == 1);
    CHECK(s.plans[0].at > kNow);
    for (std::size_t i = 1; i < s.activity.size(); ++i) {
        CHECK(s.activity[i - 1].at >= s.activity[i].at); // newest first
    }
}

TEST_CASE("Demo friends: a request accepted makes a friend, a declined one goes away") {
    DemoFriends friends = make();
    int changes = 0;
    friends.onChanged([&changes] { ++changes; });
    friends.accept("noah");
    REQUIRE(friends.state().friends.size() == 6);
    CHECK(friends.state().friends.back().name == "Noah P.");
    CHECK(friends.state().friends.back().unread == 1);
    friends.accept("noah"); // clicked twice: nothing more
    CHECK(friends.state().friends.size() == 6);
    friends.decline("ines");
    CHECK(friends.state().requests.empty());
    CHECK(changes == 2);
}

TEST_CASE("Demo friends: many friends, each with an id of their own") {
    DemoFriends friends = make();
    friends.fillUpTo(100);
    REQUIRE(friends.state().friends.size() == 100);
    std::set<FriendId> ids;
    for (const auto& f : friends.state().friends) {
        ids.insert(f.id);
    }
    CHECK(ids.size() == 100);
    friends.fillUpTo(10); // never takes any away
    CHECK(friends.state().friends.size() == 100);
}

TEST_CASE("Demo friends: a request sent can be cancelled") {
    DemoFriends friends = make();
    friends.ask("Zoe");
    friends.ask("Zoe");
    REQUIRE(friends.state().sent.size() == 2);
    friends.cancel(friends.state().sent[0].id);
    CHECK(friends.state().sent.size() == 1);
}

TEST_CASE("Demo friends: messages, invitations and plans") {
    DemoFriends friends = make();
    const auto aya = [&friends]() -> const Friend& { return friends.state().friends[0]; };
    const auto invitation = aya().messages.back();
    REQUIRE_FALSE(invitation.inviteGame.empty());
    friends.answerInvite("aya", invitation.id, FriendMessage::Answer::Accepted);
    CHECK(aya().messages.back().answer == FriendMessage::Answer::Accepted);
    friends.send("aya", "hello");
    CHECK(aya().messages.back().mine);
    friends.invite("aya", "G6");
    // The player's own invitation is answered by the friend, not by the player.
    friends.answerInvite("aya", aya().messages.back().id, FriendMessage::Answer::Accepted);
    CHECK(aya().messages.back().answer == FriendMessage::Answer::Waiting);
    const auto count = aya().messages.size();
    friends.erase("aya", invitation.id); // not the player's own: it stays
    CHECK(aya().messages.size() == count);
    friends.erase("aya", aya().messages.back().id);
    CHECK(aya().messages.size() == count - 1);
    friends.markRead("moussa");
    CHECK(friends.state().friends[1].unread == 0);
    friends.plan("yann", "G3", kNow + 1h, {}); // replaces the one of Saturday
    REQUIRE(friends.state().plans.size() == 1);
    CHECK(friends.state().plans[0].at == kNow + 1h);
}

TEST_CASE("Demo friends: no invitation and no plan for a game played alone") {
    DemoFriends friends = make();
    const auto& moussa = friends.state().friends[1]; // G2 is a solo game, G4 is not
    const auto before = moussa.messages.size();
    friends.invite("moussa", "G2");
    friends.plan("moussa", "G2", kNow + 1h, {});
    CHECK(moussa.messages.size() == before);
    CHECK(friends.state().plans.size() == 1);
    friends.invite("moussa", "G4");
    CHECK(moussa.messages.size() == before + 1);
}

TEST_CASE("Demo groups: created with friends only, each of them once") {
    DemoFriends friends = make();
    const auto before = friends.state().groups.size();
    friends.createGroup("Squad", {"aya", "yann", "aya", "nobody"}, "G1", {});
    REQUIRE(friends.state().groups.size() == before + 1);
    const auto& g = friends.state().groups.back();
    CHECK(g.game == "G1");
    CHECK(g.members.size() == 2);

    friends.createGroup("Alone", {"aya", "nobody"}, "", {});  // one friend only
    friends.createGroup("Solo", {"aya", "yann"}, "G2", {});   // a solo game
    friends.createGroup("   ", {"aya", "yann"}, "", {});
    CHECK(friends.state().groups.size() == before + 1);
}

TEST_CASE("Demo groups: messages, members and leaving") {
    DemoFriends friends = make();
    const std::string id = friends.state().groups.front().id;
    CHECK(friends.state().groups.front().unread == 2);
    friends.markGroupRead(id);
    friends.sendToGroup(id, "Hello");
    CHECK(friends.state().groups.front().unread == 0);
    CHECK(friends.state().groups.front().messages.back().text == "Hello");
    CHECK(friends.state().groups.front().messages.back().from.empty());

    const auto members = friends.state().groups.front().members.size();
    friends.addToGroup(id, "sarah", {});
    friends.addToGroup(id, "sarah", {});
    friends.addToGroup(id, "nobody", {});
    CHECK(friends.state().groups.front().members.size() == members + 1);

    friends.planWithGroup(id, "G1", kNow + 1h, {});
    CHECK(friends.state().plans.size() == 2);
    friends.leaveGroup(id);
    CHECK(friends.state().plans.size() == 1); // the game planned with the group goes with it
    for (const auto& g : friends.state().groups) {
        CHECK(g.id != id);
    }
}

TEST_CASE("Demo groups: an invitation of the group, never for a solo game") {
    DemoFriends friends = make();
    const std::string id = friends.state().groups.back().id;
    const auto count = friends.state().groups.back().messages.size();
    friends.inviteGroup(id, "G2"); // solo
    friends.planWithGroup(id, "G2", kNow + 1h, {});
    CHECK(friends.state().groups.back().messages.size() == count);
    CHECK(friends.state().plans.size() == 1);
    friends.inviteGroup(id, "G1");
    REQUIRE(friends.state().groups.back().messages.size() == count + 1);

    const auto theirs = friends.state().groups.back().messages.front().id;
    friends.answerGroupInvite(id, theirs, FriendMessage::Answer::Accepted);
    CHECK(friends.state().groups.back().messages.front().answer == GroupMessage::Answer::Accepted);
    const auto mine = friends.state().groups.back().messages.back().id;
    friends.answerGroupInvite(id, mine, FriendMessage::Answer::Accepted); // nobody answers their own invitation
    CHECK(friends.state().groups.back().messages.back().answer == GroupMessage::Answer::Waiting);
}

TEST_CASE("Demo friends: one removed, one blocked: gone from the friends, the plans and the activity") {
    DemoFriends friends = make();
    std::vector<std::string> told;
    friends.onTold([&told](const std::string& key, const std::string& name) { told.push_back(key + ":" + name); });
    const Friend first = friends.state().friends[0], second = friends.state().friends[1];
    friends.remove(first.id);
    friends.block(second.id);
    const auto& s = friends.state();
    CHECK(s.friends.size() == 3);
    CHECK_FALSE(isBlocked(s, first.id));
    CHECK(isBlocked(s, second.id));
    for (const FriendId& gone : {first.id, second.id}) {
        for (const auto& p : s.plans) {
            CHECK(p.with != gone);
        }
        for (const auto& a : s.activity) {
            CHECK(a.who != gone);
        }
    }
    CHECK(told == std::vector<std::string>{"removed_toast:" + first.name, "blocked_toast:" + second.name});
}
