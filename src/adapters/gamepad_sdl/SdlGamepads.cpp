#include "hurbex/adapters/SdlGamepads.h"

#include <SDL3/SDL.h>

#include <chrono>
#include <condition_variable>
#include <map>
#include <memory>
#include <utility>

namespace hurbex {

namespace {

using SteadyClock = std::chrono::steady_clock;
constexpr std::chrono::milliseconds kReadEvery{33};       // a controller is connected
constexpr std::chrono::milliseconds kLookEvery{250};      // none: only looking for a new one
constexpr std::chrono::seconds kBatteryEvery{30};         // some controllers never tell their battery

GamepadFamily familyOf(SDL_Gamepad* gamepad) {
    switch (SDL_GetGamepadType(gamepad)) {
    case SDL_GAMEPAD_TYPE_XBOX360:
    case SDL_GAMEPAD_TYPE_XBOXONE:
        return GamepadFamily::Xbox;
    case SDL_GAMEPAD_TYPE_PS3:
    case SDL_GAMEPAD_TYPE_PS4:
    case SDL_GAMEPAD_TYPE_PS5:
        return GamepadFamily::PlayStation;
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:
        return GamepadFamily::Nintendo;
    default:
        // A generic controller with the Nintendo letters (A on the right) confirms like one.
        return SDL_GetGamepadButtonLabel(gamepad, SDL_GAMEPAD_BUTTON_EAST) == SDL_GAMEPAD_BUTTON_LABEL_A
                   ? GamepadFamily::Nintendo
                   : GamepadFamily::Generic;
    }
}

GamepadPower powerOf(SDL_PowerState state) {
    switch (state) {
    case SDL_POWERSTATE_ON_BATTERY: return GamepadPower::OnBattery;
    case SDL_POWERSTATE_NO_BATTERY: return GamepadPower::Wired;
    case SDL_POWERSTATE_CHARGING: return GamepadPower::Charging;
    case SDL_POWERSTATE_CHARGED: return GamepadPower::Charged;
    default: return GamepadPower::Unknown;
    }
}

GamepadInfo infoOf(SDL_Gamepad* gamepad) {
    GamepadInfo info;
    info.id = SDL_GetGamepadID(gamepad);
    const char* name = SDL_GetGamepadName(gamepad);
    info.name = name != nullptr ? name : "";
    info.family = familyOf(gamepad);
    int percent = -1;
    info.power = powerOf(SDL_GetGamepadPowerInfo(gamepad, &percent));
    info.batteryPercent = percent;
    info.wireless = SDL_GetGamepadConnectionState(gamepad) == SDL_JOYSTICK_CONNECTION_WIRELESS;
    return info;
}

// SDL's buttons -> Hurbex's buttons (by place on both sides).
constexpr std::pair<SDL_GamepadButton, GamepadButton> kButtons[] = {
    {SDL_GAMEPAD_BUTTON_SOUTH, GamepadButton::South},
    {SDL_GAMEPAD_BUTTON_EAST, GamepadButton::East},
    {SDL_GAMEPAD_BUTTON_WEST, GamepadButton::West},
    {SDL_GAMEPAD_BUTTON_NORTH, GamepadButton::North},
    {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, GamepadButton::LeftShoulder},
    {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, GamepadButton::RightShoulder},
    {SDL_GAMEPAD_BUTTON_LEFT_STICK, GamepadButton::LeftStickClick},
    {SDL_GAMEPAD_BUTTON_RIGHT_STICK, GamepadButton::RightStickClick},
    {SDL_GAMEPAD_BUTTON_BACK, GamepadButton::View},
    {SDL_GAMEPAD_BUTTON_START, GamepadButton::Menu},
    {SDL_GAMEPAD_BUTTON_GUIDE, GamepadButton::Guide},
    {SDL_GAMEPAD_BUTTON_TOUCHPAD, GamepadButton::Touchpad},
    {SDL_GAMEPAD_BUTTON_DPAD_UP, GamepadButton::DpadUp},
    {SDL_GAMEPAD_BUTTON_DPAD_DOWN, GamepadButton::DpadDown},
    {SDL_GAMEPAD_BUTTON_DPAD_LEFT, GamepadButton::DpadLeft},
    {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, GamepadButton::DpadRight},
};

GamepadButtonMask held(SDL_Gamepad* gamepad, GamepadButtonMask previous) {
    GamepadButtonMask result = 0;
    for (const auto& [sdl, button] : kButtons) {
        if (SDL_GetGamepadButton(gamepad, sdl)) {
            result |= maskOf(button);
        }
    }
    GamepadAxes axes;
    axes.leftX = SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFTX);
    axes.leftY = SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFTY);
    axes.rightX = SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_RIGHTX);
    axes.rightY = SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_RIGHTY);
    axes.leftTrigger = SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER);
    axes.rightTrigger = SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);
    return result | axisButtons(axes, previous);
}

