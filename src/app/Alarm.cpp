#include "Alarm.h"

#include <utility>

namespace hurbex {

Alarm::Alarm(UiDispatcher& dispatcher, std::function<void()> ring, bool quiet)
    : dispatcher_(dispatcher), ring_(std::move(ring)), quiet_(quiet), thread_([this](const std::stop_token& stop) { run(stop); }) {}

void Alarm::set(std::optional<Time> at) {
    {
        std::scoped_lock lock(mutex_);
        at_ = at;
    }
    changed_.notify_one();
}

void Alarm::run(const std::stop_token& stop) {
    std::unique_lock lock(mutex_);
    while (!stop.stop_requested()) {
        if (!at_) {
            changed_.wait(lock, stop, [this] { return at_.has_value(); });
            continue;
        }
        const Time at = *at_;
        // Woken early when the time asked changes; the loop then waits for the new one.
        if (changed_.wait_until(lock, stop, at, [this, at] { return at_ != at; }) || stop.stop_requested()) {
            continue;
        }
        if (std::chrono::system_clock::now() < at) {
            continue; // the clock of the PC was changed meanwhile
        }
        at_.reset();
        quiet_ ? dispatcher_.postQuiet(ring_) : dispatcher_.post(ring_);
    }
}

} // namespace hurbex
