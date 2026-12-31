#pragma once
// Benchmark mode: hurbex.exe --demo --bench [--bench-out=<folder>] [--bench-short] [--bench-asleep=<seconds>]
//
// Checks the "decisive gate" of week 2 (AGENTS.md budgets) on the real window:
//   1. moving phase (20 s): the carousel moves by itself, one card every 250 ms;
//      every frame time is recorded -> frames per second, slow frames, dropped frames;
//   2. a 2 s pause so that the last animation ends;
//   3. idle phase (20 s): nobody touches anything -> frames drawn (must be 0),
//      CPU used (must be 0 %), memory (working set and private bytes, <= 90 MB);
//   4. asleep (10 s), as during a game: memory again (<= 25 MB), then the time to wake up;
//   5. writes <folder>/<date>_<time>.csv and closes Hurbex.
//
// The timing runs on its own thread, which only posts work to the UI thread
// (UiDispatcher): RmlUi and the view-model are only touched by the UI thread.

#include "UiDispatcher.h"
#include "hurbex/adapters/ProcessStats.h"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <thread>
#include <vector>

namespace hurbex {

class Bench {
public:
    struct Options {
        std::filesystem::path outputDir;
        std::chrono::milliseconds stepEvery{250};
        std::chrono::seconds moving{20};
        std::chrono::seconds settle{2};
        std::chrono::seconds idle{20};
        std::chrono::seconds asleep{10};
    };

    // What the benchmark asks Hurbex to do, always on the UI thread.
    struct Actions {
        std::function<void()> step;  // moves the carousel by one card
        std::function<void()> sleep; // as when a game starts
        std::function<void()> wake;  // as when the game ends
        std::function<void()> quit;  // closes Hurbex
    };

    Bench(UiDispatcher& dispatcher, Options options, Actions actions);
    ~Bench();
    Bench(const Bench&) = delete;
    Bench& operator=(const Bench&) = delete;

    void start();

    // UI thread, after each PresentFrame. `continuing` = an animation was already running
    // before this frame (so this frame was expected one refresh after the previous one).
    void onFrame(bool continuing);

    // Time between WinMain and the first frame (budget: < 1 s).
    void setFirstFrame(std::chrono::milliseconds elapsed) { firstFrame_ = elapsed; }

    // Path of the CSV written at the end (empty before).
    [[nodiscard]] const std::filesystem::path& resultFile() const { return resultFile_; }

private:
    enum class Phase { Waiting, Moving, Settling, IdleStarting, Idle, Asleep, Waking, Done };
    using SteadyClock = std::chrono::steady_clock;

    void beginIdle();
    void beginAsleep(); // end of the idle phase
    void beginWaking(); // end of the asleep phase
    void finish();      // after the first frame shown again

    UiDispatcher& dispatcher_;
    Options options_;
    Actions actions_;

    // UI thread only.
    Phase phase_ = Phase::Waiting;
    SteadyClock::time_point lastFrame_{};
    bool hasLastFrame_ = false;
    std::vector<double> frameMs_; // intervals between two frames of the same animation
    std::uint64_t movingFrames_ = 0;
    std::uint64_t idleFrames_ = 0;
    SteadyClock::time_point movingStart_{};
    SteadyClock::time_point movingEnd_{};
    SteadyClock::time_point idleStart_{};
    ProcessSnapshot idleStartUse_;
    double idleSeconds_ = 0.0;
    ProcessSnapshot idleEnd_;
    ProcessSnapshot asleepEnd_;
    SteadyClock::time_point wakeStart_{};
    double wakeMs_ = 0.0;
    ProcessSnapshot movingStartUse_;
    ProcessSnapshot movingEndUse_;
    std::uint64_t peakMovingWorkingSet_ = 0;
    std::chrono::milliseconds firstFrame_{0};
    std::filesystem::path resultFile_;

    std::jthread timer_;
};

} // namespace hurbex
