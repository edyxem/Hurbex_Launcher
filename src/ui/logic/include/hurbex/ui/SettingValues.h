#pragma once
// The settings of the Settings screen, as stored in the local database (text values),
// and how they are read back. Pure functions: tested.

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "hurbex/core/GamepadBinding.h"

namespace hurbex::settings {

// Keys of the settings table.
inline constexpr std::string_view kAnimations = "ui.animations";      // full / reduced / none
inline constexpr std::string_view kSounds = "ui.sounds";              // on / off
inline constexpr std::string_view kVolume = "ui.volume";              // 0-100
inline constexpr std::string_view kMusic = "ui.music";                // on / off: menu background music
// The menu music stays off until the player turns it on (Settings): no surprise sound at start.
inline constexpr bool kMusicOnByDefault = false;
inline constexpr std::string_view kLanguage = "language";             // fr / en
inline constexpr std::string_view kCloseLauncher = "launch.close_launcher"; // on / off
inline constexpr std::string_view kSleep = "game.sleep";              // on / off
inline constexpr std::string_view kLaunchScreen = "launch.screen";    // on / off: the launching screen
inline constexpr std::string_view kSavesAuto = "saves.auto";          // on / off
inline constexpr std::string_view kScanOnStart = "library.scan_on_start"; // on / off
inline constexpr std::string_view kMetadataOnline = "metadata.online";  // on / off
inline constexpr std::string_view kUpdateCheck = "update.check";       // on / off: new versions of Hurbex
inline constexpr std::string_view kWelcomeDone = "welcome.done";      // on once the welcome screen was passed
inline constexpr std::string_view kHomeWallpaper = "home.wallpaper";  // numeric ID of the local TGA
// Serialized gamepad bindings (action:type,index,direction,threshold;...). Empty = default mapping.
inline constexpr std::string_view kGamepadBindings = "gamepad.bindings";

// "on"/"off" (also "1"/"0", "true"/"false"); anything else or nothing: `fallback`.
[[nodiscard]] bool readSwitch(const std::optional<std::string>& value, bool fallback);
[[nodiscard]] std::string writeSwitch(bool on);
[[nodiscard]] bool validWallpaperId(std::string_view id);
// Volume 0-100; bad text: 50. Clamped.
[[nodiscard]] int readVolume(const std::optional<std::string>& value);
// "fr" or "en" only; anything else: `fallback`.
[[nodiscard]] std::string readLanguage(const std::optional<std::string>& value, std::string_view fallback);
// Gamepad bindings: unparsable text falls back to the default Xbox mapping.
[[nodiscard]] std::vector<hurbex::core::GamepadBinding> readGamepadBindings(
    const std::optional<std::string>& value);
[[nodiscard]] std::string writeGamepadBindings(
    const std::vector<hurbex::core::GamepadBinding>& bindings);

} // namespace hurbex::settings
