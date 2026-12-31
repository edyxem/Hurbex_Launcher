#pragma once
// The settings of the Settings screen, as stored in the local database (text values),
// and how they are read back. Pure functions: tested.

#include <optional>
#include <string>
#include <string_view>

namespace hurbex::settings {

// Keys of the settings table.
inline constexpr std::string_view kAnimations = "ui.animations";      // full / reduced / none
inline constexpr std::string_view kSounds = "ui.sounds";              // on / off
inline constexpr std::string_view kVolume = "ui.volume";              // 0-100
inline constexpr std::string_view kMusic = "ui.music";                // on / off: menu background music
// The menu music stays off until the player turns it on (Settings): no surprise sound at start.
inline constexpr bool kMusicOnByDefault = false;
// The menu music is put aside for now (2026-12-14): no switch in Settings, never played, whatever
// was saved. Its code, track and setting are kept to bring it back by turning this on.
inline constexpr bool kMenuMusicOffered = false;
inline constexpr std::string_view kHomeBackdrop = "ui.home_backdrop"; // on / off: the game's banner behind Home
inline constexpr std::string_view kHomeView = "ui.home_view";         // carousel / grid / shelf (Shelf.h, V)
inline constexpr std::string_view kHomeSheet = "ui.home_sheet";       // on / off: Home's info panel shown (I, L3)
inline constexpr std::string_view kLanguage = "language";             // fr / en
inline constexpr std::string_view kCloseLauncher = "launch.close_launcher"; // on / off
inline constexpr std::string_view kOutsideGames = "sessions.outside"; // on / off: count the games started without Hurbex
inline constexpr std::string_view kNotifyWindows = "notify.windows";   // on / off: when Hurbex is minimised
inline constexpr std::string_view kSleep = "game.sleep";              // on / off
inline constexpr std::string_view kLaunchScreen = "launch.screen";    // on / off: the launching screen
inline constexpr std::string_view kSavesAuto = "saves.auto";          // on / off
inline constexpr std::string_view kScanOnStart = "library.scan_on_start"; // on / off
inline constexpr std::string_view kMetadataOnline = "metadata.online";  // on / off
inline constexpr std::string_view kUpdateCheck = "update.check";       // on / off: new versions of Hurbex
inline constexpr std::string_view kWelcomeDone = "welcome.done";      // on once the welcome screen was passed

// "on"/"off" (also "1"/"0", "true"/"false"); anything else or nothing: `fallback`.
[[nodiscard]] bool readSwitch(const std::optional<std::string>& value, bool fallback);
[[nodiscard]] std::string writeSwitch(bool on);
// Volume 0-100; bad text: 50. Clamped.
[[nodiscard]] int readVolume(const std::optional<std::string>& value);
// "fr" or "en" only; anything else: `fallback`.
[[nodiscard]] std::string readLanguage(const std::optional<std::string>& value, std::string_view fallback);

} // namespace hurbex::settings
