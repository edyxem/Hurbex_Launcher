#include "hurbex/adapters/TrayIcon.h"

#include <windows.h>
#include <shellapi.h>

#include <algorithm>
#include <utility>

namespace hurbex {
namespace {

constexpr UINT kTrayMessage = WM_APP + 1;
constexpr UINT kTrayId = 1;
constexpr const wchar_t* kClassName = L"HurbexTray";

LRESULT CALLBACK trayProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == kTrayMessage) {
        if (lParam == WM_LBUTTONUP || lParam == NIN_BALLOONUSERCLICK) {
            const auto* onClick = reinterpret_cast<const std::function<void()>*>(GetWindowLongPtrW(window, GWLP_USERDATA));
            if (onClick != nullptr && *onClick) {
                (*onClick)();
            }
        }
        return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

// Hurbex's icon (resource 1 of hurbex.exe, src/app/hurbex.rc.in).
HICON loadIcon(int widthMetric, int heightMetric) {
    return static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1), IMAGE_ICON,
                                         GetSystemMetrics(widthMetric), GetSystemMetrics(heightMetric), 0));
}

NOTIFYICONDATAW iconData(void* window) {
    NOTIFYICONDATAW data{};
    data.cbSize = sizeof(data);
    data.hWnd = static_cast<HWND>(window);
    data.uID = kTrayId;
    return data;
}

// Copies a UTF-8 text in a field of Windows' structure, cut if it is too long.
template <std::size_t N>
void copyText(wchar_t (&field)[N], const std::string& text) {
    const int size = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring wide(static_cast<std::size_t>(std::max(size, 0)), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), wide.data(), size);
    lstrcpynW(field, wide.c_str(), static_cast<int>(N));
}

} // namespace

TrayIcon::TrayIcon(std::function<void()> onClick) : onClick_(std::move(onClick)) {}

TrayIcon::~TrayIcon() {
    hide();
    if (window_ != nullptr) {
        DestroyWindow(static_cast<HWND>(window_));
    }
    for (void* icon : {small_, large_}) {
        if (icon != nullptr) {
            DestroyIcon(static_cast<HICON>(icon));
        }
    }
}

bool TrayIcon::show() {
    if (visible_) {
        return true;
    }
    if (window_ == nullptr) { // made at the first notification only
        WNDCLASSW type{};
        type.lpfnWndProc = &trayProcedure;
        type.hInstance = GetModuleHandleW(nullptr);
        type.lpszClassName = kClassName;
        RegisterClassW(&type);
        window_ = CreateWindowExW(0, kClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, type.hInstance, nullptr);
        if (window_ == nullptr) {
            return false;
        }
        SetWindowLongPtrW(static_cast<HWND>(window_), GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&onClick_));
        small_ = loadIcon(SM_CXSMICON, SM_CYSMICON);
        large_ = loadIcon(SM_CXICON, SM_CYICON);
    }
    NOTIFYICONDATAW data = iconData(window_);
    data.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    data.uCallbackMessage = kTrayMessage;
    data.hIcon = small_ != nullptr ? static_cast<HICON>(small_) : LoadIconW(nullptr, IDI_APPLICATION);
    lstrcpynW(data.szTip, L"Hurbex", ARRAYSIZE(data.szTip));
    visible_ = Shell_NotifyIconW(NIM_ADD, &data) != FALSE;
    if (visible_) {
        data.uVersion = NOTIFYICON_VERSION; // the clicks on the notification are then sent too
        Shell_NotifyIconW(NIM_SETVERSION, &data);
    }
    return visible_;
}

void TrayIcon::notify(const std::string& title, const std::string& text) {
    if (!show()) {
        return;
    }
    NOTIFYICONDATAW data = iconData(window_);
    data.uFlags = NIF_INFO;
    copyText(data.szInfoTitle, title);
    copyText(data.szInfo, text);
    data.dwInfoFlags = NIIF_NOSOUND | NIIF_RESPECT_QUIET_TIME;
    if (large_ != nullptr) {
        data.dwInfoFlags |= NIIF_USER | NIIF_LARGE_ICON;
        data.hBalloonIcon = static_cast<HICON>(large_);
    }
    Shell_NotifyIconW(NIM_MODIFY, &data);
}

void TrayIcon::hide() {
    if (!visible_) {
        return;
    }
    NOTIFYICONDATAW data = iconData(window_);
    Shell_NotifyIconW(NIM_DELETE, &data);
    visible_ = false;
}

} // namespace hurbex
