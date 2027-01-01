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

    // What the player's own library knows comes first.
    CHECK_FALSE(canPlayTogether(f, "Not in the list", PlayMode::Solo));
    CHECK_FALSE(canPlayTogether(f, "Mystery", PlayMode::Solo));
    CHECK(canPlayTogether(f, "Alone", PlayMode::Multiplayer));
    FriendsState s;
    s.friends = {f, Friend{}};
    CHECK_FALSE(canPlayInGroup(s, "Alone"));
    CHECK_FALSE(canPlayInGroup(s, "Not in the list", PlayMode::Solo));
    CHECK(canPlayInGroup(s, "Not in the list"));
    CHECK(canPlayInGroup(FriendsState{}, "Mystery", PlayMode::Multiplayer));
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

TEST_CASE("Friends rules: what prevents a group") {
    FriendsState s;
    for (int i = 0; i < 25; ++i) {
        s.friends.push_back({.id = "f" + std::to_string(i)});
    }
    s.friends[0].games = {{"Alone", {}, PlayMode::Solo}};
    const std::vector<FriendId> two = {"f1", "f2"};
    CHECK(groupProblem(s, "Squad", two, "").empty());
    CHECK(groupProblem(s, "Squad", two, "Unknown game").empty());
    CHECK(groupProblem(s, "Squad", two, "alone") == "group_solo_game");
    CHECK(groupProblem(s, " ", two, "") == "group_name_missing");
    CHECK(groupProblem(s, "Squad", {"f1", "f1"}, "") == "group_too_small");
    CHECK(groupProblem(s, "Squad", {"f1", "stranger"}, "") == "group_too_small");
    std::vector<FriendId> many;
    for (const auto& f : s.friends) {
        many.push_back(f.id);
    }
    CHECK(groupProblem(s, "Squad", many, "") == "group_too_big");
    // 30 letters, not 30 bytes.
    std::string accents;
    for (int i = 0; i < 30; ++i) {
        accents += "é";
    }
    CHECK(letterCount(accents) == 30);
    CHECK(groupProblem(s, accents, two, "").empty());
    CHECK(groupProblem(s, accents + "e", two, "") == "group_name_too_long");
}

TEST_CASE("Invitation link: its code is found in what is pasted, and nothing else gets through") {
    const std::string code = "0a1b2c3d4e5f6789";
    CHECK(inviteLink(code) == "https://hurbex.games/invitation#" + code);
    CHECK(pageLink(code) == "https://hurbex.games/profil#" + code);
    CHECK(inviteCodeIn(inviteLink(code)) == code);
    CHECK(inviteCodeIn("Viens ! https://hurbex.games/invitation#" + code + " :)") == code);
    CHECK(inviteCodeIn("\"hurbex://invite/" + code + "/\"") == code); // as Windows hands it over
    CHECK(inviteCodeIn(code).empty()); // alone, it may be the name of a player
    CHECK(inviteCodeIn("https://hurbex.games/invitation#" + code + "0").empty());
    CHECK(inviteCodeIn("https://hurbex.games/invitation#" + code + "z").empty());
    CHECK(inviteCodeIn("hurbex://invite/0a1b\" --demo").empty());
    CHECK(inviteCodeIn("hurbex://invite/").empty());
    CHECK(inviteCodeIn("").empty());
}

TEST_CASE("Hurbex name: cleaned as typed, suggested from any name") {
    CHECK(cleanPlayerName("  Aya_K \n") == "aya_k");
    CHECK(cleanPlayerName("   ").empty());
    CHECK(suggestedPlayerName("\xC3\x89lidj\xC3\xA9 K.", "joueur", 0) == "elidje_k."); // "Élidjé K."
    CHECK(suggestedPlayerName("\xF0\x9F\x98\x80 !", "joueur", 1234) == "joueur1234");   // an emoji: nothing is left
    CHECK(suggestedPlayerName("AB", "player", 0) == "player");
    CHECK(suggestedPlayerName("a very very long name indeed", "joueur", 9999) == "a_very_very_long9999");
    for (const char* any : {"", "\xC3", "Jo\xC3\x97", "__", "  x  ", "x y z", "0"}) {
        INFO(any);
        CHECK(validPlayerName(suggestedPlayerName(any, "joueur", 4321)));
    }
}

TEST_CASE("Friends: a library travels as one name per line") {
    CHECK(gameKey("Tom Clancy's Ghost") == gameKey("TOM CLANCY\u2019S GHOST\u2122"));
    CHECK(gameKey("!!!") == "!!!"); // nothing but signs: still a game
    CHECK_FALSE(sameGame("!!!", "???"));

    const std::string text = libraryText({"Iron Vale", "Ember Rift", "", "  ", "EMBER RIFT\u2122", "Two\nLines"});
    CHECK(text == "Ember Rift\nIron Vale\nTwo Lines"); // each game once, sorted, a name never makes two
    CHECK(libraryNames(text) == std::vector<std::string>{"Ember Rift", "Iron Vale", "Two Lines"});
    CHECK(libraryText({"b", "a"}) == libraryText({"a", "b"})); // the order of the PC does not matter
    CHECK(libraryNames("").empty());
    CHECK(libraryNames("\n\nA\n").size() == 1);
}

TEST_CASE("Friends: a library that is too big is cut, never in the middle of a letter") {
    const std::string longName = libraryText({std::string(199, 'a') + "\u00E9"}); // the 200th byte is half of an "e" with its accent
    CHECK(longName == std::string(199, 'a'));

    std::vector<std::string> many;
    for (int i = 0; i < 3000; ++i) {
        many.push_back(std::to_string(i) + std::string(100, 'x'));
    }
    const std::string text = libraryText(many);
    CHECK(text.size() <= 131072);
    CHECK(text.size() > 130000);
    CHECK(text.back() == 'x'); // whole names only
    CHECK(libraryNames(std::string(20000, '\n') + "A").size() == 1);
}

TEST_CASE("Friends: an invitation can be accepted for four hours, also after \"later\"") {
    using Answer = FriendMessage::Answer;
    const Clock::time_point now{std::chrono::hours(1000)};
    FriendMessage m{.id = 1, .inviteGame = "G", .at = now - std::chrono::minutes(239)};
    CHECK(waitsForAnswer(m, now));
    m.answer = Answer::Later;
    CHECK(canAccept(m, now));
    CHECK_FALSE(waitsForAnswer(m, now)); // not asked a second time
    m.at = now - std::chrono::hours(4);
    CHECK_FALSE(canAccept(m, now));
    m.at = now;
    for (const Answer given : {Answer::Accepted, Answer::Declined}) {
        m.answer = given;
        CHECK_FALSE(canAccept(m, now));
    }
    CHECK_FALSE(canAccept(FriendMessage{.id = 1, .mine = true, .inviteGame = "G", .at = now}, now));
    CHECK_FALSE(canAccept(FriendMessage{.id = 1, .text = "hello", .at = now}, now));
    CHECK(canAccept(GroupMessage{.id = 1, .from = "a", .inviteGame = "G", .at = now}, now));
    CHECK_FALSE(canAccept(GroupMessage{.id = 1, .inviteGame = "G", .at = now}, now)); // the player's own
    CHECK_FALSE(inviteOver(now + std::chrono::minutes(5), now)); // the clock of the PC is a little late
}
