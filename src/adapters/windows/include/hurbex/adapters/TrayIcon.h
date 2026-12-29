#pragma once
// Hurbex's icon near the clock, used to show a Windows notification while Hurbex is minimised
// (F-NO-04). The icon appears with the notification and stays until hide(), so a player who
// missed it still sees that something is waiting. Its menu (F-NO-03) comes later.
// UI thread only: Windows sends the clicks to the thread that made the icon.

#include <functional>
#include <string>

namespace hurbex {

class TrayIcon {
public:
    explicit TrayIcon(std::function<void()> onClick); // a click on the icon or on the notification
    ~TrayIcon();
    TrayIcon(const TrayIcon&) = delete;
    TrayIcon& operator=(const TrayIcon&) = delete;

    // Texts in UTF-8. No sound (Hurbex plays its own), and nothing during Windows' quiet hours.
    void notify(const std::string& title, const std::string& text);
    void hide();

private:
    bool show();

    std::function<void()> onClick_;
    void* window_ = nullptr; // HWND, never visible: receives the clicks
    void* small_ = nullptr;  // HICON
    void* large_ = nullptr;  // HICON
    bool visible_ = false;
};

} // namespace hurbex
