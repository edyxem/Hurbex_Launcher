#pragma once
// An alarm clock: rings once, at the time asked, on the UI thread. Used for the reminder of a
// planned game. The timers of HomeView stop while the window is minimised (nothing is drawn);
// this one does not. Its thread sleeps until then: 0 % CPU.

#include "UiDispatcher.h"

#include <chrono>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <optional>
#include <thread>

namespace hurbex {

class Alarm {
public:
    using Time = std::chrono::system_clock::time_point;

    // quiet: ringing alone does not draw a frame (UiDispatcher::postQuiet).
    Alarm(UiDispatcher& dispatcher, std::function<void()> ring, bool quiet = false);

    // Replaces the time asked before; nothing = no alarm.
    void set(std::optional<Time> at);

private:
    void run(const std::stop_token& stop);

    UiDispatcher& dispatcher_;
    std::function<void()> ring_;
    bool quiet_;
    std::mutex mutex_;
    std::condition_variable_any changed_;
    std::optional<Time> at_;
    std::jthread thread_; // last: stopped and joined first
};

} // namespace hurbex
