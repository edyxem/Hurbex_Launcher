#pragma once
// Rules about friends that every part of Hurbex applies the same way (the screen, the fake
// friends, the online service). Pure logic: tested in tests/test_friends_rules.cpp.

#include "hurbex/core/Friends.h"

#include <chrono>
#include <string>
#include <string_view>
#include <vector>

namespace hurbex {

// The name of somebody the player knows: a friend, a request, a member of a group. "" = nobody.
[[nodiscard]] std::string nameOf(const FriendsState& state, const FriendId& who);
[[nodiscard]] bool isBlocked(const FriendsState& state, const FriendId& who);

// Do we know the player's friends (even from before the network went down)? Otherwise an empty
// list says nothing: not that everybody left.
[[nodiscard]] inline bool friendsKnown(const FriendsState& state) {
    return state.link == FriendsLink::Ready || (state.link == FriendsLink::Offline && !state.me.empty());
}

// Same game? The stores do not all write a name alike: capitals, spaces and signs are ignored
// ("Tom Clancy's Ghost" = "TOM CLANCY’S GHOST™").
[[nodiscard]] bool sameGame(std::string_view a, std::string_view b);
// What the names of one game have in common ("tomclancysghost"): to look for a game among many.
[[nodiscard]] std::string gameKey(std::string_view name);

// The library a player shows to their friends (F-AM-18), as it travels: one name per line, each
// game once, in alphabetical order. The caller leaves the hidden games out.
[[nodiscard]] std::string libraryText(const std::vector<std::string>& names);
[[nodiscard]] std::vector<std::string> libraryNames(std::string_view text);

// Can this game be played with this friend: not when it is known to be a solo game. `known`: what
// the player's own library says of it (the store, IGDB); when it says nothing, the friend's list.
[[nodiscard]] bool canPlayTogether(const Friend& with, std::string_view game, PlayMode known = PlayMode::Unknown);

// Can this game be played with a group: the same, with the lists of all the friends.
[[nodiscard]] bool canPlayInGroup(const FriendsState& state, std::string_view game, PlayMode known = PlayMode::Unknown);

inline constexpr std::size_t kGroupMin = 2;      // friends to choose: with one, the chat is enough
inline constexpr std::size_t kGroupMax = 19;     // 20 people with the player
inline constexpr std::size_t kGroupNameMax = 30; // letters
inline constexpr std::size_t kMessageMax = 2000;  // letters (supabase: messages.body)

// What prevents this group from being created ("group_name_missing", "group_name_too_long",
// "group_too_small", "group_too_big", "group_solo_game": keys of the translations, friends.*).
// Empty: nothing. The same friend twice counts once; someone who is not a friend does not count.
[[nodiscard]] std::string groupProblem(const FriendsState& state, std::string_view name,
                                       const std::vector<FriendId>& members, std::string_view game);

// "Come and play now": nobody answers that the next day. After this time an invitation is over.
inline constexpr std::chrono::hours kInviteLasts{4};
[[nodiscard]] bool inviteOver(Clock::time_point sent, Clock::time_point now);
// An invitation somebody sent to the player, that they can still accept ("Later" leaves it open)…
[[nodiscard]] bool canAccept(const FriendMessage& message, Clock::time_point now);
[[nodiscard]] bool canAccept(const GroupMessage& message, Clock::time_point now);
// …and that they have not answered at all yet.
[[nodiscard]] bool waitsForAnswer(const FriendMessage& message, Clock::time_point now);
[[nodiscard]] bool waitsForAnswer(const GroupMessage& message, Clock::time_point now);

// A Hurbex name (supabase: profiles.username): 3 to 20 small letters, digits, "." and "_".
[[nodiscard]] bool validPlayerName(std::string_view name);
// What the player typed, without the spaces around it and in small letters.
[[nodiscard]] std::string cleanPlayerName(std::string_view typed);
// A valid Hurbex name made from any name ("Élidjé K." -> "elidje_k."), or from `fallback` when
// too little is left of it. `digits` (1 to 9999) go at the end; 0: none.
[[nodiscard]] std::string suggestedPlayerName(std::string_view name, std::string_view fallback, unsigned digits);

// The invitation link (F-AM-17): the address of a page of the website, with the player's code
// after "#" (what follows it stays in the browser: the website never receives it).
[[nodiscard]] std::string inviteLink(std::string_view code);
// The public page of the player with this code (F-ST-08), on the website too.
[[nodiscard]] std::string pageLink(std::string_view code);
// The code of the first invitation link found in a text: pasted by the player, or given by the
// website (hurbex://invite/<code>). Empty: none. The text can come from anywhere: a code is
// 16 characters 0-9 a-f, nothing else gets through.
[[nodiscard]] std::string inviteCodeIn(std::string_view text);

// How many letters a text has ("é" is one letter, but two bytes).
[[nodiscard]] std::size_t letterCount(std::string_view utf8);

// The friend now hides this game: it leaves every place where it was shown (playing now, last
// game, games in common, planned games, activity). What was written in the chat stays: the
// player has already read it.
void hideGame(FriendsState& state, const FriendId& who, std::string_view game);

} // namespace hurbex
