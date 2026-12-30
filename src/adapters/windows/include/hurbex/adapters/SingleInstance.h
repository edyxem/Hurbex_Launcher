#pragma once
// Une seule instance de Hurbex (F-NO-05). La deuxième prévient la première puis se ferme.

#include <string>

namespace hurbex {

class SingleInstance {
public:
    // `trial`: one Hurbex for each trial folder (--try-folder=), besides the usual one.
    explicit SingleInstance(const std::wstring& trial = {});
    ~SingleInstance();
    SingleInstance(const SingleInstance&) = delete;
    SingleInstance& operator=(const SingleInstance&) = delete;

    [[nodiscard]] bool isFirst() const { return first_; }

private:
    void* mutex_ = nullptr; // HANDLE
    bool first_ = false;
};

} // namespace hurbex
