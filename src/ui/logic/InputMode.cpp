#include "hurbex/ui/InputMode.h"

namespace hurbex {

bool InputMode::controllersChanged(std::size_t count) {
    const bool before = gamepad_;
    if (count == 0) {
        gamepad_ = false; // the last one went
    } else if (count > count_) {
        gamepad_ = true; // one more plugged in (or already there at start)
    }
    count_ = count;
    return gamepad_ != before;
}

bool InputMode::padUsed() {
    const bool before = gamepad_;
    gamepad_ = true;
    return gamepad_ != before;
}

bool InputMode::keyTyped() {
    const bool before = gamepad_;
    gamepad_ = false;
    return gamepad_ != before;
}

bool showsPlayStationSymbols(const std::vector<GamepadInfo>& controllers, std::optional<GamepadId> active) {
    if (controllers.empty()) {
        return false;
    }
    for (const GamepadInfo& pad : controllers) {
        if (active == pad.id) {
            return pad.family == GamepadFamily::PlayStation;
        }
    }
    return controllers.front().family == GamepadFamily::PlayStation;
}

} // namespace hurbex
