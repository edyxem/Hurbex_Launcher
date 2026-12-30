#include "Bench.h"

#include <algorithm>
#include <cmath>
#include <condition_variable>
#include <ctime>
#include <format>
#include <fstream>
#include <mutex>
#include <numeric>

namespace hurbex {
namespace {

constexpr double kMiB = 1024.0 * 1024.0;

// Budgets of AGENTS.md ("the decisive gate" of week 2).
constexpr double kBudgetFps = 60.0;
constexpr double kBudgetRamMiB = 140.0; // 90 MiB aimed + 50 MiB margin (owner decision, 2026-11-24)
constexpr double kBudgetIdleCpuPercent = 0.1; // the Task Manager shows 0 % below this
constexpr double kBudgetFirstFrameMs = 1000.0;
constexpr double kBudgetAsleepMiB = 25.0;

double percentile(std::vector<double> values, double p) {
    if (values.empty()) {
        return 0.0;
    }
    std::ranges::sort(values);
    const auto index = static_cast<std::size_t>(std::ceil(p * static_cast<double>(values.size()))) - 1;
    return values[std::min(index, values.size() - 1)];
}

std::string fileStamp() {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
    localtime_s(&local, &now);
    return std::format("{:04}-{:02}-{:02}_{:02}{:02}{:02}", local.tm_year + 1900, local.tm_mon + 1, local.tm_mday,
                       local.tm_hour, local.tm_min, local.tm_sec);
}

// Waits `duration`, or less if Hurbex is closed in the meantime (stop requested).
bool sleepFor(std::stop_token stop, std::chrono::milliseconds duration) {
    std::mutex m;
    std::condition_variable_any cv;
    std::unique_lock lock(m);
    return !cv.wait_for(lock, stop, duration, [] { return false; }) && !stop.stop_requested();
}

} // namespace

Bench::Bench(UiDispatcher& dispatcher, Options options, Actions actions)
    : dispatcher_(dispatcher), options_(std::move(options)), actions_(std::move(actions)) {}

Bench::~Bench() = default; // std::jthread asks the timer thread to stop and waits for it

void Bench::start() {
    timer_ = std::jthread([this](std::stop_token stop) {
        dispatcher_.post([this] {
            phase_ = Phase::Moving;
            movingStart_ = SteadyClock::now();
            movingCpuStart_ = currentProcessSnapshot().cpuSeconds;
        });
        const auto steps = options_.moving / options_.stepEvery;
        for (std::int64_t i = 0; i < steps; ++i) {
            if (!sleepFor(stop, options_.stepEvery)) {
                return;
            }
            dispatcher_.post([this] {
                actions_.step();
                peakMovingWorkingSet_ = std::max(peakMovingWorkingSet_, currentProcessSnapshot().workingSetBytes);
            });
        }
        dispatcher_.post([this] {
            phase_ = Phase::Settling;
            movingEnd_ = SteadyClock::now();
            movingCpuEnd_ = currentProcessSnapshot().cpuSeconds;
        });
        if (!sleepFor(stop, options_.settle)) {
            return;
        }
        dispatcher_.post([this] { beginIdle(); });
        if (!sleepFor(stop, options_.idle)) {
            return;
        }
        dispatcher_.post([this] { beginAsleep(); });
        if (!sleepFor(stop, options_.asleep)) {
            return;
        }
        dispatcher_.post([this] { beginWaking(); });
        // Normally finished by the first frame; this is in case the window never comes back.
        if (!sleepFor(stop, std::chrono::seconds(5))) {
            return;
        }
        dispatcher_.post([this] { finish(); });
    });
}

void Bench::onFrame(bool continuing) {
    const auto now = SteadyClock::now();
    if (phase_ == Phase::Moving) {
        ++movingFrames_;
        if (continuing && hasLastFrame_) {
            frameMs_.push_back(std::chrono::duration<double, std::milli>(now - lastFrame_).count());
        }
    } else if (phase_ == Phase::IdleStarting) {
        phase_ = Phase::Idle; // this frame was caused by the bench's own "idle starts" message
    } else if (phase_ == Phase::Idle) {
        ++idleFrames_;
    } else if (phase_ == Phase::Waking) {
        wakeMs_ = std::chrono::duration<double, std::milli>(now - wakeStart_).count();
        finish();
    }
    lastFrame_ = now;
    hasLastFrame_ = true;
}

void Bench::beginIdle() {
    phase_ = Phase::IdleStarting;
    idleStart_ = SteadyClock::now();
    idleCpuStart_ = currentProcessSnapshot().cpuSeconds;
}

void Bench::beginAsleep() {
    // Measured BEFORE anything else: this function itself must not count as idle activity.
    idleEnd_ = currentProcessSnapshot();
    idleSeconds_ = std::chrono::duration<double>(SteadyClock::now() - idleStart_).count();
    phase_ = Phase::Asleep;
    actions_.sleep();
}

void Bench::beginWaking() {
    asleepEnd_ = currentProcessSnapshot();
    phase_ = Phase::Waking;
    wakeStart_ = SteadyClock::now();
    actions_.wake();
}

void Bench::finish() {
    if (phase_ == Phase::Done) {
        return;
    }
    phase_ = Phase::Done;
    const ProcessSnapshot& end = idleEnd_;
    const double idleSeconds = idleSeconds_;

    const double movingSeconds = std::chrono::duration<double>(movingEnd_ - movingStart_).count();
    const int refreshHz = screenRefreshRate();
    const double refreshMs = 1000.0 / refreshHz;
    const double fps = movingSeconds > 0 ? static_cast<double>(movingFrames_) / movingSeconds : 0.0;
    const double avgMs =
        frameMs_.empty() ? 0.0 : std::accumulate(frameMs_.begin(), frameMs_.end(), 0.0) / static_cast<double>(frameMs_.size());
    // A frame that took 2 refreshes means 1 refresh without a new image: 1 dropped frame.
    std::uint64_t dropped = 0;
    std::uint64_t slow = 0;
    for (const double ms : frameMs_) {
        const auto refreshes = static_cast<std::int64_t>(std::lround(ms / refreshMs));
        dropped += static_cast<std::uint64_t>(std::max<std::int64_t>(0, refreshes - 1));
        slow += ms > 1000.0 / kBudgetFps * 1.5 ? 1 : 0;
    }
    const double cpuPercent =
        idleSeconds > 0 ? (end.cpuSeconds - idleCpuStart_) / (idleSeconds * logicalProcessorCount()) * 100.0 : 0.0;
    const double cpuOneCorePercent = idleSeconds > 0 ? (end.cpuSeconds - idleCpuStart_) / idleSeconds * 100.0 : 0.0;
    const double workingSet = static_cast<double>(end.workingSetBytes) / kMiB;
    const double privateMiB = static_cast<double>(end.privateBytes) / kMiB;
    const double peakMoving = static_cast<double>(peakMovingWorkingSet_) / kMiB;
    const double firstFrameMs = static_cast<double>(firstFrame_.count());
    // The target is 60 fps, or the screen refresh rate if the screen is slower.
    const double targetFps = std::min(kBudgetFps, static_cast<double>(refreshHz));

#ifdef NDEBUG
    const char* build = "release";
#else
    const char* build = "debug";
#endif

    std::error_code ec;
    std::filesystem::create_directories(options_.outputDir, ec);
    resultFile_ = options_.outputDir / (fileStamp() + ".csv");
    std::ofstream out(resultFile_);
    const auto row = [&out](std::string_view metric, double value, std::string_view unit, std::string_view budget,
                            std::string_view pass) {
        out << std::format("{},{:.3f},{},{},{}\n", metric, value, unit, budget, pass);
    };
    const auto verdict = [](bool ok) { return ok ? "yes" : "NO"; };
    out << "metric,value,unit,budget,pass\n";
    out << "build," << build << ",,,\n";
    row("screen_refresh", refreshHz, "Hz", "", "");
    row("first_frame", firstFrameMs, "ms", "< 1000", verdict(firstFrameMs < kBudgetFirstFrameMs));
    row("moving_duration", movingSeconds, "s", "", "");
    row("moving_frames", static_cast<double>(movingFrames_), "frames", "", "");
    row("moving_fps", fps, "fps", ">= 60 (or screen rate)", verdict(fps >= targetFps * 0.95));
    row("frame_time_avg", avgMs, "ms", "", "");
    row("frame_time_p95", percentile(frameMs_, 0.95), "ms", "", "");
    row("frame_time_p99", percentile(frameMs_, 0.99), "ms", "", "");
    row("frame_time_max", frameMs_.empty() ? 0.0 : std::ranges::max(frameMs_), "ms", "", "");
    row("slow_frames_over_25ms", static_cast<double>(slow), "frames", "", "");
    row("dropped_frames", static_cast<double>(dropped), "frames", "", "");
    row("moving_cpu_one_core", movingSeconds > 0 ? (movingCpuEnd_ - movingCpuStart_) / movingSeconds * 100.0 : 0.0,
        "% of one core", "<= 5", verdict(movingSeconds > 0 && (movingCpuEnd_ - movingCpuStart_) / movingSeconds <= 0.05));
    row("moving_peak_working_set", peakMoving, "MiB", "", "");
    row("idle_duration", idleSeconds, "s", "", "");
    row("idle_frames", static_cast<double>(idleFrames_), "frames", "0", verdict(idleFrames_ == 0));
    row("idle_cpu", cpuPercent, "% of all cores", "0", verdict(cpuPercent < kBudgetIdleCpuPercent));
    row("idle_cpu_one_core", cpuOneCorePercent, "% of one core", "", "");
    row("idle_working_set", workingSet, "MiB", "<= 140", verdict(workingSet <= kBudgetRamMiB));
    row("idle_private_bytes", privateMiB, "MiB", "<= 140", verdict(privateMiB <= kBudgetRamMiB));
    row("peak_working_set", static_cast<double>(end.peakWorkingSetBytes) / kMiB, "MiB", "", "");
    const double asleepWorkingSet = static_cast<double>(asleepEnd_.workingSetBytes) / kMiB;
    row("asleep_working_set", asleepWorkingSet, "MiB", "<= 25", verdict(asleepWorkingSet <= kBudgetAsleepMiB));
    row("asleep_private_bytes", static_cast<double>(asleepEnd_.privateBytes) / kMiB, "MiB", "", "");
    row("asleep_cpu_one_core",
        (asleepEnd_.cpuSeconds - idleEnd_.cpuSeconds) / static_cast<double>(options_.asleep.count()) * 100.0,
        "% of one core", "", "");
    row("wake_first_frame", wakeMs_, "ms", "", "");
    out.close();
    actions_.quit();
}

} // namespace hurbex
