#include "hurbex/ui/logic/GamepadFocus.h"

#include <cmath>
#include <limits>

namespace hurbex {

std::optional<std::size_t> nextFocusTarget(std::span<const FocusRect> items, std::optional<std::size_t> current,
                                           FocusDirection direction) {
    if (items.empty()) {
        return std::nullopt;
    }

    if (!current || *current >= items.size()) {
        std::size_t first = 0;
        for (std::size_t i = 1; i < items.size(); ++i) {
            if (items[i].top < items[first].top ||
                (items[i].top == items[first].top && items[i].left < items[first].left)) {
                first = i;
            }
        }
        return first;
    }

    const FocusRect& origin = items[*current];
    const float originX = origin.left + origin.width / 2.0f;
    const float originY = origin.top + origin.height / 2.0f;
    float bestScore = std::numeric_limits<float>::max();
    std::optional<std::size_t> best;

    for (std::size_t i = 0; i < items.size(); ++i) {
        if (i == *current) {
            continue;
        }
        const float deltaX = items[i].left + items[i].width / 2.0f - originX;
        const float deltaY = items[i].top + items[i].height / 2.0f - originY;
        float forward = 0.0f;
        float perpendicular = 0.0f;
        switch (direction) {
        case FocusDirection::Up:
            forward = -deltaY;
            perpendicular = std::abs(deltaX);
            break;
        case FocusDirection::Down:
            forward = deltaY;
            perpendicular = std::abs(deltaX);
            break;
        case FocusDirection::Left:
            forward = -deltaX;
            perpendicular = std::abs(deltaY);
            break;
        case FocusDirection::Right:
            forward = deltaX;
            perpendicular = std::abs(deltaY);
            break;
        }
        if (forward <= 1.0f || forward < perpendicular * 0.35f) {
            continue;
        }
        const float score = forward + perpendicular * 1.5f;
        if (score < bestScore) {
            bestScore = score;
            best = i;
        }
    }
    return best;
}

bool isSonyGamepad(std::uint16_t vendorId, std::uint16_t usagePage, std::uint16_t usage) {
    constexpr std::uint16_t sonyVendorId = 0x054C;
    constexpr std::uint16_t genericDesktopUsagePage = 0x01;
    constexpr std::uint16_t joystickUsage = 0x04;
    constexpr std::uint16_t gamepadUsage = 0x05;
    return vendorId == sonyVendorId && usagePage == genericDesktopUsagePage &&
           (usage == joystickUsage || usage == gamepadUsage);
}

} // namespace hurbex
