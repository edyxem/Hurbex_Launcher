#pragma once
// One worker thread for the slow jobs the screens ask for (folder size, save copies…).
// The UI thread never waits: run(work, done) puts the job in a queue, the worker runs
// `work`, then `done` is posted back to the UI thread through UiDispatcher.
// The thread sleeps (0 % CPU) while the queue is empty.

#include "UiDispatcher.h"

#include <condition_variable>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <utility>

namespace hurbex {

class BackgroundQueue {
public:
    explicit BackgroundQueue(UiDispatcher& dispatcher);
    ~BackgroundQueue();
    BackgroundQueue(const BackgroundQueue&) = delete;
    BackgroundQueue& operator=(const BackgroundQueue&) = delete;

    // `work` runs on the worker thread; `done` (optional) runs afterwards on the UI thread.
    void run(std::function<void()> work, std::function<void()> done = {});

    // The same for a job that gives an answer: `done(answer)` runs on the UI thread. A job that
    // fails (a disk or database error) answers `otherwise`.
    template <typename Answer>
    void ask(std::function<Answer()> work, std::function<void(Answer)> done, Answer otherwise = {}) {
        auto answer = std::make_shared<Answer>(std::move(otherwise));
        run([work = std::move(work), answer] { *answer = work(); },
            [done = std::move(done), answer] { done(std::move(*answer)); });
    }

    // Hurbex closes: waits for the job in progress, drops the others. Called before anything the
    // jobs use goes away (the destructor does it too, but it may come after them).
    void stop();

private:
    UiDispatcher& dispatcher_;
    std::mutex mutex_;
    std::condition_variable_any wake_;
    std::deque<std::pair<std::function<void()>, std::function<void()>>> jobs_;
    std::jthread thread_; // last: stopped and joined first
};

} // namespace hurbex
