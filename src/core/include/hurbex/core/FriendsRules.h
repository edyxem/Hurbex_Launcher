#pragma once
// Rules about friends that every part of Hurbex applies the same way (the screen, the fake
// friends, the online service). Pure logic: tested in tests/test_friends_rules.cpp.

#include "hurbex/core/Friends.h"

#include <string>
#include <string_view>
#include <vector>

namespace hurbex {

// Same game? The stores do not all write a name alike: capitals, spaces and signs are ignored
// ("Tom Clancy's Ghost" = "TOM CLANCY’S GHOST™").
[[nodiscard]] bool sameGame(std::string_view a, std::string_view b);

// Can this game be played with this friend: not when it is known to be a solo game.
[[nodiscard]] bool canPlayTogether(const Friend& with, std::string_view game);

// Can this game be played with a group: not when a friend's list says that it is a solo game.
[[nodiscard]] bool canPlayInGroup(const FriendsState& state, std::string_view game);

inline constexpr std::size_t kGroupMin = 2;      // friends to choose: with one, the chat is enough
inline constexpr std::size_t kGroupMax = 19;     // 20 people with the player
inline constexpr std::size_t kGroupNameMax = 30; // letters
inline constexpr std::size_t kMessageMax = 2000;  // letters (supabase: messages.body)

// What prevents this group from being created ("group_name_missing", "group_name_too_long",
// "group_too_small", "group_too_big", "group_solo_game": keys of the translations, friends.*).
// Empty: nothing. The same friend twice counts once; someone who is not a friend does not count.
[[nodiscard]] std::string groupProblem(const FriendsState& state, std::string_view name,
                                       const std::vector<FriendId>& members, std::string_view game);

// How many letters a text has ("é" is one letter, but two bytes).
[[nodiscard]] std::size_t letterCount(std::string_view utf8);

// The friend now hides this game: it leaves every place where it was shown (playing now, last
// game, games in common, planned games, activity). What was written in the chat stays: the
// player has already read it.
void hideGame(FriendsState& state, const FriendId& who, std::string_view game);

} // namespace hurbex
