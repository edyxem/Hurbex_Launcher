#include "hurbex/ui/GameViewModel.h"

#include "hurbex/core/PlayNews.h"
#include "hurbex/core/Utf8Path.h"
#include "hurbex/ui/FriendsFormat.h" // fillIn
#include "hurbex/ui/GameColor.h"
#include "hurbex/ui/GameKeys.h"
#include "hurbex/ui/Trouble.h"

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/Event.h>
#include <RmlUi/Core/Input.h>

#include <algorithm>
#include <format>

namespace hurbex {
namespace {

Rml::String argText(const Rml::VariantList& args) { return args.empty() ? Rml::String() : args[0].Get<Rml::String>(); }

} // namespace

GameViewModel::GameViewModel(LibraryService& library, LaunchService& launch, SessionService& sessions,
                             IStorage& storage, GameSettings& settings, INavigator& navigator, const Translator& tr,
                             GameActions actions)
    : library_(library), launch_(launch), sessions_(sessions), storage_(storage), settings_(settings),
      navigator_(navigator), tr_(tr), actions_(std::move(actions)) {}

bool GameViewModel::bind(Rml::Context& context) {
    Rml::DataModelConstructor ctor = context.CreateDataModel("game");
    if (!ctor) {
        return false;
    }
    if (auto row = ctor.RegisterStruct<SessionRowVM>()) {
        row.RegisterMember("date", &SessionRowVM::date);
        row.RegisterMember("duration", &SessionRowVM::duration);
        row.RegisterMember("fps", &SessionRowVM::fps);
    }
    ctor.RegisterArray<std::vector<SessionRowVM>>();
    if (auto chip = ctor.RegisterStruct<CollectionChipVM>()) {
        chip.RegisterMember("index", &CollectionChipVM::index);
        chip.RegisterMember("name", &CollectionChipVM::name);
        chip.RegisterMember("member", &CollectionChipVM::member);
    }
    ctor.RegisterArray<std::vector<CollectionChipVM>>();
    if (auto save = ctor.RegisterStruct<SaveRowVM>()) {
        save.RegisterMember("date", &SaveRowVM::date);
        save.RegisterMember("size", &SaveRowVM::size);
        save.RegisterMember("kind", &SaveRowVM::kind);
    }
    ctor.RegisterArray<std::vector<SaveRowVM>>();

    ctor.Bind("name", &name_);
    ctor.Bind("platform", &platform_);
    ctor.Bind("art", &art_);
    ctor.Bind("has_cover", &hasCover_);
    ctor.Bind("glow", &glow_);
    ctor.Bind("banner", &banner_);
    ctor.Bind("has_launcher", &hasLauncher_);
    ctor.Bind("info_english", &infoEnglish_);
    ctor.Bind("info_translated", &infoTranslated_);
    if (auto genre = ctor.RegisterStruct<PageGenreVM>()) {
        genre.RegisterMember("text", &PageGenreVM::text);
    }
    ctor.RegisterArray<std::vector<PageGenreVM>>();
    ctor.Bind("description", &description_);
    ctor.Bind("genres", &genres_);
    ctor.Bind("executable", &executable_);
    ctor.Bind("custom_exe", &customExe_);
    ctor.BindEventCallback("choose_exe", &GameViewModel::onChooseExe, this);
    ctor.BindEventCallback("auto_exe", &GameViewModel::onAutoExe, this);
    ctor.BindEventCallback("edit_visuals", &GameViewModel::onEditVisuals, this);
    ctor.Bind("hours", &hours_);
    ctor.Bind("session_count", &sessionCount_);
    ctor.Bind("last_played", &lastPlayed_);
    ctor.Bind("folder", &folder_);
    ctor.Bind("folder_size", &size_);
    ctor.Bind("note", &note_);
    ctor.Bind("tab", &tab_);
    ctor.Bind("status", &status_);
    ctor.Bind("favorite", &favorite_);
    ctor.Bind("finished", &finished_);
    ctor.Bind("hidden", &hidden_);
    ctor.Bind("friends_known", &friendsKnown_);
    ctor.Bind("friends_hidden", &friendsHidden_);
    ctor.Bind("needs_update", &needsUpdate_);
    ctor.Bind("has_executable", &hasExecutable_);
    ctor.Bind("missing", &missing_);
    ctor.Bind("arguments", &arguments_);
    ctor.Bind("save_folder", &saveFolder_);
    ctor.Bind("admin", &admin_);
    ctor.Bind("sessions", &sessionRows_);
    ctor.Bind("collections", &collections_);
    ctor.Bind("saves", &saves_);
    ctor.Bind("confirm_restore", &confirmRestore_);
    ctor.BindEventCallback("back", &GameViewModel::onBack, this);
    ctor.BindEventCallback("play", &GameViewModel::onPlay, this);
    ctor.BindEventCallback("play_launcher", &GameViewModel::onPlayLauncher, this);
    ctor.BindEventCallback("favorite", &GameViewModel::onFavorite, this);
    ctor.BindEventCallback("toggle_finished", &GameViewModel::onFinished, this);
    ctor.BindEventCallback("set_tab", &GameViewModel::onTab, this);
    ctor.BindEventCallback("note_changed", &GameViewModel::onNote, this);
    ctor.BindEventCallback("toggle_collection", &GameViewModel::onCollection, this);
    ctor.BindEventCallback("open_folder", &GameViewModel::onOpenFolder, this);
    ctor.BindEventCallback("arguments_changed", &GameViewModel::onArguments, this);
    ctor.BindEventCallback("clear_save_folder", &GameViewModel::onClearSaveFolder, this);
    ctor.BindEventCallback("choose_save_folder", &GameViewModel::onChooseSaveFolder, this);
    ctor.BindEventCallback("toggle_admin", &GameViewModel::onAdmin, this);
    ctor.BindEventCallback("toggle_hidden", &GameViewModel::onHidden, this);
    ctor.BindEventCallback("toggle_friends_hidden", &GameViewModel::onHiddenFromFriends, this);
    ctor.BindEventCallback("backup", &GameViewModel::onBackup, this);
    ctor.BindEventCallback("restore", &GameViewModel::onRestore, this);
    ctor.BindEventCallback("key_down", &GameViewModel::onKeyDown, this);
    ctor.BindEventCallback("rescan", &GameViewModel::onRescan, this);
    model_ = ctor.GetModelHandle();
    return true;
}

Units GameViewModel::units() const {
    return Units{tr_.tr("units.hour"), tr_.tr("units.minute"), tr_.tr("units.gigabyte"), tr_.tr("units.megabyte")};
}

void GameViewModel::open(const GameId& id) {
    if (const auto game = library_.find(id)) {
        game_ = *game;
    } else {
        // A hidden game is not in the normal list: look among the hidden ones.
        const auto hiddenGames = library_.games({.showHidden = true});
        const auto it = std::ranges::find(hiddenGames, id, &Game::id);
        if (it == hiddenGames.end()) {
            return;
        }
        game_ = *it;
    }
    tab_ = "overview";
    status_.clear();
    confirmRestore_ = -1;
    refresh();
}

void GameViewModel::gameEnded() {
    status_.clear();
    refresh();
}

void GameViewModel::savesCopied(const GameId& id) {
    if (id != game_.id) {
        return;
    }
    if (confirmRestore_ >= 0) {
        // "Restore" was clicked once: the rows move down by one, the second click would restore
        // another copy. Asked again.
        confirmRestore_ = -1;
        status_.clear();
    }
    refresh();
}

void GameViewModel::refresh() {
    if (game_.id.empty()) {
        return;
    }
    if (const auto fresh = library_.find(game_.id)) {
        game_ = *fresh;
    }
    const std::string locale = tr_.tr("app.locale");
    const Units u = units();

    name_ = game_.name;
    platform_ = upperTag(tr_.tr("platform." + std::string(toKey(game_.platform))));
    const std::string cover = actions_.cover ? actions_.cover(game_.id) : std::string();
    art_ = cardDecorator(game_.id, cover);
    hasCover_ = !cover.empty();
    // At the top: the game's banner when it has one; otherwise a glow in the colour of its cover
    // (or of the game itself when it has no cover).
    const std::string bannerFile = actions_.banner ? actions_.banner(game_.id) : std::string();
    banner_ = bannerFile.empty() ? Rml::String() : cardDecorator(game_.id, bannerFile);
    const GameColors colours = colorsFor(game_.id, actions_.tint ? actions_.tint(game_.id) : std::nullopt);
    glow_ = std::format("linear-gradient(160deg, {} 0%, {} 100%)", toHex(colours.accent), toHex(colours.deep));
    const GameInfo info = actions_.info ? actions_.info(game_.id) : GameInfo{};
    if (game_.platform == PlatformId::Local && !game_.nameChosen && !info.name.empty()) {
        name_ = info.name; // a local folder's game: its proper name
    }
    hasLauncher_ = game_.platform != PlatformId::Local;
    infoEnglish_ = info.english;
    infoTranslated_ = info.translated;
    description_ = info.description;
    genres_.clear();
    for (std::size_t i = 0; i < info.genres.size() && i < 3; ++i) {
        genres_.push_back(PageGenreVM{upperTag(info.genres[i])});
    }
    favorite_ = game_.favorite;
    readFinished();
    hidden_ = game_.hidden;
    friendsHidden_ = library_.isHiddenFromFriends(game_.id);
    needsUpdate_ = game_.needsUpdate;
    hasExecutable_ = !game_.executable.empty();
    folder_ = pathToUtf8(game_.installDir);

    // Sessions, newest first.
    auto list = storage_.sessionsFor(game_.id);
    std::ranges::sort(list, [](const Session& a, const Session& b) { return a.start > b.start; });
    sessionRows_.clear();
    for (const auto& s : list) {
        sessionRows_.push_back(SessionRowVM{formatDateTime(s.start, locale), formatDuration(s.duration(), u),
                                            s.averageFps ? std::format("{:.0f}", *s.averageFps) : Rml::String("-")});
    }
    sessionCount_ = static_cast<int>(list.size());
    hours_ = formatHours(sessions_.totalPlaytime(game_.id));
    if (const auto last = sessions_.lastSession(game_.id)) {
        const int days = daysBetween(last->end, Clock::now());
        lastPlayed_ = days == 0 ? tr_.tr("game.today") : std::format("{} {}", days, tr_.tr("game.days_ago"));
    } else {
        lastPlayed_ = tr_.tr("game.never");
    }

    note_ = storage_.note(game_.id);

    collectionList_ = storage_.collections();
    collections_.clear();
    for (std::size_t i = 0; i < collectionList_.size(); ++i) {
        const auto members = storage_.gamesInCollection(collectionList_[i].id);
        collections_.push_back(CollectionChipVM{static_cast<int>(i), collectionList_[i].name,
                                                std::ranges::find(members, game_.id) != members.end()});
    }

    properties_ = settings_.load(game_.id);
    arguments_ = properties_.arguments;
    saveFolder_ = pathToUtf8(properties_.saveFolder);
    admin_ = properties_.runAsAdministrator;
    customExe_ = !properties_.executable.empty();
    const auto exe = customExe_ ? properties_.executable : game_.executable;
    executable_ = exe.empty() ? tr_.tr("game.exe_by_platform") : pathToUtf8(exe);

    copies_ = storage_.saveCopiesFor(game_.id);
    saves_.clear();
    for (const auto& c : copies_) {
        saves_.push_back(SaveRowVM{formatDateTime(c.createdAt, locale), formatSize(c.sizeBytes, locale, u),
                                   tr_.tr(c.automatic ? "game.saves_auto" : "game.saves_manual")});
    }

    // Executable (or folder) gone: checked on a worker thread, the card appears if it is missing.
    missing_ = false;
    Game checked = game_;
    if (customExe_) {
        checked.executable = properties_.executable; // the chosen program is the one that must exist
    }
    if (const auto path = pathToCheck(checked); actions_.pathExists && !path.empty()) {
        const GameId shown = game_.id;
        actions_.pathExists(path, [this, shown](bool exists) {
            if (shown == game_.id && missing_ == exists) {
                missing_ = !exists;
                model_.DirtyVariable("missing");
            }
        });
    }

    // Size of the folder: computed on a worker thread, shown when known.
    size_ = tr_.tr("game.size_computing");
    if (actions_.folderSize && !game_.installDir.empty()) {
        const GameId shown = game_.id;
        actions_.folderSize(game_.installDir, [this, shown, locale, u](std::uint64_t bytes) {
            if (shown == game_.id) {
                size_ = formatSize(bytes, locale, u);
                model_.DirtyVariable("folder_size");
            }
        });
    } else {
        size_ = "-";
    }
    if (model_) {
        model_.DirtyAllVariables();
    }
}

namespace {
void play(const std::function<void(const char*)>& sound, const char* name) {
    if (sound) {
        sound(name);
    }
}
} // namespace

void GameViewModel::onEditVisuals(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    if (actions_.editVisuals) {
        hurbex::play(sound_, "ui/open.ogg");
        actions_.editVisuals(game_.id); // the "Edit the visuals" window (VisualsViewModel)
    }
}

void GameViewModel::onChooseExe(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    if (!actions_.pickProgram) {
        return;
    }
    const auto start = !properties_.executable.empty() ? properties_.executable.parent_path()
                       : !game_.executable.empty()  ? game_.executable.parent_path()
                                                    : game_.installDir;
    const GameId id = game_.id;
    actions_.pickProgram(start, [this, id](std::optional<std::filesystem::path> chosen) {
        if (!chosen || id != game_.id) {
            return; // cancelled, or another game is shown now
        }
        properties_.executable = *chosen;
        saveProperties();
        hurbex::play(sound_, "ui/saved.wav");
        setStatus("game.exe_changed");
        refresh();
    });
}

void GameViewModel::onAutoExe(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    properties_.executable.clear();
    saveProperties();
    hurbex::play(sound_, "ui/switch.wav");
    refresh();
}

void GameViewModel::setStatus(const std::string& key) {
    status_ = tr_.tr(key);
    model_.DirtyVariable("status");
}

void GameViewModel::onBack(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    hurbex::play(sound_, "ui/back.ogg");
    navigator_.show(parentScreen(Screen::Game));
}

void GameViewModel::play(bool viaLauncher) {
    const auto result = launch_.play(game_, settings_.launchOptions(game_.id, viaLauncher));
    if (!result.ok) {
        hurbex::play(sound_, "ui/deny.wav");
        setStatus(result.error);
    } else {
        setStatus(result.alreadyRunning ? "home.already_running"
                  : result.openedLauncher || viaLauncher ? "home.launcher_opened"
                                                         : "home.launching");
    }
}

void GameViewModel::onPlay(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) { play(false); }
void GameViewModel::onPlayLauncher(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) { play(true); }

void GameViewModel::onFavorite(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    favorite_ = !favorite_;
    library_.setFavorite(game_.id, favorite_);
    model_.DirtyVariable("favorite");
}

// "I finished this game" / "Finished on 29/12/2026": only the player can tell.
void GameViewModel::onFinished(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    const bool finish = finished_.empty();
    setFinished(storage_, game_.id, finish ? std::optional(Clock::now()) : std::nullopt);
    hurbex::play(sound_, finish ? "ui/saved.wav" : "ui/switch.wav");
    readFinished();
    model_.DirtyVariable("finished");
}

void GameViewModel::readFinished() {
    const auto when = finishedAt(storage_, game_.id);
    finished_ = when ? fillIn(tr_.tr("game.finished_on"), {{"date", formatDateTime(*when, tr_.tr("app.locale")).substr(0, 10)}})
                     : std::string();
}

void GameViewModel::onTab(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    tab_ = argText(args);
    confirmRestore_ = -1; // a "Restore" clicked once, then another tab: asked again
    model_.DirtyVariable("confirm_restore");
    hurbex::play(sound_, "ui/tap.wav");
    model_.DirtyVariable("tab");
}

void GameViewModel::onNote(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    const auto text = argText(args);
    if (text == note_) {
        return;
    }
    note_ = text;
    storage_.setNote(game_.id, note_); // a few bytes in SQLite: instant
}

void GameViewModel::onCollection(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    const int i = args.empty() ? -1 : args[0].Get<int>(-1);
    if (i < 0 || i >= static_cast<int>(collections_.size())) {
        return;
    }
    auto& chip = collections_[static_cast<std::size_t>(i)];
    if (chip.member) {
        storage_.removeFromCollection(collectionList_[static_cast<std::size_t>(i)].id, game_.id);
    } else {
        storage_.addToCollection(collectionList_[static_cast<std::size_t>(i)].id, game_.id);
    }
    chip.member = !chip.member;
    model_.DirtyVariable("collections");
}

void GameViewModel::onOpenFolder(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    if (actions_.openFolder && !game_.installDir.empty()) {
        actions_.openFolder(game_.installDir);
    }
}

void GameViewModel::saveProperties() {
    properties_.arguments = arguments_;
    properties_.saveFolder = pathFromUtf8(saveFolder_);
    properties_.runAsAdministrator = admin_;
    settings_.save(game_.id, properties_);
}

void GameViewModel::onArguments(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    arguments_ = argText(args);
    saveProperties();
}

// "Remove": the game has no saves folder any more (its copies already made are kept).
void GameViewModel::onClearSaveFolder(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    setSaveFolder({});
    model_.DirtyVariable("save_folder");
}

// "Browse…": the Windows "Choose a folder" window, opened in the current saves folder (or the
// game's folder). The chosen folder is checked like a typed one.
void GameViewModel::onChooseSaveFolder(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    if (!actions_.pickFolder) {
        return;
    }
    const auto start = !properties_.saveFolder.empty() ? properties_.saveFolder : game_.installDir;
    const GameId id = game_.id;
    actions_.pickFolder(start, [this, id](std::optional<std::filesystem::path> chosen) {
        if (!chosen || id != game_.id) {
            return; // cancelled, or another game is shown now
        }
        setSaveFolder(pathToUtf8(*chosen));
        model_.DirtyVariable("save_folder");
    });
}

void GameViewModel::setSaveFolder(const Rml::String& folder) {
    saveFolder_ = folder;
    saveProperties();
    confirmRestore_ = -1;
    model_.DirtyVariable("confirm_restore");
    // Said at once: a whole drive or Documents is never copied nor replaced. A good folder
    // typed after it takes the warning away (it would still read as refused).
    if (!saveFolder_.empty() && !saveFolderAllowed()) {
        setStatus("game.saves_folder_refused");
    } else if (status_ == tr_.tr("game.saves_folder_refused")) {
        status_.clear();
        model_.DirtyVariable("status");
    }
}

bool GameViewModel::saveFolderAllowed() const {
    return !actions_.saveFolderAllowed || actions_.saveFolderAllowed(properties_.saveFolder, game_.installDir);
}

void GameViewModel::onAdmin(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    admin_ = !admin_;
    hurbex::play(sound_, "ui/switch.wav");
    saveProperties();
    model_.DirtyVariable("admin");
}

void GameViewModel::onHidden(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    hidden_ = !hidden_;
    hurbex::play(sound_, "ui/switch.wav");
    library_.setHidden(game_.id, hidden_);
    model_.DirtyVariable("hidden");
}

void GameViewModel::onHiddenFromFriends(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    if (hidden_) {
        return; // hidden everywhere already: this switch says so, and waits
    }
    friendsHidden_ = !friendsHidden_;
    hurbex::play(sound_, "ui/switch.wav");
    library_.setHiddenFromFriends(game_.id, friendsHidden_);
    model_.DirtyVariable("friends_hidden");
}

void GameViewModel::setFriendsKnown(bool known) {
    if (known != friendsKnown_) {
        friendsKnown_ = known;
        if (model_) {
            model_.DirtyVariable("friends_known");
        }
    }
}

void GameViewModel::onBackup(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    if (properties_.saveFolder.empty() || !actions_.backup) {
        setStatus("game.saves_no_folder");
        return;
    }
    if (!saveFolderAllowed()) {
        setStatus("game.saves_folder_refused");
        return;
    }
    confirmRestore_ = -1;
    model_.DirtyVariable("confirm_restore");
    setStatus("game.saves_working");
    const GameId id = game_.id;
    actions_.backup(id, properties_.saveFolder, [this, id](bool ok) {
        if (id == game_.id) {
            refresh();
            hurbex::play(sound_, ok ? "ui/saved.wav" : "ui/deny.wav");
            setStatus(ok ? "game.saves_done" : "game.saves_failed");
        }
    });
}

void GameViewModel::onRestore(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    const int i = args.empty() ? -1 : args[0].Get<int>(-1);
    if (i < 0 || i >= static_cast<int>(copies_.size()) || !actions_.restore) {
        return;
    }
    if (properties_.saveFolder.empty()) {
        setStatus("game.saves_no_folder");
        return;
    }
    if (!saveFolderAllowed()) {
        setStatus("game.saves_folder_refused");
        return;
    }
    if (launch_.isRunning(game_.id)) {
        setStatus("game.saves_in_game"); // the game would write over the restored files
        return;
    }
    // First click: say what will be replaced; the second click on the same copy restores it.
    if (confirmRestore_ != i) {
        confirmRestore_ = i;
        model_.DirtyVariable("confirm_restore");
        status_ = tr_.tr("game.saves_confirm") + " " + saveFolder_;
        model_.DirtyVariable("status");
        return;
    }
    confirmRestore_ = -1;
    model_.DirtyVariable("confirm_restore");
    setStatus("game.saves_working");
    const GameId id = game_.id;
    // SaveService makes a safety copy of the current saves first (never overwritten without one).
    actions_.restore(copies_[static_cast<std::size_t>(i)], properties_.saveFolder, [this, id](bool ok) {
        if (id == game_.id) {
            refresh();
            setStatus(ok ? "game.saves_restored" : "game.saves_failed");
        }
    });
}

void GameViewModel::onRescan(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    if (!actions_.rescan) {
        return;
    }
    setStatus("trouble.searching");
    const GameId id = game_.id;
    actions_.rescan([this, id] {
        if (id == game_.id) {
            refresh();
            setStatus("trouble.search_done");
        }
    });
}

void GameViewModel::onKeyDown(Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList& args) {
    PageKey key = PageKey::Other;
    switch (args.empty() ? Rml::Input::KI_UNKNOWN : args[0].Get<int>(Rml::Input::KI_UNKNOWN)) {
    case Rml::Input::KI_ESCAPE:
    case Rml::Input::KI_BACK: key = PageKey::Escape; break;
    case Rml::Input::KI_RETURN:
    case Rml::Input::KI_NUMPADENTER: key = PageKey::Enter; break;
    default: break;
    }
    const auto* target = event.GetTargetElement();
    switch (gameKeyAction(target != nullptr ? target->GetTagName() : std::string("body"), key)) { // GameKeys.h
    case GameKeyAction::Back: navigator_.show(parentScreen(Screen::Game)); break;
    case GameKeyAction::Play: play(false); break;
    case GameKeyAction::None: break;
    }
}

} // namespace hurbex
