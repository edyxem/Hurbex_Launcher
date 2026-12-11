#pragma once
// A notification of the notifications panel (v1: things Hurbex noticed by itself;
// invitations and friends come with the social module, v1.1).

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
};

struct Notification {
    std::int64_t id = 0; // given by the database
    NotificationKind kind = NotificationKind::GameAdded;
    GameId game;         // the game concerned (the first one when count > 1)
    std::string detail;  // badge id, game name…
    int count = 1;
    Clock::time_point createdAt{};
    bool read = false;
};

} // namespace hurbex
