#include "hurbex/ui/SettingsViewModel.h"

#include "hurbex/ui/GameFolders.h"
#include "hurbex/ui/SettingValues.h"

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/DataModelHandle.h>

#include <algorithm>
#include <format>

namespace hurbex {
namespace {

// Same format as LocalPlatform::kFoldersSetting: one folder per line.
constexpr const char* kFoldersKey = "local.folders";

std::string key(std::string_view k) { return std::string(k); }

} // namespace

SettingsViewModel::SettingsViewModel(IStorage& storage, LauncherStartupService* launchers, INavigator& navigator,
                                     const Translator& tr, SettingsActions actions)
    : storage_(storage), launchers_(launchers), navigator_(navigator), tr_(tr), actions_(std::move(actions)) {}

bool SettingsViewModel::bind(Rml::Context& context) {
    Rml::DataModelConstructor ctor = context.CreateDataModel("settings");
    if (!ctor) {
        return false;
    }
    if (auto l = ctor.RegisterStruct<LauncherRowVM>()) {
        l.RegisterMember("id", &LauncherRowVM::id);
        l.RegisterMember("name", &LauncherRowVM::name);
        l.RegisterMember("platform", &LauncherRowVM::platform);
        l.RegisterMember("enabled", &LauncherRowVM::enabled);
        l.RegisterMember("can_change", &LauncherRowVM::canChange);
    }
    ctor.RegisterArray<std::vector<LauncherRowVM>>();
    ctor.RegisterArray<std::vector<Rml::String>>();
    ctor.Bind("section", &section_);
    ctor.Bind("animations", &animations_);
    ctor.Bind("ui_size", &size_); // not "size": RmlUi reads ".size" as the length of a list
    ctor.Bind("language", &language_);
    ctor.Bind("language_changed", &languageChanged_);
    ctor.Bind("sounds", &sounds_);
    ctor.Bind("music", &music_);
    ctor.Bind("intro", &intro_);
    ctor.Bind("home_backdrop", &homeBackdrop_);
    ctor.Bind("volume", &volume_);
    ctor.Bind("sleep", &sleep_);
    ctor.Bind("close_launcher", &closeLauncher_);
    ctor.Bind("launch_screen", &launchScreen_);
    ctor.Bind("saves_auto", &savesAuto_);
    ctor.Bind("scan_on_start", &scanOnStart_);
    ctor.Bind("metadata_online", &metadataOnline_);
    ctor.Bind("wallpaper_selected", &wallpaperSelected_);
    ctor.Bind("update_check", &updateCheck_);
    ctor.Bind("app_version", &version_);
    if (auto row = ctor.RegisterStruct<FolderRowVM>()) {
        row.RegisterMember("path", &FolderRowVM::path);
        row.RegisterMember("games", &FolderRowVM::games);
    }
    ctor.RegisterArray<std::vector<FolderRowVM>>();
    ctor.Bind("folders", &folderRows_);
    ctor.Bind("hidden_count", &hiddenCount_);
    ctor.BindEventCallback("export_data", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
        if (!actions_.exportData) {
            return;
        }
        status_ = tr_.tr("settings.export_running");
        model_.DirtyVariable("status");
        actions_.exportData([this](bool picked, bool ok, const std::string& file) {
            status_ = !picked ? std::string() : ok ? tr_.tr("settings.export_done") + " " + file : tr_.tr("settings.export_failed");
            model_.DirtyVariable("status");
        });
    });
    ctor.Bind("debug_build", &debugBuild_);
    ctor.Bind("erase_confirm", &eraseConfirm_);
    ctor.Bind("erase_copies", &eraseCopies_);
    // "Delete all my data": first a confirmation box (nothing is deleted on the first click),
    // the copies of saves kept unless the player ticks the box.
    ctor.BindEventCallback("erase_ask", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
        eraseConfirm_ = true;
        eraseCopies_ = false;
        model_.DirtyVariable("erase_confirm");
        model_.DirtyVariable("erase_copies");
    });
    ctor.BindEventCallback("erase_cancel", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
        eraseConfirm_ = false;
        model_.DirtyVariable("erase_confirm");
    });
    ctor.BindEventCallback("erase_toggle_copies", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
        eraseCopies_ = !eraseCopies_;
        model_.DirtyVariable("erase_copies");
    });
    ctor.BindEventCallback("erase_now", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
        if (!eraseConfirm_ || !actions_.eraseAllData) {
            return;
        }
        if (!actions_.eraseAllData(eraseCopies_)) {
            status_ = tr_.tr("settings.erase_failed");
            model_.DirtyVariable("status");
        }
        eraseConfirm_ = false;
        model_.DirtyVariable("erase_confirm");
    });
    ctor.BindEventCallback("show_hidden", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
        if (actions_.showHiddenGames) {
            actions_.showHiddenGames();
        }
    });
    ctor.Bind("platforms", &platforms_);
    ctor.Bind("status", &status_);
    ctor.Bind("launchers", &launcherRows_);
    ctor.BindEventCallback("set_section", &SettingsViewModel::onSection, this);
    ctor.BindEventCallback("set_animations", &SettingsViewModel::onAnimations, this);
    ctor.BindEventCallback("set_size", &SettingsViewModel::onSize, this);
    ctor.BindEventCallback("toggle", &SettingsViewModel::onSwitch, this);
    ctor.BindEventCallback("volume_changed", &SettingsViewModel::onVolume, this);
    ctor.BindEventCallback("set_language", &SettingsViewModel::onLanguage, this);
    ctor.BindEventCallback("add_folder", &SettingsViewModel::onAddFolder, this);
    ctor.BindEventCallback("remove_folder", &SettingsViewModel::onRemoveFolder, this);
    ctor.BindEventCallback("rescan", &SettingsViewModel::onRescan, this);
    ctor.BindEventCallback("toggle_launcher", &SettingsViewModel::onLauncher, this);
    ctor.BindEventCallback("go", &SettingsViewModel::onGo, this);
    ctor.BindEventCallback("choose_wallpaper", &SettingsViewModel::onChooseWallpaper, this);
    ctor.BindEventCallback("reset_wallpaper", &SettingsViewModel::onResetWallpaper, this);
    model_ = ctor.GetModelHandle();
    return true;
}

