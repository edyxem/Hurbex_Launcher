#pragma once
// Keyboard or controller: which buttons the screens show in their hints ("ESC" or "B"/"Circle").
// Controller as soon as one is plugged in (at start too) or used; keyboard again when a key is
// typed or the last controller goes. Pure logic, tested.

#include "hurbex/core/Gamepad.h"

#include <cstddef>
#include <optional>
#include <vector>

namespace hurbex {

class InputMode {
public:
    // The number of controllers changed. True when the mode changed.
    bool controllersChanged(std::size_t count);
    // A controller button was pressed. True when the mode changed.
    bool padUsed();
    // A key was typed on the keyboard. True when the mode changed.
    bool keyTyped();

    [[nodiscard]] bool gamepad() const { return gamepad_; }

private:
    bool gamepad_ = false;
    std::size_t count_ = 0;
};

// The symbols to show: PlayStation (cross, circle, square, triangle) for a PlayStation controller,
// the letters A B X Y for the others. The controller used last, else the first one.
[[nodiscard]] bool showsPlayStationSymbols(const std::vector<GamepadInfo>& controllers,
                                           std::optional<GamepadId> active);

} // namespace hurbex
