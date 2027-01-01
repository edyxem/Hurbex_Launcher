#include "hurbex/ui/InterfaceSize.h"

#include <algorithm>

namespace hurbex {
namespace {

// The room the screens need (same as the smallest window, RmlUi_Backend_Win32_DX11.cpp).
constexpr float kMinWidthDp = 1180.0F;
constexpr float kMinHeightDp = 700.0F;
// The window the screens were drawn for (the mockup): Auto grows from there.
constexpr float kDesignWidthDp = 1280.0F;
constexpr float kDesignHeightDp = 800.0F;
constexpr float kAutoMax = 1.25F;
// No screen is that small: the window is minimised (Windows then gives it a size of 0 x 0).
constexpr float kMinimised = 0.2F;

} // namespace

InterfaceSize parseInterfaceSize(std::string_view text) {
    if (text == "normal") {
        return InterfaceSize::Normal;
    }
    if (text == "large") {
        return InterfaceSize::Large;
    }
    if (text == "larger") {
        return InterfaceSize::Larger;
    }
    return InterfaceSize::Auto;
}

std::string toString(InterfaceSize size) {
    switch (size) {
    case InterfaceSize::Auto: return "auto";
    case InterfaceSize::Normal: return "normal";
    case InterfaceSize::Large: return "large";
    case InterfaceSize::Larger: return "larger";
    }
    return "auto";
}

float interfaceScale(InterfaceSize size, float windowWidthDp, float windowHeightDp) {
    if (windowWidthDp <= 0 || windowHeightDp <= 0) {
        return 1.0F;
    }
    float wanted = 1.0F;
    switch (size) {
    case InterfaceSize::Auto:
        wanted = std::min({windowWidthDp / kDesignWidthDp, windowHeightDp / kDesignHeightDp, kAutoMax});
        break;
    case InterfaceSize::Normal: wanted = 1.0F; break;
    case InterfaceSize::Large: wanted = 1.15F; break;
    case InterfaceSize::Larger: wanted = 1.30F; break;
    }
    // Bigger, the screens would no longer fit in the window; on a small screen with a big Windows
    // scale, even 100 % would not: everything is then drawn smaller rather than cut.
    const float fits = std::min(windowWidthDp / kMinWidthDp, windowHeightDp / kMinHeightDp);
    if (fits < kMinimised) {
        return 1.0F; // nobody sees it: no need to lay everything out again at a size of almost zero
    }
    return std::min(std::max(1.0F, wanted), fits);
}

} // namespace hurbex
