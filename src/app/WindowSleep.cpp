#include "WindowSleep.h"

#include <RmlUi/Core/Core.h>
#include <RmlUi_Backend.h>
#include <windows.h>
// psapi.h after windows.h; K32EmptyWorkingSet is in kernel32 (no extra library).
#include <psapi.h>

namespace hurbex {

void WindowSleep::sleep() {
    if (window_ == nullptr) {
        return;
    }
    ShowWindow(static_cast<HWND>(window_), SW_MINIMIZE);
    Rml::ReleaseFontResources(); // the drawn letters; before the rest: it lays the page out again
    Backend::CloseGraphics();    // pictures, and all the graphics card holds for Hurbex
    // Moves the pages Hurbex does not use to the standby list: the game gets the RAM.
    K32EmptyWorkingSet(GetCurrentProcess());
}

void WindowSleep::settle() {
    if (minimised()) {
        K32EmptyWorkingSet(GetCurrentProcess());
    }
}

void WindowSleep::wake() { bringToFront(window_); } // the graphics open again with the next frame

bool isInFront(void* /*window*/) {
    const HWND front = GetForegroundWindow();
    if (front == nullptr) {
        return false;
    }
    DWORD processId = 0;
    GetWindowThreadProcessId(front, &processId);
    return processId == GetCurrentProcessId(); // the main window or one of Hurbex's dialogs
}

void bringToFront(void* window) {
    if (window == nullptr) {
        return;
    }
    const auto hwnd = static_cast<HWND>(window);
    ShowWindow(hwnd, IsIconic(hwnd) != FALSE ? SW_RESTORE : SW_SHOW);
    if (SetForegroundWindow(hwnd) != FALSE && GetForegroundWindow() == hwnd) {
        return;
    }
    // Refused (the taskbar button blinks instead): join the input of the window in front, which
    // may give the front away, then ask again.
    const HWND front = GetForegroundWindow();
    const DWORD frontThread = front != nullptr ? GetWindowThreadProcessId(front, nullptr) : 0;
    const DWORD self = GetCurrentThreadId();
    if (frontThread != 0 && frontThread != self && AttachThreadInput(self, frontThread, TRUE) != FALSE) {
        BringWindowToTop(hwnd);
        SetForegroundWindow(hwnd);
        AttachThreadInput(self, frontThread, FALSE);
    }
}

bool WindowSleep::minimised() const { return window_ != nullptr && IsIconic(static_cast<HWND>(window_)) != FALSE; }

} // namespace hurbex
