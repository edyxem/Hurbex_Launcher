#pragma once
// One Hurbex at a time (F-NO-05). A second one hands what it was started with (a hurbex:// link)
// to the first, which comes to the front, then the second closes.
// How: the first one owns a window that is never visible; the second finds it by its name and
// sends it a text (Windows' message WM_COPYDATA). UI thread only.

#include <functional>
#include <string>

namespace hurbex {

class SingleInstance {
public:
    using Called = std::function<void(const std::string& text)>;

    // `trial`: one Hurbex for each trial folder (--try-folder=), besides the usual one.
    explicit SingleInstance(const std::wstring& trial = {});
    ~SingleInstance();
    SingleInstance(const SingleInstance&) = delete;
    SingleInstance& operator=(const SingleInstance&) = delete;

    [[nodiscard]] bool isFirst() const { return first_; }

    // For the first one: a second Hurbex was started, with this text (empty: none). Any program
    // of the PC can send one: the text must be checked. One that came before is given at once.
    void onCalled(Called called);
    // For the second one. False: the first did not answer.
    bool callFirst(const std::string& text) const;

private:
    struct Inbox {
        Called called;
        std::string waiting; // came before onCalled()
        bool any = false;
    };
    static long long __stdcall receive(void* window, unsigned message, unsigned long long w, long long l);

    std::wstring name_;
    void* mutex_ = nullptr;  // HANDLE
    void* window_ = nullptr; // HWND
    bool first_ = false;
    Inbox inbox_;
};

} // namespace hurbex
