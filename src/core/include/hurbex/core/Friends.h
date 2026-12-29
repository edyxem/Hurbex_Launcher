#pragma once
// The friends of the player, as the Friends screen shows them (v1.1). Only plain data here: where
// it comes from (the online service, or fake friends with --demo) is behind the IFriends port.
//
// A game is known by its NAME: two friends may own the same game on two different stores, with
// two different ids.

#include "hurbex/core/Session.h" // Clock

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace hurbex {

using FriendId = std::string;

// Can a game be played together? Unknown: nobody told us, so an invitation stays possible.
enum class PlayMode { Unknown, Solo, Multiplayer };

// A line of a conversation: a text, or an invitation to play (then `inviteGame` is not empty).
struct FriendMessage {
    enum class Answer { Waiting, Accepted, Declined };

    std::int64_t id = 0;
    bool mine = false; // written by the player, not by the friend
    std::string text;
    std::string inviteGame;
    Answer answer = Answer::Waiting; // invitations only
    Clock::time_point at{};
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
};

// Someone who asks to be the player's friend.
struct FriendRequest {
    FriendId id;
    std::string name;
    int mutualFriends = 0;
    std::string playing;
};

// A request the player sent, not answered yet.
struct SentRequest {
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

// A game planned with a friend.
struct PlannedGame {
    FriendId with;
    std::string withName;
    std::string game;
    Clock::time_point at{};
};

struct FriendActivity {
    enum class Kind {
        Started,
        Finished,
        Record,
        Milestone, // `detail` says what ("a battu le gardien de la faille sur")
    };
    FriendId who;
    std::string name;
    Kind kind = Kind::Started;
    std::string detail;
    std::string game;
    Clock::time_point at{};
};

struct FriendsState {
    std::vector<Friend> friends;
    std::vector<FriendRequest> requests;
    std::vector<SentRequest> sent;
    std::vector<FriendSuggestion> suggestions;
    std::vector<PlannedGame> plans;
    std::vector<FriendActivity> activity; // newest first
};

} // namespace hurbex
