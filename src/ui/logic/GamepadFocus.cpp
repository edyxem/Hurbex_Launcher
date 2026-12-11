#include "hurbex/ui/GamepadFocus.h"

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
            if (items[i].top < items[first].top || (items[i].top == items[first].top && items[i].left < items[first].left)) {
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
        float forward = 0.0f;       // how far in the direction pushed
        float perpendicular = 0.0f; // how far off to the side
        switch (direction) {
        case FocusDirection::Up: forward = -deltaY; perpendicular = std::abs(deltaX); break;
        case FocusDirection::Down: forward = deltaY; perpendicular = std::abs(deltaX); break;
        case FocusDirection::Left: forward = -deltaX; perpendicular = std::abs(deltaY); break;
        case FocusDirection::Right: forward = deltaX; perpendicular = std::abs(deltaY); break;
        }
        // Behind, or much more to the side than ahead: not in that direction.
        if (forward <= 1.0f || forward < perpendicular * 0.35f) {
            continue;
        }
        const float score = forward + perpendicular * 1.5f; // the side counts more: stay in line
        if (score < bestScore) {
            bestScore = score;
            best = i;
        }
    }
    return best;
}

} // namespace hurbex
