// Tests of the small texts and rules of the Friends screen (src/ui/logic/FriendsFormat.cpp).
#include "hurbex/ui/Format.h"
#include "hurbex/ui/FriendsFormat.h"

#include <catch2/catch_test_macros.hpp>

#include <ctime>

using namespace hurbex;
using namespace std::chrono_literals;

namespace {

TimePoint local(int year, int month, int day, int hour, int minute = 0) {
    std::tm t{};
    t.tm_year = year - 1900;
    t.tm_mon = month - 1;
    t.tm_mday = day;
    t.tm_hour = hour;
    t.tm_min = minute;
    t.tm_isdst = -1;
    return std::chrono::system_clock::from_time_t(std::mktime(&t));
}

FriendWords words() {
    FriendWords w;
    w.weekdays = {"lundi", "mardi", "mercredi", "jeudi", "vendredi", "samedi", "dimanche"};
    w.months = {"janv.", "févr.", "mars", "avr.", "mai", "juin", "juil.", "août", "sept.", "oct.", "nov.", "déc."};
    return w;
}

// Tuesday 29 December 2026, 20:48.
const TimePoint kNow = local(2026, 12, 29, 20, 48);

} // namespace

TEST_CASE("Friends: initials keep accents and start with a capital") {
    CHECK(friendInitials("Aya K.") == "Ay");
    CHECK(friendInitials("mira.gg") == "Mi");
    CHECK(friendInitials("Léa N.") == "Lé");
    CHECK(friendInitials("élodie") == "Él");
    CHECK(friendInitials("x") == "X");
    CHECK(friendInitials("").empty());
    CHECK(firstName("Aya K.") == "Aya");
    CHECK(firstName("mira.gg") == "mira.gg");
}

TEST_CASE("Friends: first letter big") {
    CHECK(capital("à l'instant") == "À l'instant");
    CHECK(capital("hier") == "Hier");
    CHECK(capital("12 oct.") == "12 oct.");
}

TEST_CASE("Friends: a friend keeps the same grey, darker offline") {
    CHECK(friendTone("Aya K.", true) == friendTone("Aya K.", true));
    CHECK(luminance(friendTone("Aya K.", false)) < luminance(friendTone("Aya K.", true)));
}

TEST_CASE("Friends: values put in a sentence") {
    CHECK(fillIn("Prévu {day} sur {game}.", {{"day", "samedi"}, {"game", "Iron Vale"}}) == "Prévu samedi sur Iron Vale.");
    // A game called "{game}" does not loop for ever.
    CHECK(fillIn("{game}", {{"game", "{game}"}}) == "{game}");
}

TEST_CASE("Friends: how long a friend has been playing") {
    CHECK(elapsedText(42min, words()) == "42 min");
    CHECK(elapsedText(70min, words()) == "1 h 10");
    CHECK(elapsedText(65min, words()) == "1 h 05");
    CHECK(elapsedText(120min, words()) == "2 h");
    CHECK(elapsedText(-5min, words()) == "0 min"); // the two clocks do not agree
}

TEST_CASE("Friends: how long ago") {
    CHECK(agoText(kNow - 20s, kNow, words()) == "à l'instant");
    CHECK(agoText(kNow - 20min, kNow, words()) == "il y a 20 min");
    CHECK(agoText(kNow - 3h, kNow, words()) == "il y a 3 h");
    CHECK(agoText(local(2026, 12, 28, 23), kNow, words()) == "hier");
    CHECK(agoText(local(2026, 12, 25, 12), kNow, words()) == "il y a 4 j");
    CHECK(agoText(local(2026, 10, 12, 12), kNow, words()) == "12 oct.");
}

TEST_CASE("Friends: times above the messages") {
    CHECK(chatTimeText(kNow - 10s, kNow, words()) == "À l'instant");
    CHECK(chatTimeText(local(2026, 12, 29, 20, 14), kNow, words()) == "20:14");
    CHECK(chatTimeText(local(2026, 12, 28, 9), kNow, words()) == "Hier");
    CHECK(chatTimeText(local(2026, 12, 26, 9), kNow, words()) == "Samedi");
    CHECK(chatTimeText(local(2026, 10, 12, 9), kNow, words()) == "12 oct.");
    CHECK_FALSE(chatTimeShown(kNow, kNow + 1min));
    CHECK(chatTimeShown(kNow, kNow + 2min));
    CHECK(chatTimeShown(local(2026, 12, 28, 23, 59), local(2026, 12, 29, 0, 0))); // another day
}

TEST_CASE("Friends: day and hour of a planned game") {
    using Text = std::pair<std::string, std::string>;
    CHECK(planText(local(2026, 12, 29, 21), kNow, words()) == Text{"ce soir", "21 h"});
    CHECK(planText(local(2026, 12, 30, 20), kNow, words()) == Text{"demain", "20 h"});
    CHECK(planText(local(2027, 1, 2, 15), kNow, words()) == Text{"samedi", "15 h"});
    CHECK(planText(local(2027, 1, 20, 18, 30), kNow, words()) == Text{"20 janv.", "18 h 30"});
    FriendWords english = words();
    english.french = false;
    CHECK(planText(local(2027, 1, 2, 15), kNow, english).second == "15:00");
}

TEST_CASE("Friends: slots offered to plan a game are always in the future") {
    // The month and the year change between now and Saturday.
    CHECK(planSlots(kNow) == std::vector{local(2026, 12, 29, 21), local(2026, 12, 30, 20), local(2027, 1, 2, 15)});
    // After 21:00, tonight is no longer offered.
    CHECK(planSlots(local(2026, 12, 29, 21, 5)) == std::vector{local(2026, 12, 30, 20), local(2027, 1, 2, 15)});
    // Saturday morning: today at 15:00; Saturday evening: the next one.
    CHECK(planSlots(local(2027, 1, 2, 10)).back() == local(2027, 1, 2, 15));
    CHECK(planSlots(local(2027, 1, 2, 16)).back() == local(2027, 1, 9, 15));
}

