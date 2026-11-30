#pragma once
// The UI loop sleeps while nothing happens (power_save: 0 % CPU), but an XInput controller sends no
// window message: without help, a press would wait for the next unrelated wake-up (up to 10 s).
// This thread reads the controllers and wakes the loop only while an input is active (at most
// 60 times a second) and only while Hurbex is the foreground window; otherwise it checks for a
// connected controller once a second.

#include <functional>
#include <stop_token>
#include <thread>

namespace hurbex::app {

// Is the foreground window one of this process's windows? (A controller used in a game must not
// drive Hurbex behind it.)
[[nodiscard]] bool ownsForegroundWindow();

class GamepadWaker final {
public:
    explicit GamepadWaker(std::function<void()> wake);

    GamepadWaker(const GamepadWaker&) = delete;
    GamepadWaker& operator=(const GamepadWaker&) = delete;

private:
    void run(std::stop_token stop);

    std::function<void()> wake_;
    std::jthread thread_; // last: started once the other members exist, joined first
};

} // namespace hurbex::app
