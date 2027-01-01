#pragma once
// The friends of the player, as the Friends screen shows them (v1.1). Only plain data here: where
// it comes from (the online service, or fake friends with --demo) is behind the IFriends port.
//
// A game is known by its NAME: two friends may own the same game on two different stores, with
// two different ids.

#include "hurbex/core/PlayNews.h"
#include "hurbex/core/Session.h" // Clock
#include "hurbex/core/Types.h"   // PlayMode

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace hurbex {

using FriendId = std::string;

// A line of a conversation: a text, or an invitation to play (then `inviteGame` is not empty).
struct FriendMessage {
    enum class Answer { Waiting, Accepted, Declined, Later }; // Later: they may still accept

    std::int64_t id = 0;
    bool mine = false; // written by the player, not by the friend
    std::string text;
    std::string inviteGame;
    Answer answer = Answer::Waiting; // invitations only
    Clock::time_point at{};
    bool late = false; // the player's own, kept on this PC: it leaves when the connection is back
};

// The name of a friend on a store ("STEAM", "aya_k"): shown, never used to sign in.
struct StoreName {
    std::string store;
    std::string name;
};

// A game the friend has installed, and how long they played it.
struct FriendGame {
    std::string name;
    std::chrono::seconds playtime{0};
    PlayMode mode = PlayMode::Unknown;
};

// Level, hours played and badges, as whole numbers: no game is named.
struct FriendFigures {
    int level = 1;
    int hours = 0;
    int badges = 0;
    bool operator==(const FriendFigures&) const = default;
};

// What the player lets their friends see besides their name (F-AM-18): private at the start.
struct ShownToFriends {
    bool library = false; // the names of the installed games, never the hidden ones
    bool figures = false; // FriendFigures
    bool operator==(const ShownToFriends&) const = default;
};

struct Friend {
    FriendId id;
    std::string name;
    bool online = false;
    std::string playing;          // the game being played now; empty = none, or a hidden one
    Clock::time_point since{};    // when that game started
    Clock::time_point lastSeen{}; // offline: when they were last here…
    std::string lastGame;         // …and what they played
    std::vector<StoreName> stores;
    std::vector<FriendGame> games;
    std::vector<FriendMessage> messages; // oldest first
    int unread = 0;
    bool byLink = false; // came through the player's own invitation link, not long ago
    std::string photo;   // the fingerprint of their photo (photos/ProfilePhotos.h); empty = none
    std::string library; // the fingerprint of the games they show; empty = private
    bool gamesKnown = false; // `games` is their library (IFriends::askLibrary), not only the game being played
    std::optional<FriendFigures> figures; // nothing: private
};

// A photo as the server gives it: a small JPEG.
struct OnlinePhoto {
    FriendId id;
    std::string hash;
    std::string jpeg;
};

// Someone who asks to be the player's friend.
struct FriendRequest {
    FriendId id;
    std::string name;
    int mutualFriends = 0;
    std::string playing;
    bool byLink = false; // the player opened this person's invitation link; they are told only if it is accepted
};

// A request the player sent, not answered yet.
struct SentRequest {
    FriendId id;
    std::string name;
};

// Somebody the player blocked (F-AM-10): kept to be able to change their mind.
struct BlockedPlayer {
    FriendId id;
    std::string name;
};

// A friend of another service (Steam), found from the linked account.
struct FriendSuggestion {
    FriendId id;
    std::string name;
    bool onHurbex = false; // false: can only be invited to try Hurbex
    bool asked = false;    // the player already clicked
};

// A group of friends: to talk, or to play a game together (then `game` is not empty).
struct GroupMember {
    FriendId id;
    std::string name; // a member can be a friend of a friend: known by their name and photo only
    std::string photo;
};

struct GroupMessage {
    using Answer = FriendMessage::Answer;

    std::int64_t id = 0;
    FriendId from; // empty: written by the player
    std::string fromName;
    std::string text;
    std::string inviteGame;          // an invitation of the whole group to play
    Answer answer = Answer::Waiting; // the player's answer to it
    int accepted = 0;                // how many members said yes to the player's own invitation
    Clock::time_point at{};
    bool late = false; // as in FriendMessage
};

struct FriendGroup {
    std::string id;
    std::string name;
    std::string game;                 // the game of the group; empty = a group to talk
    std::vector<GroupMember> members; // the others: the player is always in
    std::vector<GroupMessage> messages; // oldest first
    int unread = 0;
};

// A game planned with a friend, or with a group (`with` is then the id of the group).
struct PlannedGame {
    std::string with;
    std::string withName;
    std::string game;
    Clock::time_point at{};
};

// What a friend did, told by their own Hurbex (see PlayNews.h for what it can know).
struct FriendActivity {
    FriendId who;
    std::string name;
    NewsKind kind = NewsKind::Played;
    std::string game;             // empty for a badge
    std::string badge;            // Badge only: its id
    std::chrono::seconds time{0}; // Played, Record, Hours
    Clock::time_point at{};
};

// Can the friends be shown now? The fake ones of the demo are always Ready.
enum class FriendsLink {
    Ready,
    SignedOut,   // no account on this PC
    NameNeeded,  // signed in, but no Hurbex name chosen yet
    Connecting,  // the first answer of the server is on its way
    Offline,     // not reachable: what was received before stays shown
    Unavailable, // the server does not have this service
};

struct FriendsState {
    FriendsLink link = FriendsLink::Ready;
    std::string me;      // the player's own Hurbex name
    bool sharing = true; // friends see what the player plays (F-AM-11)
    ShownToFriends shown; // the player's own choice
    std::string page;     // the code of their public page (pageLink(), FriendsRules.h); empty: turned off
    std::optional<std::string> myPhoto; // nothing: never chosen; empty: taken away
    bool linkWaiting = false; // an invitation link was opened, but not read yet (signed out, no name…)
    std::vector<Friend> friends;
    std::vector<FriendRequest> requests;
    std::vector<SentRequest> sent;
    std::vector<BlockedPlayer> blocked; // by the player; who blocked them is never told
    std::vector<FriendSuggestion> suggestions;
    std::vector<FriendGroup> groups;
    std::vector<PlannedGame> plans;
    std::vector<FriendActivity> activity; // newest first
};

} // namespace hurbex
