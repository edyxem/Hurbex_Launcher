#pragma once
// What Hurbex does with the controllers. The adapter (IGamepads) tells which buttons are held;
// this service turns them into actions for the screens, and keeps the list of controllers for
// the header icons.
//
//  - Every controller drives Hurbex. Their buttons are put together: a press seen on two
//    controllers at the same moment is ONE action.
//  - A direction held down moves again after a moment, then regularly (like a key held down).
//  - Hurbex not in front (a game, another program): the buttons do nothing, except the Guide /
//    PS / Home button, which brings Hurbex to the front.
//  - Copies: DS4Windows (and the like) shows a PlayStation controller to Windows as a second,
//    Xbox controller that repeats every press. Two controllers whose presses match within a
//    few milliseconds, again and again, are one: the copy is hidden from the list.
//  - Low battery: told once per charge (event ManetteBatterieFaible).
//
// Thread-safe: the adapter calls it on its own thread. The actions are given to onAction on
// that thread; src/app brings them back to the UI thread.

#include "hurbex/core/EventBus.h"
#include "hurbex/core/Gamepad.h"

#include <array>
#include <chrono>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <utility>
#include <vector>

namespace hurbex {

class GamepadService {
public:
    using SteadyClock = std::chrono::steady_clock;
    using Now = std::function<SteadyClock::time_point()>;
    using Foreground = std::function<bool()>; // is a Hurbex window in front?

    GamepadService(EventBus& bus, Foreground foreground, Now now = SteadyClock::now);
    GamepadService(const GamepadService&) = delete;
    GamepadService& operator=(const GamepadService&) = delete;

    // Receives the actions (on the adapter's thread). Set it before the adapter starts.
    void setOnAction(std::function<void(GamepadAction)> onAction);

    // --- Called by the adapter (IGamepads::Listener) ---
    void connected(GamepadInfo info);
    void disconnected(GamepadId id);
    void powerChanged(GamepadId id, GamepadPower power, int batteryPercent);
    void buttons(GamepadId id, GamepadButtonMask held);
    // The adapter stopped (Hurbex asleep during a game): every controller is forgotten.
    void reset();

    // --- For the header ---
    // Connected controllers, in the order they came, copies left out.
    [[nodiscard]] std::vector<GamepadInfo> controllers() const;
    // The controller used last (its icon stands out), if any.
    [[nodiscard]] std::optional<GamepadId> active() const;

    // Battery under this (on battery): told once, until it charges or goes back over it + 5.
    static constexpr int kLowBattery = 15;
    // Held direction: moves again after kFirstRepeat, then every kDirectionRepeat.
    static constexpr std::chrono::milliseconds kFirstRepeat{320};
    static constexpr std::chrono::milliseconds kDirectionRepeat{170}; // slow enough for the cards to finish their move
    static constexpr std::chrono::milliseconds kPageRepeat{250};
    static constexpr std::chrono::milliseconds kScrollRepeat{30}; // right stick: about 33 steps a second
    // Presses of the same button on two controllers less than this apart are "the same press";
    // kCopyMatches of them make the second controller a copy.
    static constexpr std::chrono::milliseconds kCopyWindow{60};
    static constexpr int kCopyMatches = 3;

private:
    struct Pad {
        GamepadInfo info;
        int order = 0;                   // connection order
        GamepadButtonMask held = 0;
        std::array<std::optional<SteadyClock::time_point>, static_cast<std::size_t>(GamepadButton::Count)> lastPress{};
        bool lowBatteryTold = false;
    };

    // notePress returns true when the header must be told (a copy found, another active controller).
    Pad* find(GamepadId id);
    void checkBattery(Pad& pad, std::vector<GamepadInfo>& lowBattery);
    bool notePress(Pad& pad, GamepadButton button, SteadyClock::time_point now);
    [[nodiscard]] bool isCopy(GamepadId id) const { return copies_.contains(id); }
    [[nodiscard]] GamepadActionMask heldActions() const;
    void runActions(SteadyClock::time_point now, std::vector<GamepadAction>& out);

    EventBus& bus_;
    Foreground foreground_;
    Now now_;

    mutable std::mutex mutex_;
    std::function<void(GamepadAction)> onAction_;
    std::vector<Pad> pads_;
    int nextOrder_ = 0;
    std::map<std::pair<GamepadId, GamepadId>, int> matches_; // pair (smaller id first) -> matching presses
    std::set<GamepadId> copies_;
    std::optional<GamepadId> active_;
    GamepadActionMask previousActions_ = 0;
    std::array<SteadyClock::time_point, static_cast<std::size_t>(GamepadAction::Count)> nextRepeat_{};
};

} // namespace hurbex
