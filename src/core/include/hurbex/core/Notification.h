#pragma once
// A notification of the notifications panel: things Hurbex noticed by itself, and what the
// friends do (v1.1).

#include "hurbex/core/Session.h"
#include "hurbex/core/Types.h"

#include <cstdint>
#include <string>

namespace hurbex {

enum class NotificationKind : std::uint8_t {
    GameAdded,     // a newly installed game was found (count > 1: several at once)
    GameRemoved,   // a game was uninstalled
    UpdateNeeded,  // its store says it must be updated
    BadgeUnlocked, // detail = badge id
    GamepadBatteryLow, // detail = controller name, count = battery percentage
    // Friends (v1.1). `source` = id of the request, friend or group; detail = their name. Never
    // the text of a message. The numbers are saved in the database: add new kinds at the end.
    FriendRequest,
    FriendAccepted, // the player's own request was accepted
    FriendMessage,  // count = unread messages
    GroupMessage,
    FriendInvite, // game = NAME of the game (a friend may own it on another store)
    GroupInvite,
    PlanSoon, // a planned game: game = its name, count = minutes left when it was told
    InviteAccepted, // a friend said yes to the player's invitation: game = NAME of the game
};

struct Notification {
    std::int64_t id = 0; // given by the database
    NotificationKind kind = NotificationKind::GameAdded;
    GameId game;         // the game concerned (the first one when count > 1)
    std::string detail;  // badge id, game name…
    int count = 1;
    Clock::time_point createdAt{};
    bool read = false;
    std::string source; // friends only: who it comes from
};

} // namespace hurbex
