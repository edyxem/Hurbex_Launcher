#include "hurbex/ui/GamepadBadges.h"

#include <algorithm>
#include <format>

namespace hurbex {

std::vector<GamepadBadge> gamepadBadges(const std::vector<GamepadInfo>& controllers, std::optional<GamepadId> active,
                                        const GamepadBadgeTexts& texts) {
    std::vector<GamepadBadge> badges;
    for (const GamepadInfo& pad : controllers) {
        if (badges.size() == kMaxGamepadBadges) {
            break;
        }
        GamepadBadge badge;
        const bool known = pad.batteryPercent >= 0 && pad.power != GamepadPower::Unknown && pad.power != GamepadPower::Wired;
        badge.level = known ? std::clamp(pad.batteryPercent, 0, 100) : -1;
        badge.width = std::format("{}%", std::max(badge.level, 0));
        badge.charging = pad.power == GamepadPower::Charging;
        badge.low = pad.power == GamepadPower::OnBattery && known && pad.batteryPercent < kLowBatteryBar;
        badge.active = active == pad.id;
        badge.label = pad.name;
        if (known) {
            badge.label += std::format(" · {} %", badge.level);
        }
        if (badge.charging) {
            badge.label += " · " + texts.charging;
        } else if (pad.power == GamepadPower::Wired) {
            badge.label += " · " + texts.wired;
        }
        badges.push_back(std::move(badge));
    }
    return badges;
}

} // namespace hurbex
