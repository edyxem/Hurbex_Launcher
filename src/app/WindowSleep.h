#pragma once
// The Windows side of "sleep during a game" (policy: hurbex/ui/GameSleep.h).
// sleep(): minimise the window, free the RmlUi textures and font glyphs (they are made
//          again on the next frame) and give the unused memory back to Windows.
// wake():  restore the window and bring it to the front.

namespace hurbex {

// Is one of Hurbex's windows the one in front (the controller drives Hurbex only then)?
[[nodiscard]] bool isInFront(void* window);
// Shows the window (restored if minimised) in front of the others. Windows lets a program take
// the front only right after the player used it; a controller's press does not count, so the
// input of the window in front is joined for a moment (call it on the UI thread).
void bringToFront(void* window);

class WindowSleep {
public:
    explicit WindowSleep(void* window) : window_(window) {} // HWND
    void sleep();
    void wake();
    [[nodiscard]] bool minimised() const;

private:
    void* window_;
};

} // namespace hurbex
