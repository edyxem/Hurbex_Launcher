#include "BackgroundQueue.h"

#include <utility>

namespace hurbex {

BackgroundQueue::BackgroundQueue(UiDispatcher& dispatcher) : dispatcher_(dispatcher) {
    thread_ = std::jthread([this](std::stop_token stop) {
        while (!stop.stop_requested()) {
            std::pair<std::function<void()>, std::function<void()>> job;
            {
                std::unique_lock lock(mutex_);
                if (!wake_.wait(lock, stop, [this] { return !jobs_.empty(); })) {
                    return; // stop requested
                }
                job = std::move(jobs_.front());
                jobs_.pop_front();
            }
            try {
                job.first();
            } catch (...) {
                // A disk or database error (SqliteStorage throws): this job fails, Hurbex goes on.
                // Its `done` still runs: it reports the failure ("It failed: nothing was overwritten").
            }
            if (job.second) {
                dispatcher_.post(std::move(job.second));
            }
        }
    });
}

BackgroundQueue::~BackgroundQueue() { stop(); }

void BackgroundQueue::stop() {
    thread_.request_stop(); // wakes the thread if it sleeps
    if (thread_.joinable()) {
        thread_.join();
    }
}

void BackgroundQueue::run(std::function<void()> work, std::function<void()> done) {
    {
        std::scoped_lock lock(mutex_);
        jobs_.emplace_back(std::move(work), std::move(done));
    }
    wake_.notify_one();
}

} // namespace hurbex
