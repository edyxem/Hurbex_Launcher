#include "UiDispatcher.h"

#include <windows.h>

#include <utility>

namespace hurbex {

UiDispatcher::UiDispatcher() : uiThreadId_(GetCurrentThreadId()) {}

void UiDispatcher::post(std::function<void()> work) { add({std::move(work), false}); }
void UiDispatcher::postQuiet(std::function<void()> work) { add({std::move(work), true}); }

void UiDispatcher::add(Work work) {
    {
        std::scoped_lock lock(mutex_);
        queue_.push_back(std::move(work));
    }
    PostThreadMessageW(uiThreadId_, WM_NULL, 0, 0); // réveille la boucle en veille (power_save)
}

bool UiDispatcher::drain() {
    std::vector<Work> all;
    {
        std::scoped_lock lock(mutex_);
        all.swap(queue_);
    }
    bool shown = false;
    for (auto& work : all) {
        work.run();
        shown = shown || !work.quiet;
    }
    return shown;
}

} // namespace hurbex
