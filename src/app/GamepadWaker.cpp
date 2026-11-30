#include "GamepadWaker.h"

#include <Windows.h>
#include <Xinput.h>

#include <array>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <mutex>
#include <utility>

namespace hurbex::app {
namespace {

constexpr std::chrono::milliseconds kActiveInterval{16}; // an input is held: 60 checks a second
constexpr std::chrono::milliseconds kRestInterval{33};   // connected, at rest: a press is seen within 33 ms
constexpr std::chrono::milliseconds kScanInterval{1000}; // full scan of the 4 slots (new controller)
constexpr int kStickDeadZone = 8000;                            // below every stick binding threshold
constexpr int kTriggerDeadZone = 30;

bool isActive(const XINPUT_GAMEPAD& pad) {
    return pad.wButtons != 0 || std::abs(pad.sThumbLX) > kStickDeadZone || std::abs(pad.sThumbLY) > kStickDeadZone ||
           std::abs(pad.sThumbRX) > kStickDeadZone || std::abs(pad.sThumbRY) > kStickDeadZone ||
           pad.bLeftTrigger > kTriggerDeadZone || pad.bRightTrigger > kTriggerDeadZone;
}

} // namespace

bool ownsForegroundWindow() {
    const HWND foreground = GetForegroundWindow();
    if (foreground == nullptr) {
        return false;
    }
    DWORD processId = 0;
    GetWindowThreadProcessId(foreground, &processId);
    return processId == GetCurrentProcessId();
}

GamepadWaker::GamepadWaker(std::function<void()> wake)
    : wake_(std::move(wake)), thread_([this](std::stop_token stop) { run(std::move(stop)); }) {}

void GamepadWaker::run(std::stop_token stop) {
    using Clock = std::chrono::steady_clock;
    std::mutex mutex;
    std::condition_variable_any sleeper;
    bool wasActive = false;
    // Reading an empty slot is slow in XInput (it looks for a device each time): the empty slots are
    // read only during the full scan, once a second; the connected ones at every turn.
    std::array<bool, XUSER_MAX_COUNT> connected{};
    Clock::time_point nextScan{};
    while (!stop.stop_requested()) {
        const auto now = Clock::now();
        const bool fullScan = now >= nextScan;
        if (fullScan) {
            nextScan = now + kScanInterval;
        }
        bool anyConnected = false;
        bool active = false;
        for (DWORD slot = 0; slot < XUSER_MAX_COUNT; ++slot) {
            if (!fullScan && !connected[slot]) {
                continue;
            }
            XINPUT_STATE state{};
            connected[slot] = XInputGetState(slot, &state) == ERROR_SUCCESS;
            if (connected[slot]) {
                anyConnected = true;
                active = active || isActive(state.Gamepad);
            }
        }
        active = active && ownsForegroundWindow();
        // Also once after the last input, so the loop sees the release (end of a repeat or a scroll).
        if ((active || wasActive) && wake_) {
            wake_();
        }
        wasActive = active;

        const std::chrono::milliseconds pause = !anyConnected ? kScanInterval : active ? kActiveInterval : kRestInterval;
        std::unique_lock lock(mutex);
        sleeper.wait_for(lock, stop, pause, [] { return false; });
    }
}

} // namespace hurbex::app
