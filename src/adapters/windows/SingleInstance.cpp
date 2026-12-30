#include "hurbex/adapters/SingleInstance.h"

#include <windows.h>

#include <utility>

namespace hurbex {
namespace {

constexpr const wchar_t* kClassName = L"HurbexInbox";
constexpr ULONG_PTR kLink = 0x48555242; // "HURB": our messages, not those of another program
constexpr DWORD kLongest = 1000;        // bytes: a link is much shorter
constexpr UINT kPatienceMs = 5000;      // the first Hurbex may still be starting

} // namespace

SingleInstance::SingleInstance(const std::wstring& trial) : name_(L"Local\\Hurbex.SingleInstance" + trial) {
    mutex_ = CreateMutexW(nullptr, TRUE, name_.c_str());
    first_ = mutex_ != nullptr && GetLastError() != ERROR_ALREADY_EXISTS;
    if (!first_) {
        return;
    }
    WNDCLASSW type{};
    type.lpfnWndProc = reinterpret_cast<WNDPROC>(&SingleInstance::receive);
    type.hInstance = GetModuleHandleW(nullptr);
    type.lpszClassName = kClassName;
    RegisterClassW(&type);
    const HWND window = CreateWindowExW(0, kClassName, name_.c_str(), 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, type.hInstance, nullptr);
    if (window != nullptr) {
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&inbox_));
    }
    window_ = window;
}

SingleInstance::~SingleInstance() {
    if (window_ != nullptr) {
        DestroyWindow(static_cast<HWND>(window_));
    }
    if (mutex_ != nullptr) {
        CloseHandle(static_cast<HANDLE>(mutex_));
    }
}

long long __stdcall SingleInstance::receive(void* window, unsigned message, unsigned long long w, long long l) {
    const auto hwnd = static_cast<HWND>(window);
    if (message != WM_COPYDATA) {
        return DefWindowProcW(hwnd, message, w, l);
    }
    auto* inbox = reinterpret_cast<Inbox*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    const auto* data = reinterpret_cast<const COPYDATASTRUCT*>(l);
    if (inbox == nullptr || data == nullptr || data->dwData != kLink || data->cbData > kLongest) {
        return FALSE;
    }
    const std::string text(static_cast<const char*>(data->lpData), data->lpData != nullptr ? data->cbData : 0);
    if (inbox->called) {
        inbox->called(text);
    } else {
        inbox->waiting = text;
        inbox->any = true;
    }
    return TRUE;
}

void SingleInstance::onCalled(Called called) {
    inbox_.called = std::move(called);
    if (inbox_.called && std::exchange(inbox_.any, false)) {
        inbox_.called(inbox_.waiting);
    }
}

bool SingleInstance::callFirst(const std::string& text) const {
    const HWND first = FindWindowExW(HWND_MESSAGE, nullptr, kClassName, name_.c_str());
    if (first == nullptr || text.size() > kLongest) {
        return false;
    }
    // The player has just started this one: it may give the front to the other.
    DWORD process = 0;
    GetWindowThreadProcessId(first, &process);
    AllowSetForegroundWindow(process);
    COPYDATASTRUCT data{kLink, static_cast<DWORD>(text.size()), const_cast<char*>(text.data())};
    DWORD_PTR answer = 0;
    return SendMessageTimeoutW(first, WM_COPYDATA, 0, reinterpret_cast<LPARAM>(&data), SMTO_ABORTIFHUNG, kPatienceMs, &answer) != 0 &&
           answer != 0;
}

} // namespace hurbex
