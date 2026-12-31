#pragma once
// Hurbex's own title bar (full screen only): minimise, simple window, close.

#include "Shell.h"
#include "hurbex/ui/WindowBarViewModel.h"

namespace hurbex {

// The player's last choice: full screen ("1", the default) or the simple window ("0").
inline constexpr std::string_view kFullScreenKey = "window.fullscreen";

class WindowBarPart {
  public:
    explicit WindowBarPart(const Shell& shell);
    WindowBarPart(const WindowBarPart&) = delete;
    WindowBarPart& operator=(const WindowBarPart&) = delete;

    void detach(); // before RmlUi destroys its document

  private:
    [[nodiscard]] static WindowBarActions windowActions(const Shell& shell);

    WindowBarViewModel model_;
};

} // namespace hurbex
