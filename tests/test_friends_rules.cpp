// Tests of the rules about friends (src/core/FriendsRules.cpp).
#include "hurbex/core/FriendsRules.h"

#include <catch2/catch_test_macros.hpp>

using namespace hurbex;

TEST_CASE("Friends rules: the same game on two stores") {
    CHECK(sameGame("Ember Rift", "EMBER RIFT"));
    CHECK(sameGame("Tom's Ghost: Wild", "TOM’S GHOST® Wild™"));
    CHECK_FALSE(sameGame("Ember Rift", "Ember Rift 2"));
    CHECK_FALSE(sameGame("Pokémon", "Pokmon"));
    CHECK_FALSE(sameGame("", ""));
    CHECK_FALSE(sameGame("™", "®")); // nothing left to compare
}

TEST_CASE("Friends rules: a solo game is never played together") {
    Friend f;
    f.games = {{"Alone", {}, PlayMode::Solo}, {"Together", {}, PlayMode::Multiplayer}, {"Mystery", {}, PlayMode::Unknown}};
    CHECK_FALSE(canPlayTogether(f, "ALONE"));
    CHECK(canPlayTogether(f, "Together"));
    CHECK(canPlayTogether(f, "Mystery"));
    CHECK(canPlayTogether(f, "Not in the list"));
}

TEST_CASE("Friends rules: a hidden game is shown nowhere any more") {
    FriendsState s;
    Friend aya{.id = "aya", .online = true, .playing = "Secret", .lastGame = "Secret"};
    aya.games = {{"Secret"}, {"Other"}};
    aya.messages = {{.id = 1, .text = "Secret is great"}};
    Friend yann{.id = "yann", .online = true, .playing = "Secret"};
    s.friends = {aya, yann};
    s.plans = {{.with = "aya", .game = "Secret"}, {.with = "yann", .game = "Secret"}};
    s.activity = {{.who = "aya", .game = "Secret"}, {.who = "aya", .game = "Other"}, {.who = "yann", .game = "Secret"}};
    hideGame(s, "aya", "SECRET");
    CHECK(s.friends[0].playing.empty());
    CHECK(s.friends[0].online);
    CHECK(s.friends[0].lastGame.empty());
    CHECK(s.friends[0].games.size() == 1);
    CHECK(s.friends[0].messages.size() == 1); // already read
    CHECK(s.friends[1].playing == "Secret");  // another friend does not hide it
    CHECK(s.plans.size() == 1);
    CHECK(s.activity.size() == 2);
}
