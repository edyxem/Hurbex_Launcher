#pragma once
// Tells which program comes to the front, to notice a game started without Hurbex (from Steam,
// from the desktop…). Windows calls Hurbex at each change: no polling, 0 % CPU, and nothing is
// injected in the other programs (WINEVENT_OUTOFCONTEXT).

#include <cstdint>
#include <functional>

namespace hurbex {

class ForegroundWatcher {
public:
    ForegroundWatcher() = default;
    ~ForegroundWatcher();
    ForegroundWatcher(const ForegroundWatcher&) = delete;
    ForegroundWatcher& operator=(const ForegroundWatcher&) = delete;

    // UI thread (it needs a message loop); one watcher at a time. `onFront` receives the process
    // id, first of every program that has a window now, then of each one that comes to the front.
    void start(std::function<void(std::uint32_t processId)> onFront);
    void stop();

private:
    void* hook_ = nullptr; // HWINEVENTHOOK
};

} // namespace hurbex
