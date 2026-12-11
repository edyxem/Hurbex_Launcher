#pragma once
// The controller icons of the header: one per connected controller (4 at most), with a battery
// bar, the controller used last standing out. Pure logic, tested.

#include "hurbex/core/Gamepad.h"

#include <optional>
#include <string>
#include <vector>

namespace hurbex {

struct GamepadBadge {
    int level = -1;        // battery, 0 to 100; -1: no bar (battery not known, or none)
    std::string width;     // width of the bar for the style, "64%"
    bool charging = false; // the lightning sign
    bool low = false;      // the bar turns orange
    bool active = false;   // the controller used last
    std::string label;     // shown on hover: "PS4 Controller · 64 %", "Xbox Controller · Charging"

    [[nodiscard]] bool operator==(const GamepadBadge&) const = default;
};

struct GamepadBadgeTexts {
    std::string charging; // "Charging"
    std::string wired;    // "Wired"
};

inline constexpr std::size_t kMaxGamepadBadges = 4;
inline constexpr int kLowBatteryBar = 20; // under this, the bar is orange

[[nodiscard]] std::vector<GamepadBadge> gamepadBadges(const std::vector<GamepadInfo>& controllers,
                                                      std::optional<GamepadId> active, const GamepadBadgeTexts& texts);

} // namespace hurbex
