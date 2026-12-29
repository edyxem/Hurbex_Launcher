#include "hurbex/adapters/ForegroundWatcher.h"

#include <windows.h>

#include <utility>

namespace hurbex {
namespace {

// Windows gives no place for our own data in this callback: kept here, UI thread only.
std::function<void(std::uint32_t)> g_onFront;

void tell(HWND window) {
    DWORD processId = 0;
    GetWindowThreadProcessId(window, &processId);
    if (processId != 0 && processId != GetCurrentProcessId() && g_onFront) {
        g_onFront(processId);
    }
}

void CALLBACK onForeground(HWINEVENTHOOK, DWORD, HWND window, LONG, LONG, DWORD, DWORD) { tell(window); }

BOOL CALLBACK onWindow(HWND window, LPARAM) {
    if (IsWindowVisible(window) != FALSE && GetWindowTextLengthW(window) > 0) {
        tell(window);
    }
    return TRUE;
}

} // namespace

ForegroundWatcher::~ForegroundWatcher() { stop(); }

void ForegroundWatcher::start(std::function<void(std::uint32_t)> onFront) {
    stop();
    g_onFront = std::move(onFront);
    hook_ = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, nullptr, &onForeground, 0, 0,
                            WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
    EnumWindows(&onWindow, 0);
}

void ForegroundWatcher::stop() {
    if (hook_ != nullptr) {
        UnhookWinEvent(static_cast<HWINEVENTHOOK>(hook_));
        hook_ = nullptr;
    }
    g_onFront = {};
}

} // namespace hurbex
