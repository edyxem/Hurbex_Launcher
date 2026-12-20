#pragma once
// Game controllers, as Hurbex sees them: no library here (SDL lives in src/adapters/gamepad_sdl).
//
// Buttons are named by their PLACE on the controller, not by what is written on them:
// South is the bottom face button (A on Xbox, Cross on PlayStation, B on Nintendo). The family
// says what is written on them, so the screens can show the right letters or symbols and the
// Nintendo controllers confirm with the button marked A, as on a Switch.

#include <cstdint>
#include <optional>
#include <string>

namespace hurbex {

using GamepadId = std::uint32_t; // given by the adapter; a controller unplugged and plugged again gets a new one

// What is written on the face buttons (and the shape of the icon in the header).
enum class GamepadFamily : std::uint8_t { Xbox, PlayStation, Nintendo, Generic };

enum class GamepadPower : std::uint8_t {
    Unknown,   // not told yet (a PS4 controller tells it a moment after it connects), or never
    OnBattery, // wireless, running on its battery
    Charging,
    Charged,
    Wired      // no battery (or the controller does not say)
};

struct GamepadInfo {
    GamepadId id = 0;
    std::string name;                 // "PS4 Controller", "Xbox Series X Controller"…
    GamepadFamily family = GamepadFamily::Generic;
    GamepadPower power = GamepadPower::Unknown;
    int batteryPercent = -1;          // 0 to 100, or -1 when not known
    bool wireless = false;

    [[nodiscard]] bool operator==(const GamepadInfo&) const = default;
};

// Buttons by place. The sticks and the triggers are turned into buttons too (pushed past a
// threshold), so the rest of Hurbex only deals with "pressed or not".
enum class GamepadButton : std::uint8_t {
    South, East, West, North,           // face buttons
    LeftShoulder, RightShoulder,        // LB / RB, L1 / R1
    LeftTrigger, RightTrigger,          // LT / RT, L2 / R2 (pushed past the threshold)
    LeftStickClick, RightStickClick,    // L3 / R3
    View, Menu,                         // View / Menu (Xbox), Share / Options (PlayStation), - / + (Nintendo)
    Guide,                              // Xbox button, PS button, Home button
    Touchpad,                           // PlayStation touchpad click
    DpadUp, DpadDown, DpadLeft, DpadRight,
    LeftStickUp, LeftStickDown, LeftStickLeft, LeftStickRight,
    RightStickUp, RightStickDown,
    Count
};

// Several buttons at once: bit N = GamepadButton N.
using GamepadButtonMask = std::uint32_t;

[[nodiscard]] constexpr GamepadButtonMask maskOf(GamepadButton button) {
    return GamepadButtonMask{1} << static_cast<unsigned>(button);
}

// What a button does in Hurbex.
enum class GamepadAction : std::uint8_t {
    Up, Down, Left, Right, // move the selection
    Confirm,               // open, press (A / Cross)
    Back,                  // go back, close (B / Circle)
    GameMenu,              // menu of the selected game (X / Square)
    Search,                // search palette (Y / Triangle)
    PrevScreen, NextScreen,// header tabs (LB / RB)
    PageUp, PageDown,      // one page of scrolling (LT / RT)
    ScrollUp, ScrollDown,  // smooth scrolling, repeated while held (right stick)
    Settings,              // Menu / Options
    Notifications,         // View / Share
    Home,                  // L3
    Profile,               // R3 (on Home: the next view)
    ShowHurbex,            // Guide / PS / Home button: shows Hurbex, or goes back to the running game
    Count
};

using GamepadActionMask = std::uint32_t;

[[nodiscard]] constexpr GamepadActionMask maskOf(GamepadAction action) {
    return GamepadActionMask{1} << static_cast<unsigned>(action);
}

// The default role of each button. Nintendo controllers follow what is written on the buttons:
// the right one (marked A) confirms and the bottom one (marked B) goes back.
[[nodiscard]] std::optional<GamepadAction> defaultAction(GamepadButton button, GamepadFamily family);

// All the actions of the pressed buttons.
[[nodiscard]] GamepadActionMask actionsOf(GamepadButtonMask buttons, GamepadFamily family);

// Positions of the sticks and triggers, as read from the controller.
struct GamepadAxes {
    int leftX = 0, leftY = 0;   // -32768 to 32767; Y grows DOWNWARDS (pushed up = negative)
    int rightX = 0, rightY = 0;
    int leftTrigger = 0;        // 0 (released) to 32767 (fully pressed)
    int rightTrigger = 0;
};

// Sticks pushed past half of their course, triggers past a third, become buttons. A direction
// already pressed stays pressed until it comes back under a lower threshold: a stick held near
// the threshold does not flicker (which would repeat the move).
inline constexpr int kStickPress = 16000;
inline constexpr int kStickRelease = 12000;
inline constexpr int kTriggerPress = 12000;
inline constexpr int kTriggerRelease = 8000;

[[nodiscard]] GamepadButtonMask axisButtons(const GamepadAxes& axes, GamepadButtonMask previous);

} // namespace hurbex
