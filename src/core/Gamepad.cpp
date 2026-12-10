#include "hurbex/core/Gamepad.h"

namespace hurbex {

std::optional<GamepadAction> defaultAction(GamepadButton button, GamepadFamily family) {
    // Nintendo: A is on the right and B at the bottom, X at the top and Y on the left.
    // Its buttons are swapped back here so that "A" confirms and "X" opens the game menu.
    if (family == GamepadFamily::Nintendo) {
        switch (button) {
        case GamepadButton::South: button = GamepadButton::East; break;
        case GamepadButton::East: button = GamepadButton::South; break;
        case GamepadButton::West: button = GamepadButton::North; break;
        case GamepadButton::North: button = GamepadButton::West; break;
        default: break;
        }
    }
    switch (button) {
    case GamepadButton::South: return GamepadAction::Confirm;
    case GamepadButton::East: return GamepadAction::Back;
    case GamepadButton::West: return GamepadAction::GameMenu;
    case GamepadButton::North: return GamepadAction::Search;
    case GamepadButton::LeftShoulder: return GamepadAction::PrevScreen;
    case GamepadButton::RightShoulder: return GamepadAction::NextScreen;
    case GamepadButton::LeftTrigger: return GamepadAction::PageUp;
    case GamepadButton::RightTrigger: return GamepadAction::PageDown;
    case GamepadButton::LeftStickClick: return GamepadAction::Home;
    case GamepadButton::RightStickClick: return GamepadAction::Profile;
    case GamepadButton::View: return GamepadAction::Notifications;
    case GamepadButton::Menu: return GamepadAction::Settings;
    case GamepadButton::Guide: return GamepadAction::ShowHurbex;
    case GamepadButton::Touchpad: return GamepadAction::Notifications; // same as Share, next to it
    case GamepadButton::DpadUp:
    case GamepadButton::LeftStickUp: return GamepadAction::Up;
    case GamepadButton::DpadDown:
    case GamepadButton::LeftStickDown: return GamepadAction::Down;
    case GamepadButton::DpadLeft:
    case GamepadButton::LeftStickLeft: return GamepadAction::Left;
    case GamepadButton::DpadRight:
    case GamepadButton::LeftStickRight: return GamepadAction::Right;
    case GamepadButton::RightStickUp: return GamepadAction::ScrollUp;
    case GamepadButton::RightStickDown: return GamepadAction::ScrollDown;
    case GamepadButton::Count: break;
    }
    return std::nullopt;
}

GamepadActionMask actionsOf(GamepadButtonMask buttons, GamepadFamily family) {
    GamepadActionMask actions = 0;
    for (unsigned i = 0; i < static_cast<unsigned>(GamepadButton::Count); ++i) {
        const auto button = static_cast<GamepadButton>(i);
        if ((buttons & maskOf(button)) == 0) {
            continue;
        }
        if (const auto action = defaultAction(button, family)) {
            actions |= maskOf(*action);
        }
    }
    return actions;
}

namespace {

// One direction of an axis: pressed past `press`, released under `release` (hysteresis).
bool pastThreshold(int value, int press, int release, bool wasPressed) {
    return value >= (wasPressed ? release : press);
}

} // namespace

GamepadButtonMask axisButtons(const GamepadAxes& axes, GamepadButtonMask previous) {
    GamepadButtonMask result = 0;
    const auto stick = [&](int value, GamepadButton button) {
        if (pastThreshold(value, kStickPress, kStickRelease, (previous & maskOf(button)) != 0)) {
            result |= maskOf(button);
        }
    };
    const auto trigger = [&](int value, GamepadButton button) {
        if (pastThreshold(value, kTriggerPress, kTriggerRelease, (previous & maskOf(button)) != 0)) {
            result |= maskOf(button);
        }
    };
    stick(-axes.leftY, GamepadButton::LeftStickUp);
    stick(axes.leftY, GamepadButton::LeftStickDown);
    stick(-axes.leftX, GamepadButton::LeftStickLeft);
    stick(axes.leftX, GamepadButton::LeftStickRight);
    stick(-axes.rightY, GamepadButton::RightStickUp);
    stick(axes.rightY, GamepadButton::RightStickDown);
    trigger(axes.leftTrigger, GamepadButton::LeftTrigger);
    trigger(axes.rightTrigger, GamepadButton::RightTrigger);
    return result;
}

} // namespace hurbex