TEST_CASE("Friends: the player's order of the cards") {
    using Ids = std::vector<std::string>;
    CHECK(orderedIds({"a", "b", "c"}, {"c", "gone", "a"}) == Ids{"c", "a", "b"});
    CHECK(movedTo({"a", "b", "c", "d"}, "a", "c") == Ids{"b", "c", "a", "d"});
    CHECK(movedTo({"a", "b", "c", "d"}, "d", "b") == Ids{"a", "d", "b", "c"});
    CHECK(movedTo({"a", "b"}, "a", "unknown") == Ids{"a", "b"});
}

TEST_CASE("Friends: cards share the width of the grid") {
    CHECK(gridCardWidth(852, 200, 10) == 205); // 4 columns
    CHECK(gridCardWidth(300, 260, 12) == 300); // 1 column
    CHECK(gridCardWidth(100, 260, 12) == 100); // never none
    CHECK(gridCardWidth(0, 260, 12) == 0);
}

TEST_CASE("Friends: the column of Home") {
    CHECK(friendRank(true, true) < friendRank(true, false));
    CHECK(friendRank(true, false) < friendRank(false, false));
    CHECK(friendRank(false, true) == friendRank(false, false)); // offline: its last game does not count
    CHECK(friendSpots(5, 9) == FriendSpots{5, 0});
    CHECK(friendSpots(9, 9) == FriendSpots{9, 0});
    CHECK(friendSpots(10, 9) == FriendSpots{8, 2}); // the last place says "+2"
    CHECK(friendSpots(0, 9) == FriendSpots{0, 0});
    CHECK(friendSpots(4, 0) == FriendSpots{0, 4}); // a very small window
}

TEST_CASE("Friends: found by a part of their name, without capitals nor accents") {
    const std::vector<std::string> names = {"Élodie V.", "Karim L.", "Melody", "Jo"};
    using Places = std::vector<std::size_t>;
    CHECK(findFriends(names, "elo", 10).shown == Places{0, 2}); // Élodie, Melody
    CHECK(findFriends(names, " LOD ", 10).shown == Places{0, 2});
    CHECK(findFriends(names, "zz", 10).shown.empty());
    CHECK(findFriends(names, "", 10).shown == Places{0, 1, 2, 3});
    const auto first = findFriends(names, "", 3);
    CHECK(first.shown == Places{0, 1, 2});
    CHECK(first.more == 1);
}

TEST_CASE("Friends: the games to invite somebody to") {
    const std::vector<std::string> names = {"Ember Rift", "Lone Harbor", "EMBER RIFT\u2122", "Pok\u00E9 Race", "Iron Vale"};
    using Places = std::vector<std::size_t>;
    std::vector<std::size_t> asked;
    const auto notSolo = [&](std::size_t i) {
        asked.push_back(i);
        return i != 1;
    };
    const auto all = findGames(names, "", 10, notSolo);
    CHECK(all.shown == Places{0, 3, 4}); // no solo game, no game twice
    CHECK_FALSE(all.more);
    CHECK(findGames(names, "poke", 10, notSolo).shown == Places{3});
    CHECK(findGames(names, "lone", 10, notSolo).shown.empty()); // even when it is searched
    asked.clear();
    const auto first = findGames(names, "", 1, notSolo);
    CHECK(first.shown == Places{0});
    CHECK(first.more);
    CHECK(asked == Places{0, 1, 3}); // stops as soon as it knows
}

TEST_CASE("Format: big numbers are easy to read, in French and in English") {
    CHECK(grouped(0, true) == "0");
    CHECK(grouped(999, true) == "999");
    CHECK(grouped(1240, true) == "1 240");
    CHECK(grouped(1240, false) == "1,240");
    CHECK(grouped(1234567, false) == "1,234,567");
}

TEST_CASE("Row of a friend: the softened cover of the game, else its colours") {
    const GameColors colours{};
    CHECK(softCoverDecorator(colours, "C:\\covers\\soft-a.tga") ==
          "linear-gradient(180deg, #0000008c 0%, #0000008c 100%), rounded-picture(\"C:/covers/soft-a.tga\")");
    CHECK(softCoverDecorator(colours, "").find("picture") == std::string::npos);
}

TEST_CASE("Friends: the chat follows the conversation only when its end is in sight") {
    CHECK(chatAtEnd(0, 500, 300));    // everything fits
    CHECK(chatAtEnd(700, 500, 1200)); // at the bottom
    CHECK(chatAtEnd(690, 500, 1200)); // or nearly
    CHECK_FALSE(chatAtEnd(600, 500, 1200));
}

TEST_CASE("Friends: what is written under an invitation") {
    using Answer = FriendMessage::Answer;
    const auto key = [](bool mine, Answer answer, bool over) { return std::string(inviteResultKey(mine, answer, over)); };
    CHECK(key(false, Answer::Waiting, false).empty()); // its buttons say enough
    CHECK(key(false, Answer::Waiting, true) == "invite_over");
    CHECK(key(false, Answer::Later, false) == "you_later");
    CHECK(key(false, Answer::Later, true) == "invite_over");
    CHECK(key(false, Answer::Accepted, true) == "you_joined");
    CHECK(key(true, Answer::Waiting, false) == "invite_waiting");
    CHECK(key(true, Answer::Waiting, true) == "invite_over");
    CHECK(key(true, Answer::Later, true) == "invite_later");
    CHECK(key(true, Answer::Accepted, true) == "invite_accepted");
}
