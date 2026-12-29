#pragma once
// Rules about friends that every part of Hurbex applies the same way (the screen, the fake
// friends, the online service). Pure logic: tested in tests/test_friends_rules.cpp.

#include "hurbex/core/Friends.h"

#include <string_view>

namespace hurbex {

// Same game? The stores do not all write a name alike: capitals, spaces and signs are ignored
// ("Tom Clancy's Ghost" = "TOM CLANCY’S GHOST™").
[[nodiscard]] bool sameGame(std::string_view a, std::string_view b);

// Can this game be played with this friend: not when it is known to be a solo game.
[[nodiscard]] bool canPlayTogether(const Friend& with, std::string_view game);

// The friend now hides this game: it leaves every place where it was shown (playing now, last
// game, games in common, planned games, activity). What was written in the chat stays: the
// player has already read it.
void hideGame(FriendsState& state, const FriendId& who, std::string_view game);

} // namespace hurbex
