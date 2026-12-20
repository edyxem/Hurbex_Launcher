#include "UiDispatcher.h"

#include <windows.h>

namespace hurbex {

UiDispatcher::UiDispatcher() : uiThreadId_(GetCurrentThreadId()) {}

void UiDispatcher::post(std::function<void()> work) {
    {
        std::scoped_lock lock(mutex_);
        queue_.push_back(std::move(work));
    }
    wake();
}

void UiDispatcher::wake() const {
    PostThreadMessageW(uiThreadId_, WM_NULL, 0, 0); // réveille la boucle en veille (power_save)
}

bool UiDispatcher::drain() {
    std::vector<std::function<void()>> work;
    {
        std::scoped_lock lock(mutex_);
        work.swap(queue_);
    }
    for (auto& w : work) {
        w();
    }
    return !work.empty();
}

} // namespace hurbex
