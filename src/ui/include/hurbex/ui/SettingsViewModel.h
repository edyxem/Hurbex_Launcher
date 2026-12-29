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
    std::function<void(bool on)> applyHomeBackdrop;
    std::function<void(bool on)> applySleep;
    std::function<void(bool on)> applyOutsideGames;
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
    // Opens the technical journal (services/journal) in the player's text editor.
    std::function<void()> openJournal;
    // Asks for games folders (the Windows "Choose a folder" window, several at once when
    // `several`), right after the click; done(UTF-8 paths) on the UI thread, empty if cancelled.
    std::function<void(bool several, std::function<void(std::vector<std::string>)>)> pickFolders;
    // "Delete all my data": asks for the erase (done at the next start, DataErase.h) and closes
    // Hurbex. False if it could not be asked.
    std::function<bool(bool withSaveCopies)> eraseAllData;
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
    // Is there an Account section? (AccountViewModel; not without the social module)
    void setAccountOffered(bool offered) { accountOffered_ = offered; }
    void setFriendsOffered(bool offered) { friendsOffered_ = offered; } // the switch of their notifications
    // The version of this Hurbex ("1.0.0"), shown under the update switch.
    void setVersion(const Rml::String& version) { version_ = version; }
    // The new version of Hurbex offered in Settings > About (same states as NavViewModel::
    // setUpdateState). "Later" in the header does not hide it here.
    void setUpdateInstall(std::function<void()> install) { installUpdate_ = std::move(install); }
    void setUpdate(const Rml::String& version, const Rml::String& state);

private:
    void onSection(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onAnimations(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onSize(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onSwitch(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onVolume(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onLanguage(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onAddFolder(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&);
    void onRemoveFolder(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onRescan(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&);
    void onLauncher(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onGo(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);

    void saveFolders();
    void loadLaunchers();

    IStorage& storage_;
    LauncherStartupService* launchers_;
    INavigator& navigator_;
    const Translator& tr_;
    SettingsActions actions_;
    Rml::DataModelHandle model_;

    Rml::String section_ = "library", animations_ = "full", size_ = "auto", language_ = "fr", platforms_, status_;
    bool launchScreen_ = true;
    bool accountOffered_ = false, friendsOffered_ = false, notifyWindows_ = true, outsideGames_ = true;
    bool eraseConfirm_ = false, eraseCopies_ = false; // the confirmation box of "Delete all my data"
    // "See the welcome screen again" is a test tool: only in the debug build.
#ifdef NDEBUG
    bool debugBuild_ = false;
#else
    bool debugBuild_ = true;
#endif
    bool sounds_ = true, music_ = false, homeBackdrop_ = true, sleep_ = true, closeLauncher_ = true, savesAuto_ = true, scanOnStart_ = true,
         metadataOnline_ = true, updateCheck_ = true, languageChanged_ = false;
    Rml::String version_, updateVersion_, updateState_;
    std::function<void()> installUpdate_;
    int volume_ = 50;
    std::vector<Rml::String> folders_;
    std::vector<FolderRowVM> folderRows_; // the same folders, for the screen
    int hiddenCount_ = 0;
    void updateFolderRows();
    std::vector<LauncherRowVM> launcherRows_;
};

} // namespace hurbex
