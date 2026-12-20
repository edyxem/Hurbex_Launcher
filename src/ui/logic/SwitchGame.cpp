#include "hurbex/ui/SwitchGame.h"

#include <utility>

namespace hurbex {

void SwitchGame::ask(GameId running, Wanted wanted) {
    state_ = State::Ask;
    running_ = std::move(running);
    wanted_ = std::move(wanted);
    ++attempt_;
}

void SwitchGame::askToQuit(GameId running) {
    state_ = State::Ask;
    running_ = std::move(running);
    wanted_.reset();
    ++attempt_;
}

std::optional<std::uint64_t> SwitchGame::confirm() {
    if (state_ != State::Ask && state_ != State::Stuck) {
        return std::nullopt; // a second press while the game closes
    }
    state_ = State::Closing;
    return ++attempt_;
}

void SwitchGame::timeUp(std::uint64_t attempt) {
    if (state_ == State::Closing && attempt == attempt_) {
        state_ = State::Stuck;
    }
}

std::optional<SwitchGame::Wanted> SwitchGame::ended(const GameId& id) {
    if (state_ == State::Hidden || id != running_) {
        return std::nullopt;
    }
    // Ended by itself while the question was asked: the place is free, but the player has not
    // answered yet; the question simply goes away.
    const bool start = state_ != State::Ask;
    auto wanted = std::move(wanted_);
    cancel();
    return start ? std::move(wanted) : std::nullopt;
}

void SwitchGame::cancel() {
    state_ = State::Hidden;
    running_.clear();
    wanted_.reset();
    ++attempt_;
}

} // namespace hurbex
