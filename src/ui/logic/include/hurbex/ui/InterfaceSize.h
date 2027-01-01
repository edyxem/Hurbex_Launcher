#pragma once
// The "interface size" setting: how big Hurbex draws its text and boxes, on top of the scale
// Windows already applies (Settings > Display > Scale). Everything grows together (text,
// buttons, margins), so nothing overflows its box.
//   Auto   : grows with the window, up to 125 %, so a big screen is not filled with small text.
//   Normal : 100 % (the size of the mockup).
//   Large  : 115 %.
//   Larger : 130 %.
// Whatever the choice, the window keeps at least the room the screens are made for
// (1180 x 700 dp, like the smallest window): a choice too big for the screen is reduced.
// Stored in the local database under the key "ui.size" ("auto", "normal", "large", "larger").

#include <string>
#include <string_view>

namespace hurbex {

enum class InterfaceSize { Auto, Normal, Large, Larger };

inline constexpr std::string_view kInterfaceSizeSettingKey = "ui.size";

// Unknown or empty text gives Auto (the default of a new installation).
[[nodiscard]] InterfaceSize parseInterfaceSize(std::string_view text);
[[nodiscard]] std::string toString(InterfaceSize size);

// The factor to multiply Windows' scale with, for a window of this size in dp (pixels divided
// by Windows' scale). Below 1 only when the window has less room than the screens need.
[[nodiscard]] float interfaceScale(InterfaceSize size, float windowWidthDp, float windowHeightDp);

} // namespace hurbex