void SettingsViewModel::refresh() {
    using namespace settings;
    animations_ = toString(parseAnimationLevel(storage_.setting(key(kAnimations)).value_or("full")));
    size_ = toString(parseInterfaceSize(storage_.setting(key(kInterfaceSizeSettingKey)).value_or("")));
    sounds_ = readSwitch(storage_.setting(key(kSounds)), true);
    music_ = readSwitch(storage_.setting(key(kMusic)), kMusicOnByDefault);
    intro_ = readSwitch(storage_.setting(key(kIntro)), true);
    volume_ = readVolume(storage_.setting(key(kVolume)));
    language_ = readLanguage(storage_.setting(key(kLanguage)), tr_.tr("app.locale"));
    sleep_ = readSwitch(storage_.setting(key(kSleep)), true);
    closeLauncher_ = readSwitch(storage_.setting(key(kCloseLauncher)), true);
    launchScreen_ = readSwitch(storage_.setting(key(kLaunchScreen)), true);
    savesAuto_ = readSwitch(storage_.setting(key(kSavesAuto)), true);
    scanOnStart_ = readSwitch(storage_.setting(key(kScanOnStart)), true);
    metadataOnline_ = readSwitch(storage_.setting(key(kMetadataOnline)), true);
    wallpaperSelected_ = validWallpaperId(storage_.setting(key(kHomeWallpaper)).value_or(""));
    homeBackdrop_ = readSwitch(storage_.setting(key(kHomeBackdrop)), !wallpaperSelected_);
    updateCheck_ = readSwitch(storage_.setting(key(kUpdateCheck)), true);

    folders_ = readFolders(storage_.setting(kFoldersKey).value_or(""));

    updateFolderRows();
    hiddenCount_ = actions_.hiddenGames ? actions_.hiddenGames() : 0;
    platforms_ = tr_.tr("settings.platforms_searching");
    if (actions_.detectPlatforms) {
        actions_.detectPlatforms([this](std::vector<std::string> names, int games) {
            std::string list;
            for (const auto& n : names) {
                list += (list.empty() ? "" : ", ") + tr_.tr("platform." + n);
            }
            platforms_ = names.empty() ? tr_.tr("settings.platforms_none")
                                       : std::format("{} · {} {} · {} {}", list, names.size(),
                                                     tr_.tr("settings.detected"), games, tr_.tr("settings.games"));
            model_.DirtyVariable("platforms");
        });
    }
    loadLaunchers();
    if (model_) {
        model_.DirtyAllVariables();
    }
}

