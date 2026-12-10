#pragma once
// Port "gamepads": reads every connected game controller.
// Implemented by src/adapters/gamepad_sdl (SDL3, on its own thread). Hurbex never talks to a
// controller anywhere else.

#include "hurbex/core/Gamepad.h"

#include <functional>

namespace hurbex {

class IGamepads {
public:
    virtual ~IGamepads() = default;

    // Everything the adapter tells, ALWAYS on its own thread.
    struct Listener {
        std::function<void(const GamepadInfo&)> connected;
        std::function<void(GamepadId)> disconnected;
        std::function<void(GamepadId, GamepadPower, int batteryPercent)> powerChanged;
        // The buttons held right now (sticks and triggers already turned into buttons),
        // sent at every reading of a connected controller, even when nothing changed.
        std::function<void(GamepadId, GamepadButtonMask)> buttons;
    };

    // Starts reading the controllers (the ones already connected are told with `connected`).
    virtual void start(Listener listener) = 0;

    // Stops reading and lets the controllers go (Hurbex asleep during a game: the game has
    // them alone). Nothing is told after it returns. Safe to call twice.
    virtual void stop() = 0;
};

} // namespace hurbex
