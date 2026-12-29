// Tests of the fake friends of --demo (src/services/social/DemoFriends.cpp).
#include "hurbex/core/FriendsRules.h"
#include "hurbex/social/DemoFriends.h"

#include <catch2/catch_test_macros.hpp>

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
    friends.setOnChanged([&changes] { ++changes; });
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
    friends.answerInvite("aya", invitation.id, true);
    CHECK(aya().messages.back().answer == FriendMessage::Answer::Accepted);
    friends.send("aya", "hello");
    CHECK(aya().messages.back().mine);
    friends.invite("aya", "G6");
    // The player's own invitation is answered by the friend, not by the player.
    friends.answerInvite("aya", aya().messages.back().id, true);
    CHECK(aya().messages.back().answer == FriendMessage::Answer::Waiting);
    friends.markRead("moussa");
    CHECK(friends.state().friends[1].unread == 0);
    friends.plan("yann", "G3", kNow + 1h); // replaces the one of Saturday
    REQUIRE(friends.state().plans.size() == 1);
    CHECK(friends.state().plans[0].at == kNow + 1h);
}

TEST_CASE("Demo friends: no invitation and no plan for a game played alone") {
    DemoFriends friends = make();
    const auto& moussa = friends.state().friends[1]; // G2 is a solo game, G4 is not
    const auto before = moussa.messages.size();
    friends.invite("moussa", "G2");
    friends.plan("moussa", "G2", kNow + 1h);
    CHECK(moussa.messages.size() == before);
    CHECK(friends.state().plans.size() == 1);
    friends.invite("moussa", "G4");
    CHECK(moussa.messages.size() == before + 1);
}
