#pragma once
// IGamepads with SDL3: the only place of Hurbex that talks to the controllers.
//
// SDL lives on a thread of its own: started by start(), ended by stop(). Only SDL's controller
// part is started (no window, no sound). The controllers are read 30 times a second while one is
// connected, 4 times a second otherwise (only to see a new one come): SDL's own way of waiting
// for events keeps a core busy (4.5 %, measured with tools/gamepad_probe), reading costs nothing.

#include "hurbex/core/ports/IGamepads.h"

#include <mutex>
#include <thread>

namespace hurbex {

class SdlGamepads final : public IGamepads {
public:
    SdlGamepads() = default;
    ~SdlGamepads() override;
    SdlGamepads(const SdlGamepads&) = delete;
    SdlGamepads& operator=(const SdlGamepads&) = delete;

    void start(Listener listener) override;
    void stop() override;

private:
    std::mutex mutex_; // start() and stop() may come from different threads
    std::jthread thread_;
};

} // namespace hurbex
