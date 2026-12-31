#pragma once
// View-model of the game page (ui/screens/game.rml, data model "game"):
// overview (note, collections, folder), sessions, properties, saves.
// No business logic: it reads the services and passes the actions on.
// Everything that touches the disk (folder size, save copies) goes through GameActions,
// which src/app runs on a worker thread and brings back on the UI thread.

#include "hurbex/ui/GameInfo.h"
#include "hurbex/core/Game.h"
#include "hurbex/core/SaveCopy.h"
#include "hurbex/core/ports/IStorage.h"
#include "hurbex/launch/LaunchService.h"
#include "hurbex/library/GameSettings.h"
#include "hurbex/library/LibraryService.h"
#include "hurbex/sessions/SessionService.h"
#include "hurbex/ui/Format.h"
#include "hurbex/ui/GameColor.h"
#include "hurbex/ui/Navigator.h"
#include "hurbex/ui/Translator.h"

#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Types.h>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace Rml {
class Context;
}

namespace hurbex {

// Disk work asked by the page; every callback is called on the UI thread.
struct GameActions {
    std::function<void(const std::filesystem::path&)> openFolder;
    std::function<void(const std::filesystem::path&, std::function<void(std::uint64_t)>)> folderSize;
    std::function<void(const GameId&, const std::filesystem::path&, std::function<void(bool)>)> backup;
    std::function<void(const SaveCopy&, const std::filesystem::path&, std::function<void(bool)>)> restore;
    // May this folder be the game's saves folder? No for a drive, Documents, the game's own folder…
    // (SaveService::check); `gameFolder` is the game's install folder.
    std::function<bool(const std::filesystem::path& folder, const std::filesystem::path& gameFolder)> saveFolderAllowed;
    // Does this file or folder exist? (executable not found card)
    std::function<void(const std::filesystem::path&, std::function<void(bool)>)> pathExists;
    // Scans the platforms again; the callback comes when the library is up to date.
    std::function<void(std::function<void()>)> rescan;
    // Cover shown: chosen by the player, or downloaded (UTF-8 path, empty = none).
    std::function<std::string(const GameId&)> cover;
    // Opens the "Edit the visuals" window (name, cover, banner) for this game.
    std::function<void(const GameId&)> editVisuals;
    // The game's banner (UTF-8 path, empty = none): the wide picture at the top of the page.
    std::function<std::string(const GameId&)> banner;
    // The tint of the game's cover (CoverTint.h): the colour of the glow when there is no banner.
    std::function<std::optional<Rgb>(const GameId&)> tint;
    // Description and genres found online (IGDB); empty when unknown.
    std::function<GameInfo(const GameId&)> info;
    // Asks for a program (Windows "Open" window, starting in `folder`), right after the click;
    // done(nothing) if cancelled.
    std::function<void(const std::filesystem::path& folder, std::function<void(std::optional<std::filesystem::path>)>)>
        pickProgram;
    // Asks for a folder (Windows "Choose a folder" window, starting in `folder`), right after
    // the click; done(nothing) if cancelled.
    std::function<void(const std::filesystem::path& folder, std::function<void(std::optional<std::filesystem::path>)>)>
        pickFolder;
};

// A genre tag of the game page ("PLATFORM"); its own type (see SheetGenreVM in HomeViewModel.h).
struct PageGenreVM {
    Rml::String text;
};

struct SessionRowVM {
    Rml::String date;
    Rml::String duration;
    Rml::String fps;
};

struct CollectionChipVM {
    int index = 0;
    Rml::String name;
    bool member = false;
};

struct SaveRowVM {
    Rml::String date;
    Rml::String size;
    Rml::String kind; // translated: automatic / manual
};

class GameViewModel {
public:
    GameViewModel(LibraryService& library, LaunchService& launch, SessionService& sessions, IStorage& storage,
                  GameSettings& settings, INavigator& navigator, const Translator& tr, GameActions actions);

    bool bind(Rml::Context& context);

    // Loads a game into the page (called just before the page is shown).
    void open(const GameId& id);
    // Reloads the shown game (after a session, a scan…).
    void refresh();
    // A game ended: the "Launching…" line is out of date, the play time changed.
    void gameEnded();
    // A copy of this game's saves was just made after a session: the Saves tab shows it.
    void savesCopied(const GameId& id);
    // Are there friends to hide a game from (F-AM-12)? Otherwise the choice is not offered.
    void setFriendsKnown(bool known);
    // Plays a UI sound, set by src/app; optional.
    void setSound(std::function<void(const char*)> sound) { sound_ = std::move(sound); }

private:
    void onBack(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&);
    void onPlay(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&);
    void onPlayLauncher(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&);
    void onEditVisuals(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&);
    void onChooseExe(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&);
    void onAutoExe(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&);
    void onFavorite(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&);
    void onFinished(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&);
    void readFinished();
    void onTab(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onNote(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onCollection(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onOpenFolder(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&);
    void onArguments(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onClearSaveFolder(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&);
    void onChooseSaveFolder(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&);
    void setSaveFolder(const Rml::String& folder);
    void onAdmin(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&);
    void onHidden(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&);
    void onHiddenFromFriends(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&);
    void onBackup(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&);
    void onRestore(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onKeyDown(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onRescan(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&);

    void play(bool viaLauncher);
    void saveProperties();
    [[nodiscard]] bool saveFolderAllowed() const;
    void setStatus(const std::string& key);
    [[nodiscard]] Units units() const;

    LibraryService& library_;
    LaunchService& launch_;
    SessionService& sessions_;
    IStorage& storage_;
    GameSettings& settings_;
    INavigator& navigator_;
    const Translator& tr_;
    GameActions actions_;
    std::function<void(const char*)> sound_;
    Rml::DataModelHandle model_;

    Game game_;
    GameProperties properties_;
    std::vector<SaveCopy> copies_;
    std::vector<Collection> collectionList_;

    // Bound data.
    bool hasCover_ = false; // with a cover, the picture alone (no name written on it, as on Home)
    Rml::String name_, platform_, art_, hours_, lastPlayed_, folder_, size_, note_, tab_ = "overview", status_;
    Rml::String arguments_, saveFolder_;
    int sessionCount_ = 0;
    bool friendsKnown_ = false, friendsHidden_ = false; // there are friends to hide a game from; this one is hidden from them
    bool favorite_ = false, hidden_ = false, admin_ = false, needsUpdate_ = false, hasExecutable_ = false, missing_ = false;
    int confirmRestore_ = -1; // the copy whose "Restore" was clicked once: a second click restores it
    bool customExe_ = false; // the player chose the program
    bool hasLauncher_ = false; // the game's store has a launcher (not a local folder)
    bool infoEnglish_ = false; // the description is IGDB's English one
    bool infoTranslated_ = false; // the description was translated automatically (MyMemory)
    Rml::String finished_; // "Finished on 29/12/2026", empty = not finished
    Rml::String executable_; // program launched for this game (shown in Properties)
    Rml::String glow_;      // colour gradient of the glow at the top of the page
    Rml::String banner_;    // the banner picture at the top of the page (decorator), empty = none
    Rml::String description_;          // IGDB, empty when unknown
    std::vector<PageGenreVM> genres_;  // "PLATFORM", "ADVENTURE"
    std::vector<SessionRowVM> sessionRows_;
    std::vector<CollectionChipVM> collections_;
    std::vector<SaveRowVM> saves_;
};

} // namespace hurbex