struct CloseGamepad {
    void operator()(SDL_Gamepad* gamepad) const { SDL_CloseGamepad(gamepad); }
};
using GamepadHandle = std::unique_ptr<SDL_Gamepad, CloseGamepad>;

struct Open {
    GamepadHandle handle;
    GamepadButtonMask held = 0;
};

// The thread: everything SDL happens here, from SDL_Init to SDL_Quit.
void run(const std::stop_token& stop, const IGamepads::Listener& listener) {
    // Hurbex draws its own window, not an SDL one: SDL must give the buttons anyway (GamepadService
    // checks itself that Hurbex is in front). The PS5 player lights are left alone.
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS5_PLAYER_LED, "0");
    if (!SDL_Init(SDL_INIT_GAMEPAD)) {
        return; // no controller support on this PC: Hurbex works without
    }
    {
        std::map<SDL_JoystickID, Open> open;
        std::mutex sleepMutex;
        std::condition_variable_any sleeper;
        auto nextBattery = SteadyClock::now() + kBatteryEvery;

        while (!stop.stop_requested()) {
            SDL_Event event;
            while (SDL_PollEvent(&event)) {
                switch (event.type) {
                case SDL_EVENT_GAMEPAD_ADDED:
                    if (!open.contains(event.gdevice.which)) {
                        if (SDL_Gamepad* gamepad = SDL_OpenGamepad(event.gdevice.which)) {
                            open[event.gdevice.which].handle.reset(gamepad);
                            if (listener.connected) {
                                listener.connected(infoOf(gamepad));
                            }
                        }
                    }
                    break;
                case SDL_EVENT_GAMEPAD_REMOVED:
                    if (open.erase(event.gdevice.which) > 0 && listener.disconnected) {
                        listener.disconnected(event.gdevice.which);
                    }
                    break;
                case SDL_EVENT_JOYSTICK_BATTERY_UPDATED:
                    if (open.contains(event.jbattery.which) && listener.powerChanged) {
                        listener.powerChanged(event.jbattery.which, powerOf(event.jbattery.state),
                                              event.jbattery.percent);
                    }
                    break;
                default:
                    break;
                }
            }

            const bool readBattery = SteadyClock::now() >= nextBattery;
            if (readBattery) {
                nextBattery = SteadyClock::now() + kBatteryEvery;
            }
            for (auto& [id, pad] : open) {
                pad.held = held(pad.handle.get(), pad.held);
                if (listener.buttons) {
                    listener.buttons(id, pad.held);
                }
                if (readBattery && listener.powerChanged) {
                    int percent = -1;
                    const GamepadPower power = powerOf(SDL_GetGamepadPowerInfo(pad.handle.get(), &percent));
                    listener.powerChanged(id, power, percent); // the service ignores what did not change
                }
            }

            std::unique_lock lock(sleepMutex);
            sleeper.wait_for(lock, stop, open.empty() ? kLookEvery : kReadEvery, [] { return false; });
        }
    } // the controllers are closed here, before SDL stops
    SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
    SDL_Quit();
}

} // namespace

SdlGamepads::~SdlGamepads() { stop(); }

void SdlGamepads::start(Listener listener) {
    std::scoped_lock lock(mutex_);
    if (thread_.joinable()) {
        return; // already reading
    }
    thread_ = std::jthread([listener = std::move(listener)](std::stop_token stop) { run(stop, listener); });
}

void SdlGamepads::stop() {
    std::jthread ending;
    {
        std::scoped_lock lock(mutex_);
        ending = std::move(thread_);
    }
    if (ending.joinable()) {
        ending.request_stop();
        ending.join(); // nothing is told after this
    }
}

} // namespace hurbex