void SettingsViewModel::loadLaunchers() {
    launcherRows_.clear();
    if (launchers_ == nullptr) {
        return;
    }
    for (const auto& l : launchers_->launchers()) { // read only: nothing is changed here
        launcherRows_.push_back({l.entry.id, l.entry.name, tr_.tr("platform." + std::string(toKey(l.platform))),
                                 l.entry.enabled, l.entry.canChange});
    }
}

void SettingsViewModel::showSection(const Rml::String& name) {
    section_ = name;
    model_.DirtyVariable("section");
}

void SettingsViewModel::onSection(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    section_ = args.empty() ? Rml::String("library") : args[0].Get<Rml::String>();
    model_.DirtyVariable("section");
}

void SettingsViewModel::onAnimations(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    const auto level = parseAnimationLevel(args.empty() ? "full" : args[0].Get<Rml::String>());
    animations_ = toString(level);
    storage_.setSetting(key(settings::kAnimations), animations_);
    if (actions_.applyAnimations) {
        actions_.applyAnimations(level);
    }
    model_.DirtyVariable("animations");
}

void SettingsViewModel::onSize(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    const auto size = parseInterfaceSize(args.empty() ? "auto" : args[0].Get<Rml::String>());
    size_ = toString(size);
    storage_.setSetting(key(kInterfaceSizeSettingKey), size_);
    if (actions_.applyInterfaceSize) {
        actions_.applyInterfaceSize(size);
    }
    model_.DirtyVariable("ui_size");
}

void SettingsViewModel::onSwitch(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    using namespace settings;
    const auto name = args.empty() ? Rml::String() : args[0].Get<Rml::String>();
    const auto flip = [&](bool& value, std::string_view settingKey) {
        value = !value;
        storage_.setSetting(key(settingKey), writeSwitch(value));
    };
    if (name == "sounds") {
        flip(sounds_, kSounds);
        if (actions_.applySounds) {
            actions_.applySounds(sounds_, volume_);
        }
    } else if (name == "intro") {
        flip(intro_, kIntro); // read at the next start
    } else if (name == "music") {
        flip(music_, kMusic);
        if (actions_.applyMusic) {
            actions_.applyMusic(music_);
        }
    } else if (name == "home_backdrop") {
        flip(homeBackdrop_, kHomeBackdrop);
        if (actions_.applyHomeBackdrop) {
            actions_.applyHomeBackdrop(homeBackdrop_);
        }
    } else if (name == "sleep") {
        flip(sleep_, kSleep);
        if (actions_.applySleep) {
            actions_.applySleep(sleep_);
        }
    } else if (name == "launch_screen") {
        flip(launchScreen_, kLaunchScreen); // read at each launch by src/app
    } else if (name == "close_launcher") {
        flip(closeLauncher_, kCloseLauncher);
        if (actions_.applyCloseLauncher) {
            actions_.applyCloseLauncher(closeLauncher_);
        }
    } else if (name == "saves_auto") {
        flip(savesAuto_, kSavesAuto);
    } else if (name == "scan_on_start") {
        flip(scanOnStart_, kScanOnStart);
    } else if (name == "metadata_online") {
        flip(metadataOnline_, kMetadataOnline);
    } else if (name == "update_check") {
        flip(updateCheck_, kUpdateCheck); // read by UpdateService at the next start
    } else {
        return;
    }
    model_.DirtyAllVariables();
}

void SettingsViewModel::onVolume(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    volume_ = settings::readVolume(args.empty() ? std::nullopt : std::optional<std::string>(args[0].Get<Rml::String>()));
    storage_.setSetting(key(settings::kVolume), std::to_string(volume_));
    if (actions_.applySounds) {
        actions_.applySounds(sounds_, volume_);
    }
}

void SettingsViewModel::onLanguage(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    const auto lang = settings::readLanguage(
        args.empty() ? std::nullopt : std::optional<std::string>(args[0].Get<Rml::String>()), language_);
    if (lang == language_) {
        return;
    }
    language_ = lang;
    storage_.setSetting(key(settings::kLanguage), language_);
    languageChanged_ = true; // every text is translated when the screens load: needs a restart
    model_.DirtyVariable("language");
    model_.DirtyVariable("language_changed");
}

void SettingsViewModel::libraryChanged() {
    updateFolderRows();
    hiddenCount_ = actions_.hiddenGames ? actions_.hiddenGames() : 0;
    if (model_) {
        model_.DirtyVariable("folders");
        model_.DirtyVariable("hidden_count");
    }
}

