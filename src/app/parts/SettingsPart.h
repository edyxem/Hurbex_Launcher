#pragma once
// The Settings screen with its Account section, and the Platforms screen.

#include "Shell.h"
#include "hurbex/adapters/StartupEntries.h"
#include "hurbex/startup/LauncherStartupService.h"
#include "hurbex/ui/AccountViewModel.h"
#include "hurbex/ui/InterfaceSize.h"
#include "hurbex/ui/PlatformsViewModel.h"
#include "hurbex/ui/SettingsViewModel.h"

namespace hurbex {

class GameSleepPolicy;
class OnlineServices;
class PhotosPart;

// The settings that act on the window itself, made by WinMain.
struct WindowSettings {
    std::function<void(AnimationLevel)> applyAnimations;
    std::function<void(InterfaceSize)> applyInterfaceSize;
    GameSleepPolicy& sleep;
    std::filesystem::path journalFile;
};

class SettingsPart {
    const Shell& shell_; // first: the actions below use it
    bool erase_ = false;

  public:
    SettingsPart(const Shell& shell, OnlineServices& online, PhotosPart& photos,
                 const WindowSettings& window);
    SettingsPart(const SettingsPart&) = delete;
    SettingsPart& operator=(const SettingsPart&) = delete;

    SettingsActions actions; // also used by the welcome screen

  private:
    // Launchers at Windows start-up: read here, changed only when the player clicks.
    StartupEntries startupEntries_;
    LauncherStartupService startupLaunchers_;

  public:
    SettingsViewModel page;
    AccountViewModel account;

    void openSection(const char* section); // "account", "keys"…
    // "Delete all my data" was confirmed: Hurbex closes, the data goes at the next start.
    [[nodiscard]] bool closeToErase() const { return erase_; }

  private:
    [[nodiscard]] SettingsActions settingsActions(const WindowSettings& window);
    [[nodiscard]] PlatformsActions platformsActions();
    void exportData(std::function<void(bool picked, bool ok, std::string file)> done);
    [[nodiscard]] int gamesInFolder(const std::string& folder) const;

    PlatformsViewModel platforms_;
};

} // namespace hurbex
