#pragma once
// View-model of the Settings screen (ui/screens/settings.rml, data model "settings").
// Every change is saved in the local database at once, then applied through
// SettingsActions (src/app knows how: animations, sounds, folders, launchers…).

#include "hurbex/core/ports/IStorage.h"
#include "hurbex/startup/LauncherStartupService.h"
#include "hurbex/ui/AnimationLevel.h"
#include "hurbex/ui/InterfaceSize.h"
#include "hurbex/ui/Navigator.h"
#include "hurbex/ui/Translator.h"

#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Types.h>

#include <functional>
#include <string>
#include <vector>

namespace Rml {
class Context;
}

namespace hurbex {

struct SettingsActions {
    std::function<void(AnimationLevel)> applyAnimations;
    std::function<void(InterfaceSize)> applyInterfaceSize;
    std::function<void(bool on, int volume)> applySounds;
    std::function<void(bool on)> applyMusic;
    std::function<void(bool on)> applySleep;
    std::function<void(bool on)> applyCloseLauncher;
    std::function<void(const std::vector<std::string>&)> applyFolders; // UTF-8 paths
    std::function<void()> rescan;
    // Names of the stores installed on this PC and the number of games (worker thread -> UI thread).
    std::function<void(std::function<void(std::vector<std::string>, int)>)> detectPlatforms;
    // Number of games found in this local folder (UTF-8 path), and of hidden games.
    std::function<int(const std::string&)> gamesInFolder;
    std::function<int()> hiddenGames;
    // Shows the hidden games on the home screen.
    std::function<void()> showHiddenGames;
    // Exports the player's data: asks where ("Save as"), writes the files, then done(picked, ok,
    // file) on the UI thread (picked = false when the player cancelled).
    std::function<void(std::function<void(bool, bool, std::string)>)> exportData;
    // Chooses a picture, converts it for the Home background, then returns its numeric local ID.
    std::function<void(std::function<void(bool, bool, std::string)>)> chooseHomeWallpaper;
    // Applies the new wallpaper and removes the previous converted file on a worker thread.
    std::function<void(const std::string&, const std::string&, std::function<void(bool)>)> applyHomeWallpaper;
    // Restores the default background and removes the previous converted file.
    std::function<void(const std::string&, std::function<void(bool)>)> resetHomeWallpaper;
};

// A row of "Games folders": the path and how many games Hurbex found in it.
struct FolderRowVM {
    Rml::String path;
    Rml::String games; // "8 games"
};

struct LauncherRowVM {
    Rml::String id, name, platform;
    bool enabled = true;
    bool canChange = true;
};

class SettingsViewModel {
public:
    SettingsViewModel(IStorage& storage, LauncherStartupService* launchers, INavigator& navigator,
                      const Translator& tr, SettingsActions actions);

    bool bind(Rml::Context& context);
    void refresh(); // when the screen is shown
    // A scan of the library ended: the games counted in each local folder and the hidden games
    // are counted again (the screen may be open while the scan runs).
    void libraryChanged();
    // Opens the screen on this section ("library", "keys"…), e.g. "All shortcuts" of the home screen.
    void showSection(const Rml::String& name);
    // The version of this Hurbex ("1.0.0"), shown under the update switch.
    void setVersion(const Rml::String& version) { version_ = version; }

private:
    void onSection(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onAnimations(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onSize(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onSwitch(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onVolume(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onLanguage(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onNewFolder(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onAddFolder(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&);
    void onRemoveFolder(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onRescan(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&);
    void onLauncher(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onGo(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onChooseWallpaper(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&);
    void onResetWallpaper(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&);

    void saveFolders();
    void loadLaunchers();

    IStorage& storage_;
    LauncherStartupService* launchers_;
    INavigator& navigator_;
    const Translator& tr_;
    SettingsActions actions_;
    Rml::DataModelHandle model_;

    Rml::String section_ = "library", animations_ = "full", size_ = "auto", language_ = "fr", newFolder_, platforms_, status_;
    bool launchScreen_ = true;
    bool sounds_ = true, music_ = false, sleep_ = true, closeLauncher_ = true, savesAuto_ = true, scanOnStart_ = true,
         metadataOnline_ = true, updateCheck_ = true, languageChanged_ = false, wallpaperSelected_ = false;
    Rml::String version_;
    int volume_ = 50;
    std::vector<Rml::String> folders_;
    std::vector<FolderRowVM> folderRows_; // the same folders, for the screen
    int hiddenCount_ = 0;
    void updateFolderRows();
    std::vector<LauncherRowVM> launcherRows_;
};

} // namespace hurbex
