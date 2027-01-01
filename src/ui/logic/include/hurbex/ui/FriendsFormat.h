#pragma once
// The small texts and rules of the Friends screen (mockup screen Amis): initials, "depuis 1 h 10",
// "il y a 4 j", the time slots offered to plan a game, the order of the cards the player moved.
// Pure logic, no RmlUi: tested in tests/test_friends_format.cpp. Times are shown in local time.

#include "hurbex/core/Friends.h"
#include "hurbex/ui/GameColor.h"

#include <array>
#include <chrono>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace hurbex {

// Words read from ui/i18n; "{n}" stands for the number.
struct FriendWords {
    bool french = true;
    std::string hour = "h", minute = "min";
    std::string now = "à l'instant", today = "aujourd'hui", tonight = "ce soir", tomorrow = "demain",
                yesterday = "hier";
    std::string minutesAgo = "il y a {n} min", hoursAgo = "il y a {n} h", daysAgo = "il y a {n} j";
    std::array<std::string, 7> weekdays;  // Monday first
    std::array<std::string, 12> months;   // short: "oct."
};

using TimePoint = std::chrono::system_clock::time_point;

// Replaces each "{key}" of the text: fillIn("Prévu {day}", {{"day", "samedi"}}).
[[nodiscard]] std::string fillIn(std::string text, const std::vector<std::pair<std::string, std::string>>& values);
// First letter big (ASCII and the accented letters of French).
[[nodiscard]] std::string capital(std::string text);

// The two letters drawn in the round picture: "Léa N." -> "Lé", "mira.gg" -> "Mi".
[[nodiscard]] std::string friendInitials(std::string_view name);
// "Aya K." -> "Aya".
[[nodiscard]] std::string firstName(std::string_view name);
// The grey of that picture, always the same for the same name; darker for someone offline.
[[nodiscard]] Rgb friendTone(std::string_view name, bool online);
// Background of the row of a friend who plays, or of a game of the statistics: the game, darkened.
// `soft`: the softened cover of the game (CoverService::soft); empty = the colours alone.
[[nodiscard]] std::string softCoverDecorator(const GameColors& colours, const std::string& soft);

// "42 min", "1 h 10", "2 h".
[[nodiscard]] std::string elapsedText(std::chrono::seconds elapsed, const FriendWords& words);
// "à l'instant", "il y a 20 min", "il y a 3 h", "hier", "il y a 4 j", "12 oct.".
[[nodiscard]] std::string agoText(TimePoint at, TimePoint now, const FriendWords& words);
// Above the messages: "20:14" today, "Hier", "Lundi", "12 oct.".
[[nodiscard]] std::string chatTimeText(TimePoint at, TimePoint now, const FriendWords& words);
// Is a time written between two messages? Another day, or 2 minutes later.
[[nodiscard]] bool chatTimeShown(TimePoint before, TimePoint at);

// Is the last message in sight? All sizes in pixels: how far the chat is scrolled, its visible
// height, the height of everything in it. A few pixels above the bottom still count.
[[nodiscard]] bool chatAtEnd(float top, float visible, float whole);
// What became of an invitation to play: a text ("friends.<key>"), or "" when the buttons say enough.
// `mine`: sent by the player; `over`: too old to be accepted (FriendsRules.h).
[[nodiscard]] const char* inviteResultKey(bool mine, FriendMessage::Answer answer, bool over);

// The day and the hour of a planned game: {"samedi", "15 h"}, {"ce soir", "21 h"}.
[[nodiscard]] std::pair<std::string, std::string> planText(TimePoint at, TimePoint now, const FriendWords& words);
// The slots offered: tonight 21:00 (unless it is past), tomorrow 20:00, next Saturday 15:00.
[[nodiscard]] std::vector<TimePoint> planSlots(TimePoint now);

// The cards in the player's order: the known ones as in `order`, the new ones after.
[[nodiscard]] std::vector<std::string> orderedIds(const std::vector<std::string>& ids, const std::vector<std::string>& order);
// `id` takes the place of `over`; the cards in between move by one.
[[nodiscard]] std::vector<std::string> movedTo(std::vector<std::string> ids, const std::string& id, const std::string& over);

// The friends' column of Home (mockup screen Main): the ones playing first, then the ones online,
// then the others; the player's own order is kept inside each part.
[[nodiscard]] int friendRank(bool online, bool playing);
// How many round pictures the column shows when `room` of them fit: all, or one less than the
// room and "+3" in the last place.
struct FriendSpots {
    int shown = 0, more = 0;
    bool operator==(const FriendSpots&) const = default;
};
[[nodiscard]] FriendSpots friendSpots(int friends, int room);

// The friends whose name contains what was typed (capitals and accents ignored; nothing typed =
// everybody), as places in `names`: the first `max` ones, and how many more there are.
struct FoundFriends {
    std::vector<std::size_t> shown;
    std::size_t more = 0;
};
[[nodiscard]] FoundFriends findFriends(const std::vector<std::string>& names, std::string_view typed, std::size_t max);

// The same for the games to invite somebody to. A name already shown is not shown twice (a game
// owned on two stores), and `allowed` (its place in `names`) is asked only until the list is
// full: it may read the database.
struct FoundGames {
    std::vector<std::size_t> shown;
    bool more = false; // at least one other game
};
[[nodiscard]] FoundGames findGames(const std::vector<std::string>& names, std::string_view typed, std::size_t max,
                                   const std::function<bool(std::size_t)>& allowed);

// A grid whose columns share the width: as many as fit with at least `minWidth` each.
// Returns the width of one card (0 when the space is not known yet).
[[nodiscard]] float gridCardWidth(float space, float minWidth, float gap);

// Without the spaces and line ends around it.
[[nodiscard]] std::string trimmed(const std::string& text);

} // namespace hurbex
