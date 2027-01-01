#include "SettingsPart.h"

#include "OnlineServices.h"
#include "PhotosPart.h"
#include "hurbex/adapters/AppPaths.h"
#include "hurbex/core/Utf8Path.h"
#include "hurbex/export/DataErase.h"
#include "hurbex/export/DataExport.h"
#include "hurbex/ui/GameSleep.h"

#include <chrono>
#include <format>
#include <utility>
#include <vector>

namespace hurbex {
namespace {

// The account form of Settings also lists the games hidden from the friends (F-AM-12).
AccountActions withHiddenGames(AccountActions& actions, App& app) {
    actions.hiddenGames = [&app] {
        std::vector<HiddenGame> found;
        for (const auto& game : app.library->games()) {
            if (app.library->isHiddenFromFriends(game.id)) {
                found.push_back({game.id, game.name});
            }
        }
        return found;
    };
    actions.showGame = [&app](const std::string& id) { app.library->setHiddenFromFriends(id, false); };
    return actions;
}

} // namespace

SettingsPart::SettingsPart(const Shell& shell, OnlineServices& online, PhotosPart& photos,
                           const WindowSettings& window)
    : shell_(shell), actions(settingsActions(window)), startupLaunchers_(startupEntries_, *shell.app.storage),
      page(*shell.app.storage, shell.options.bench ? nullptr : &startupLaunchers_, shell.screens,
           shell.translator, actions),
      account(shell.translator, withHiddenGames(online.accountActions, shell.app)),
      platforms_(*shell.app.library, *shell.app.storage, shell.screens, shell.translator,
                 platformsActions()) {
    page.setAccountOffered(online.accountActions.offered);
    page.setFriendsOffered(online.friends != nullptr);
    page.bind(shell.context);
    account.bind(shell.context, "settings"); // in the model of the Settings screen: after it
    photos.mine.bind(shell.context, "settings");
    shell.screens.add(Screen::Settings, shell.load("settings.rml"));
    shell.screens.onScreenChanged([this](Screen s) {
        if (s == Screen::Settings) {
            page.refresh();
            account.refresh();
        }
    });
    shell.home.setOpenShortcuts([this] { openSection("keys"); }); // "All shortcuts" under the carousel

    platforms_.bind(shell.context);
    shell.screens.add(Screen::Platforms, shell.load("platforms.rml"));
    shell.screens.onScreenChanged([this](Screen s) {
        if (s == Screen::Platforms) {
            platforms_.refresh();
        }
    });
}

void SettingsPart::openSection(const char* section) {
    page.showSection(section);
    shell_.screens.show(Screen::Settings);
}

SettingsActions SettingsPart::settingsActions(const WindowSettings& window) {
    App& app = shell_.app;
    SoundPlayer& sounds = shell_.sounds;
    HomeViewModel& home = shell_.home;
    GameSleepPolicy& sleepPolicy = window.sleep;
    SettingsActions made;
    made.openJournal = [&app, journalFile = window.journalFile] {
        if (!app.system.openUri(pathToUtf8(journalFile))) { // no program for .log files on this PC
            app.system.openFolder(journalFile.parent_path());
        }
    };
    made.eraseAllData = [this](bool withSaveCopies) {
        // From the demo, only the demo goes: the real library is in the same folder.
        const auto mode = shell_.options.mode;
        const bool asked = mode == LibraryMode::Real
                               ? askErase(paths::dataDir(), withSaveCopies)
                               : askDemoErase(paths::dataDir(), App::databaseFile(mode).filename().string());
        erase_ = erase_ || asked;
        return asked;
    };
    made.applyAnimations = window.applyAnimations;
    made.applyInterfaceSize = window.applyInterfaceSize;
    made.applySounds = [&sounds](bool on, int volume) {
        sounds.setEnabled(on);
        sounds.setVolume(static_cast<float>(volume) / 100.0F);
        sounds.play("ui/switch.wav");
    };
    made.applyMusic = [&sounds, &sleepPolicy](bool on) {
        sounds.setMusicEnabled(on);
        if (on && sleepPolicy.runningGames() == 0) {
            sounds.playMusic(kMenuMusic);
        }
    };
    made.applyHomeBackdrop = [&home](bool on) { home.setBackdropEnabled(on); };
    made.applyOutsideGames = [&app](bool on) { app.setOutsideGames(on); };
    made.applySleep = [&sleepPolicy](bool on) { sleepPolicy.setEnabled(on); };
    made.applyCloseLauncher = [&app](bool on) { app.launch->setSettings({.closeLauncherAfterGame = on}); };
    made.applyFolders = [&app](const std::vector<std::string>& folders) {
        std::vector<std::filesystem::path> paths;
        for (const auto& f : folders) {
            paths.push_back(pathFromUtf8(f));
        }
        app.setLocalFolders(paths);
    };
    made.rescan = [this] { shell_.rescan(); };
    // "Add a folder" (Settings, welcome screen): Windows' "Choose a folder" window.
    made.pickFolders = [this](bool several, std::function<void(std::vector<std::string>)> done) {
        shell_.afterClick([several, done](FilePicker& picker) {
            std::vector<std::string> folders;
            for (const auto& folder : picker.pickFolders({}, several)) {
                folders.push_back(pathToUtf8(folder));
            }
            done(std::move(folders));
        });
    };
    made.detectPlatforms = [this](std::function<void(std::vector<std::string>, int)> done) {
        shell_.background.ask<std::vector<std::string>>(
            [&app = shell_.app] { return app.installedPlatforms(); },
            [&app = shell_.app, done](const std::vector<std::string>& names) {
                done(names, static_cast<int>(app.library->games({}).size()));
            });
    };
    made.gamesInFolder = [this](const std::string& folder) { return gamesInFolder(folder); };
    made.exportData = [this](std::function<void(bool, bool, std::string)> done) {
        exportData(std::move(done));
    };
    made.hiddenGames = [&app] { return static_cast<int>(app.library->games({.showHidden = true}).size()); };
    made.showHiddenGames = [this] {
        shell_.home.showFilter("hidden");
        shell_.screens.show(Screen::Home);
    };
    return made;
}

int SettingsPart::gamesInFolder(const std::string& folder) const {
    const auto root = pathFromUtf8(folder);
    int count = 0;
    for (const bool hidden : {false, true}) {
        for (const auto& g : shell_.app.library->games({.showHidden = hidden})) {
            count += g.platform == PlatformId::Local && g.installDir.parent_path() == root ? 1 : 0;
        }
    }
    return count;
}

// Export of the player's data (Settings > Library): "Save as", then the files are written on
// a worker thread (JSON + CSV with the separator of the player's spreadsheets).
void SettingsPart::exportData(std::function<void(bool picked, bool ok, std::string file)> done) {
    shell_.afterClick([this, done = std::move(done)](FilePicker& picker) {
        const auto today = std::format(
            "{:%Y-%m-%d}", std::chrono::floor<std::chrono::days>(std::chrono::system_clock::now()));
        const auto file = picker.pickSaveFile(FileKind::Export, "hurbex-export-" + today);
        if (!file) {
            done(false, false, {});
            return;
        }
        const char separator = shell_.inFrench() ? ';' : ',';
        shell_.background.ask<bool>(
            [&app = shell_.app, file, separator] {
                DataExport exporter(*app.storage);
                return DataExport::write(exporter.collect(), *file, separator);
            },
            [file, done](bool ok) { done(true, ok, pathToUtf8(*file)); });
    });
}

PlatformsActions SettingsPart::platformsActions() {
    PlatformsActions made;
    made.installed = [this](std::function<void(std::vector<PlatformId>)> done) {
        shell_.background.ask<std::vector<PlatformId>>(
            [&app = shell_.app] {
                std::vector<PlatformId> ids;
                for (const auto& p : app.platforms.all()) {
                    if (p->isInstalled()) {
                        ids.push_back(p->id());
                    }
                }
                return ids;
            },
            std::move(done));
    };
    made.rescan = [this](std::function<void()> done) { shell_.rescan(std::move(done)); };
    made.libraryChanged = [this] { shell_.home.refresh(); };
    return made;
}

} // namespace hurbex
