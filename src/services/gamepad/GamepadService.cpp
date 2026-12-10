#include "hurbex/gamepad/GamepadService.h"

#include "hurbex/core/Events.h"

#include <algorithm>

namespace hurbex {

namespace {

constexpr auto kButtonCount = static_cast<unsigned>(GamepadButton::Count);
constexpr auto kActionCount = static_cast<unsigned>(GamepadAction::Count);

// How an action held down repeats: not at all (std::nullopt), or after a first delay then regularly.
struct Repeat {
    std::chrono::milliseconds first;
    std::chrono::milliseconds every;
};

std::optional<Repeat> repeatOf(GamepadAction action) {
    switch (action) {
    case GamepadAction::Up:
    case GamepadAction::Down:
    case GamepadAction::Left:
    case GamepadAction::Right:
        return Repeat{GamepadService::kFirstRepeat, GamepadService::kDirectionRepeat};
    case GamepadAction::PageUp:
    case GamepadAction::PageDown:
        return Repeat{GamepadService::kFirstRepeat, GamepadService::kPageRepeat};
    case GamepadAction::ScrollUp:
    case GamepadAction::ScrollDown:
        return Repeat{GamepadService::kScrollRepeat, GamepadService::kScrollRepeat};
    default:
        return std::nullopt; // one action per press
    }
}

bool batteryKnownAndLow(const GamepadInfo& info) {
    return info.power == GamepadPower::OnBattery && info.batteryPercent >= 0 &&
           info.batteryPercent < GamepadService::kLowBattery;
}

} // namespace

GamepadService::GamepadService(EventBus& bus, Foreground foreground, Now now)
    : bus_(bus), foreground_(std::move(foreground)), now_(std::move(now)) {}

void GamepadService::setOnAction(std::function<void(GamepadAction)> onAction) {
    std::scoped_lock lock(mutex_);
    onAction_ = std::move(onAction);
}

GamepadService::Pad* GamepadService::find(GamepadId id) {
    const auto it = std::ranges::find_if(pads_, [id](const Pad& pad) { return pad.info.id == id; });
    return it != pads_.end() ? &*it : nullptr;
}

void GamepadService::checkBattery(Pad& pad, std::vector<GamepadInfo>& lowBattery) {
    const GamepadInfo& info = pad.info;
    if (batteryKnownAndLow(info)) {
        if (!pad.lowBatteryTold && !isCopy(info.id)) {
            pad.lowBatteryTold = true;
            lowBattery.push_back(info);
        }
    } else if (info.power != GamepadPower::OnBattery || info.batteryPercent >= kLowBattery + 5) {
        pad.lowBatteryTold = false; // charged again: the next low battery will be told
    }
}

void GamepadService::connected(GamepadInfo info) {
    std::vector<GamepadInfo> lowBattery;
    {
        std::scoped_lock lock(mutex_);
        Pad* pad = find(info.id);
        if (pad == nullptr) {
            pads_.push_back(Pad{});
            pad = &pads_.back();
            pad->order = nextOrder_++;
        }
        pad->info = std::move(info);
        checkBattery(*pad, lowBattery);
    }
    bus_.publish(events::ManettesChangees{});
    for (const GamepadInfo& low : lowBattery) {
        bus_.publish(events::ManetteBatterieFaible{low});
    }
}

void GamepadService::disconnected(GamepadId id) {
    {
        std::scoped_lock lock(mutex_);
        std::erase_if(pads_, [id](const Pad& pad) { return pad.info.id == id; });
        std::erase_if(matches_, [id](const auto& entry) { return entry.first.first == id || entry.first.second == id; });
        copies_.erase(id);
        if (active_ == id) {
            active_.reset();
        }
        previousActions_ = heldActions(); // what it held is let go without acting
    }
    bus_.publish(events::ManettesChangees{});
}

void GamepadService::powerChanged(GamepadId id, GamepadPower power, int batteryPercent) {
    std::vector<GamepadInfo> lowBattery;
    {
        std::scoped_lock lock(mutex_);
        Pad* pad = find(id);
        if (pad == nullptr || (pad->info.power == power && pad->info.batteryPercent == batteryPercent)) {
            return;
        }
        pad->info.power = power;
        pad->info.batteryPercent = batteryPercent;
        checkBattery(*pad, lowBattery);
    }
    bus_.publish(events::ManettesChangees{});
    for (const GamepadInfo& low : lowBattery) {
        bus_.publish(events::ManetteBatterieFaible{low});
    }
}

bool GamepadService::notePress(Pad& pad, GamepadButton button, SteadyClock::time_point now) {
    const auto index = static_cast<std::size_t>(button);
    bool headerChanged = false;
    // Did another controller press the same button just before? Then it may be a copy.
    for (Pad& other : pads_) {
        if (other.info.id == pad.info.id || !other.lastPress[index].has_value() ||
            now - *other.lastPress[index] > kCopyWindow) {
            continue;
        }
        const std::pair key{std::min(pad.info.id, other.info.id), std::max(pad.info.id, other.info.id)};
        if (++matches_[key] >= kCopyMatches && !isCopy(pad.info.id) && !isCopy(other.info.id)) {
            // The copy: the Xbox one when only one of them is Xbox (what DS4Windows and the like
            // make), else the one that came last.
            const bool padXbox = pad.info.family == GamepadFamily::Xbox;
            const bool otherXbox = other.info.family == GamepadFamily::Xbox;
            const Pad& copy = padXbox != otherXbox ? (padXbox ? pad : other) : (pad.order > other.order ? pad : other);
            copies_.insert(copy.info.id);
            if (active_ == copy.info.id) {
                active_ = copy.info.id == pad.info.id ? other.info.id : pad.info.id;
            }
            headerChanged = true;
        }
    }
    pad.lastPress[index] = now;
    if (!isCopy(pad.info.id) && active_ != pad.info.id) {
        active_ = pad.info.id;
        headerChanged = true;
    }
    return headerChanged;
}

GamepadActionMask GamepadService::heldActions() const {
    GamepadActionMask actions = 0;
    for (const Pad& pad : pads_) {
        if (!isCopy(pad.info.id)) {
            actions |= actionsOf(pad.held, pad.info.family);
        }
    }
    return actions;
}

void GamepadService::runActions(SteadyClock::time_point now, std::vector<GamepadAction>& out) {
    const GamepadActionMask held = heldActions();
    const GamepadActionMask pressed = held & ~previousActions_;
    previousActions_ = held;

    // Brings Hurbex to the front from anywhere (not during a game: the adapter is stopped then).
    if ((pressed & maskOf(GamepadAction::ShowHurbex)) != 0) {
        out.push_back(GamepadAction::ShowHurbex);
    }
    if (foreground_ && !foreground_()) {
        return; // another program is in front: the controller is not for Hurbex
    }
    for (unsigned i = 0; i < kActionCount; ++i) {
        const auto action = static_cast<GamepadAction>(i);
        if (action == GamepadAction::ShowHurbex || (held & maskOf(action)) == 0) {
            continue;
        }
        const std::optional<Repeat> repeat = repeatOf(action);
        if ((pressed & maskOf(action)) != 0) {
            out.push_back(action);
            if (repeat) {
                nextRepeat_[i] = now + repeat->first;
            }
        } else if (repeat && now >= nextRepeat_[i]) {
            out.push_back(action);
            nextRepeat_[i] = now + repeat->every;
        }
    }
}

void GamepadService::buttons(GamepadId id, GamepadButtonMask held) {
    std::vector<GamepadAction> actions;
    std::function<void(GamepadAction)> onAction;
    bool headerChanged = false;
    {
        std::scoped_lock lock(mutex_);
        Pad* pad = find(id);
        if (pad == nullptr) {
            return;
        }
        const SteadyClock::time_point now = now_();
        const GamepadButtonMask pressed = held & ~pad->held;
        pad->held = held;
        for (unsigned i = 0; i < kButtonCount; ++i) {
            if ((pressed & maskOf(static_cast<GamepadButton>(i))) != 0) {
                headerChanged = notePress(*pad, static_cast<GamepadButton>(i), now) || headerChanged;
            }
        }
        runActions(now, actions);
        onAction = onAction_;
    }
    if (headerChanged) {
        bus_.publish(events::ManettesChangees{});
    }
    if (onAction) {
        for (const GamepadAction action : actions) {
            onAction(action);
        }
    }
}

void GamepadService::reset() {
    {
        std::scoped_lock lock(mutex_);
        pads_.clear();
        matches_.clear();
        copies_.clear();
        active_.reset();
        previousActions_ = 0;
    }
    bus_.publish(events::ManettesChangees{});
}

std::vector<GamepadInfo> GamepadService::controllers() const {
    std::scoped_lock lock(mutex_);
    std::vector<const Pad*> visible;
    for (const Pad& pad : pads_) {
        if (!isCopy(pad.info.id)) {
            visible.push_back(&pad);
        }
    }
    std::ranges::sort(visible, {}, &Pad::order);
    std::vector<GamepadInfo> result;
    result.reserve(visible.size());
    for (const Pad* pad : visible) {
        result.push_back(pad->info);
    }
    return result;
}

std::optional<GamepadId> GamepadService::active() const {
    std::scoped_lock lock(mutex_);
    return active_;
}

} // namespace hurbex