void SettingsViewModel::updateFolderRows() {
    folderRows_.clear();
    for (const auto& f : folders_) {
        const int games = actions_.gamesInFolder ? actions_.gamesInFolder(f) : 0;
        folderRows_.push_back(FolderRowVM{f, std::format("{} {}", games, tr_.tr(games == 1 ? "settings.folder_game" : "settings.folder_games"))});
    }
}

void SettingsViewModel::saveFolders() {
    storage_.setSetting(kFoldersKey, writeFolders(folders_));
    if (actions_.applyFolders) {
        actions_.applyFolders(folders_);
    }
    updateFolderRows(); // a new folder shows 0 games until its scan is done
    model_.DirtyVariable("folders");
}

// "Add a folder": the Windows "Choose a folder" window opens; the player may choose several
// folders at once (Ctrl+click), and come back for more.
void SettingsViewModel::onAddFolder(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    if (!actions_.pickFolders) {
        return;
    }
    actions_.pickFolders(true, [this](std::vector<std::string> chosen) {
        if (addFolders(folders_, chosen) > 0) {
            saveFolders();
        }
    });
}

void SettingsViewModel::onRemoveFolder(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    const int i = args.empty() ? -1 : args[0].Get<int>(-1);
    if (i < 0 || i >= static_cast<int>(folders_.size())) {
        return;
    }
    folders_.erase(folders_.begin() + i);
    saveFolders();
}

void SettingsViewModel::onRescan(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    if (actions_.rescan) {
        actions_.rescan();
    }
    status_ = tr_.tr("settings.scanning");
    model_.DirtyVariable("status");
}

void SettingsViewModel::onLauncher(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    const int i = args.empty() ? -1 : args[0].Get<int>(-1);
    if (launchers_ == nullptr || i < 0 || i >= static_cast<int>(launcherRows_.size())) {
        return;
    }
    // The player clicked this switch: the only moment Hurbex changes a start-up entry.
    const auto& row = launcherRows_[static_cast<std::size_t>(i)];
    const bool ok = row.enabled ? launchers_->disable(row.id) : launchers_->restore(row.id);
    status_ = tr_.tr(ok ? "settings.launcher_done" : "settings.launcher_failed");
    loadLaunchers();
    model_.DirtyAllVariables();
}

void SettingsViewModel::onGo(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    if (const auto screen = screenFromKey(args.empty() ? "" : args[0].Get<Rml::String>())) {
        navigator_.show(*screen);
    }
}

void SettingsViewModel::onChooseWallpaper(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    if (!actions_.chooseHomeWallpaper) {
        return;
    }
    status_ = tr_.tr("settings.wallpaper_working");
    model_.DirtyVariable("status");
    actions_.chooseHomeWallpaper([this](bool picked, bool ok, std::string id) {
        if (!picked) {
            status_.clear();
            model_.DirtyVariable("status");
            return;
        }
        if (!ok || !settings::validWallpaperId(id)) {
            status_ = tr_.tr("settings.wallpaper_failed");
            model_.DirtyVariable("status");
            return;
        }

        const std::string previous = storage_.setting(key(settings::kHomeWallpaper)).value_or("");
        storage_.setSetting(key(settings::kHomeWallpaper), id);
        wallpaperSelected_ = true;
        // The wallpaper just chosen must be seen: the game pictures no longer cover it (the player
        // can turn them on again).
        homeBackdrop_ = false;
        storage_.setSetting(key(settings::kHomeBackdrop), settings::writeSwitch(false));
        if (actions_.applyHomeBackdrop) {
            actions_.applyHomeBackdrop(false);
        }
        const auto applied = [this](bool cleaned) {
            status_ = tr_.tr(cleaned ? "settings.wallpaper_done" : "settings.wallpaper_cleanup_failed");
            model_.DirtyAllVariables();
        };
        if (actions_.applyHomeWallpaper) {
            actions_.applyHomeWallpaper(id, previous, applied);
        } else {
            applied(true);
        }
    });
}

void SettingsViewModel::onResetWallpaper(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    if (!wallpaperSelected_) {
        return;
    }
    const std::string previous = storage_.setting(key(settings::kHomeWallpaper)).value_or("");
    storage_.setSetting(key(settings::kHomeWallpaper), "");
    wallpaperSelected_ = false;
    const auto reset = [this](bool cleaned) {
        status_ = tr_.tr(cleaned ? "settings.wallpaper_reset_done" : "settings.wallpaper_cleanup_failed");
        model_.DirtyAllVariables();
    };
    if (actions_.resetHomeWallpaper) {
        actions_.resetHomeWallpaper(previous, reset);
    } else {
        reset(true);
    }
}

} // namespace hurbex
