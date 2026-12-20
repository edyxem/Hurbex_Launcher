#include "hurbex/ui/GameSleep.h"

namespace hurbex {

GameSleepPolicy::Action GameSleepPolicy::gameStarted() {
    ++running_;
    if (!enabled_ || sleeping_ || running_ != 1) {
        return Action::None;
    }
    sleeping_ = true;
    return Action::Sleep;
}

GameSleepPolicy::Action GameSleepPolicy::gameResumed() {
    if (!enabled_ || sleeping_ || running_ == 0) {
        return Action::None;
    }
    sleeping_ = true;
    return Action::Sleep;
}

void GameSleepPolicy::gameAbandoned() {
    if (running_ > 0 && --running_ == 0) {
        sleeping_ = false;
    }
}

GameSleepPolicy::Action GameSleepPolicy::gameEnded() {
    if (running_ > 0) {
        --running_;
    }
    if (running_ > 0) {
        return Action::None; // another game still runs
    }
    // Comes back at the end of the game, even if the player had opened it in between
    // (it may have been minimised again by hand: bring it to the front).
    sleeping_ = false;
    return enabled_ ? Action::Wake : Action::None;
}

} // namespace hurbex
