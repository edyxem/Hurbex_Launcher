#include "hurbex/ui/HomeViewModel.h"

#include "hurbex/ui/FriendsFormat.h"
#include "hurbex/ui/Format.h"
#include "hurbex/ui/HomeSheet.h"
#include "hurbex/ui/Shelf.h"

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/Event.h>
#include <RmlUi/Core/Input.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <format>

namespace hurbex {
namespace {

int argIndex(const Rml::VariantList& args) { return args.empty() ? -1 : args[0].Get<int>(-1); }

// The sorts in the order of the sort menu (mockup screen Main), with their key
// in home.rml and in the translation files (home.sort.<key>).
struct SortChoice {
    LibrarySort sort;
    const char* key;
};
constexpr std::array kSorts = {SortChoice{LibrarySort::LastPlayed, "recent"}, SortChoice{LibrarySort::Playtime, "time"},
                               SortChoice{LibrarySort::AToZ, "az"}, SortChoice{LibrarySort::MyLayout, "layout"}};
const char* sortKey(LibrarySort sort) {
    const auto it = std::ranges::find(kSorts, sort, &SortChoice::sort);
    return it != kSorts.end() ? it->key : "az";
}

} // namespace

HomeViewModel::HomeViewModel(LibraryService& library, LaunchService& launch, SessionService& sessions,
                             const Translator& tr)
    : library_(library), launch_(launch), sessions_(sessions), tr_(tr) {}

bool HomeViewModel::bind(Rml::Context& context) {
    Rml::DataModelConstructor ctor = context.CreateDataModel("home");
    if (!ctor) {
        return false;
    }
    if (auto card = ctor.RegisterStruct<GameCardVM>()) {
        card.RegisterMember("id", &GameCardVM::id);
        card.RegisterMember("name", &GameCardVM::name);
        card.RegisterMember("platform", &GameCardVM::platform);
        card.RegisterMember("tag", &GameCardVM::tag);
        card.RegisterMember("playtime", &GameCardVM::playtime);
        card.RegisterMember("needs_update", &GameCardVM::needsUpdate);
        card.RegisterMember("favorite", &GameCardVM::favorite);
        card.RegisterMember("has_cover", &GameCardVM::hasCover);
        card.RegisterMember("art", &GameCardVM::art);
        card.RegisterMember("reflection", &GameCardVM::reflection);
        card.RegisterMember("spine", &GameCardVM::spine);
        card.RegisterMember("short_name", &GameCardVM::shortName);
        card.RegisterMember("sub", &GameCardVM::sub);
    }
    if (auto genre = ctor.RegisterStruct<SheetGenreVM>()) {
        genre.RegisterMember("text", &SheetGenreVM::text);
    }
    ctor.RegisterArray<std::vector<SheetGenreVM>>();
    if (auto sheet = ctor.RegisterStruct<HomeSheetVM>()) {
        sheet.RegisterMember("hours", &HomeSheetVM::hours);
        sheet.RegisterMember("sessions", &HomeSheetVM::sessions);
        sheet.RegisterMember("last", &HomeSheetVM::last);
        sheet.RegisterMember("note", &HomeSheetVM::note);
        sheet.RegisterMember("fps", &HomeSheetVM::fps);
        sheet.RegisterMember("steady", &HomeSheetVM::steady);
        sheet.RegisterMember("description", &HomeSheetVM::description);
        sheet.RegisterMember("genres", &HomeSheetVM::genres);
    }
    if (auto option = ctor.RegisterStruct<SortOptionVM>()) {
        option.RegisterMember("key", &SortOptionVM::key);
        option.RegisterMember("name", &SortOptionVM::name);
    }
    ctor.RegisterArray<std::vector<SortOptionVM>>();
    if (auto letter = ctor.RegisterStruct<LetterVM>()) {
        letter.RegisterMember("letter", &LetterVM::letter);
        letter.RegisterMember("shown", &LetterVM::shown);
        letter.RegisterMember("has", &LetterVM::has);
    }
    ctor.RegisterArray<std::vector<LetterVM>>();
    ctor.Bind("letters", &letters_);
    ctor.Bind("show_letters", &showLetters_);
    ctor.BindEventCallback("jump_letter", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
        const Rml::String letter = args.empty() ? Rml::String() : args[0].Get<Rml::String>();
        const auto it = std::ranges::find(letters_, letter, &LetterVM::letter);
        if (it == letters_.end() || !it->has) {
            return; // greyed letter: no game starts with it
        }
        if (const auto index = jumpToLetter(list_, letter, std::nullopt)) {
            select(static_cast<int>(*index));
        }
    });
    if (auto f = ctor.RegisterStruct<HomeFriendVM>()) {
        f.RegisterMember("id", &HomeFriendVM::id);
        f.RegisterMember("ini", &HomeFriendVM::ini);
        f.RegisterMember("tone", &HomeFriendVM::tone);
        f.RegisterMember("photo", &HomeFriendVM::photo);
        f.RegisterMember("name", &HomeFriendVM::name);
        f.RegisterMember("status", &HomeFriendVM::status);
        f.RegisterMember("art", &HomeFriendVM::art);
        f.RegisterMember("online", &HomeFriendVM::online);
        f.RegisterMember("playing", &HomeFriendVM::playing);
    }
    ctor.RegisterArray<std::vector<HomeFriendVM>>();
    ctor.Bind("friends_on", &friendsOn_);
    ctor.Bind("friends", &friendsShown_);
    ctor.Bind("friends_more", &friendsMore_);
    ctor.BindEventCallback("open_friend", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
        if (friendActions_.open && !args.empty()) {
            friendActions_.open(args[0].Get<Rml::String>());
        }
    });
    ctor.BindEventCallback("all_friends", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
        if (friendActions_.all) {
            friendActions_.all();
        }
    });
    ctor.BindEventCallback("add_friend", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
        if (friendActions_.add) {
            friendActions_.add();
        }
    });
    ctor.Bind("sheet", &sheet_);
    ctor.Bind("counter", &counter_);
    ctor.Bind("sort_key", &sortKey_);
    ctor.Bind("sort_options", &sortOptions_);
    ctor.Bind("sort_open", &sortOpen_);
    ctor.Bind("rolling", &rolling_);
    ctor.Bind("picked", &picked_);
    toast_.bind(ctor);
    ctor.Bind("retro", &retro_);
    ctor.Bind("sheet_off", &sheetOff_);
    ctor.Bind("sheet_gone", &sheetGone_);
    ctor.BindEventCallback("toggle_sheet",
                           [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) { toggleSheet(); });
    ctor.Bind("activity", &activity_);
    ctor.Bind("fast", &fast_);
    ctor.RegisterArray<std::vector<GameCardVM>>();
    if (auto chip = ctor.RegisterStruct<FilterChipVM>()) {
        chip.RegisterMember("key", &FilterChipVM::key);
        chip.RegisterMember("name", &FilterChipVM::name);
    }
    ctor.RegisterArray<std::vector<FilterChipVM>>();
    ctor.Bind("chips", &chips_);
    if (auto line = ctor.RegisterStruct<MenuCollectionVM>()) {
        line.RegisterMember("index", &MenuCollectionVM::index);
        line.RegisterMember("name", &MenuCollectionVM::name);
        line.RegisterMember("member", &MenuCollectionVM::member);
    }
    ctor.RegisterArray<std::vector<MenuCollectionVM>>();
    ctor.Bind("menu_open", &menuOpen_);
    ctor.Bind("menu_name", &menuName_);
    ctor.Bind("menu_favorite", &menuFavorite_);
    ctor.Bind("menu_hidden", &menuHidden_);
    ctor.Bind("menu_friends_hidden", &menuFriendsHidden_);
    ctor.Bind("menu_has_folder", &menuHasFolder_);
    ctor.Bind("menu_collections", &menuCollections_);
    ctor.Bind("can_drag", &canDrag_);
    ctor.Bind("drop_target", &dropTarget_);
    ctor.Bind("settling", &settling_);
    ctor.Bind("filter", &filterKey_);
    ctor.Bind("hidden_count", &hiddenCount_);
    ctor.Bind("adding_collection", &addingCollection_);
    ctor.Bind("new_collection_placeholder", &newCollectionPlaceholder_);
    ctor.Bind("new_name", &newName_);
    ctor.Bind("confirm_delete", &confirmDelete_);
    ctor.Bind("games", &games_);
    ctor.Bind("selected", &selected_);
    ctor.Bind("current", &current_);
    ctor.Bind("view_mode", &viewKey_);
    shelfOn_ = kShelfView;
    ctor.Bind("shelf_on", &shelfOn_);
    ctor.Bind("shelf_first", &shelfFirst_);
    ctor.Bind("shelf_count", &shelfCount_);
    ctor.Bind("shelf_width", &shelfWidth_);
    ctor.Bind("shelf_left", &shelfLeft_);
    ctor.Bind("shelf_closing", &shelfClosing_);
    ctor.Bind("status", &status_);
    ctor.Bind("sort_label", &sortLabel_);
    ctor.Bind("search_open", &searchOpen_);
    ctor.Bind("query", &query_);
    ctor.Bind("search_placeholder", &searchPlaceholder_);
    ctor.Bind("animations", &animations_);
    ctor.BindEventCallback("play", &HomeViewModel::onPlay, this);
    ctor.BindEventCallback("select", &HomeViewModel::onSelect, this);
    ctor.BindEventCallback("toggle_favorite", &HomeViewModel::onToggleFavorite, this);
    ctor.BindEventCallback("toggle_view", &HomeViewModel::onToggleView, this);
    ctor.BindEventCallback("key_down", &HomeViewModel::onKeyDown, this);
    ctor.BindEventCallback("text_input", &HomeViewModel::onTextInput, this);
    ctor.BindEventCallback("toggle_sort_menu", &HomeViewModel::onToggleSortMenu, this);
    ctor.BindEventCallback("set_sort", &HomeViewModel::onSetSort, this);
    ctor.BindEventCallback("roll", &HomeViewModel::onRoll, this);
    ctor.BindEventCallback("set_view", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
        changeView(homeViewFrom(args.empty() ? Rml::String() : args[0].Get<Rml::String>()));
    });
    ctor.BindEventCallback("move", &HomeViewModel::onMove, this);
    ctor.BindEventCallback("all_shortcuts", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
        if (openShortcuts_) {
            openShortcuts_();
        }
    });
    ctor.BindEventCallback("search_focus", &HomeViewModel::onSearchFocus, this);
    ctor.BindEventCallback("search_blur", &HomeViewModel::onSearchBlur, this);
    ctor.BindEventCallback("search_changed", &HomeViewModel::onSearchChanged, this);
    ctor.BindEventCallback("search_key", &HomeViewModel::onSearchKey, this);
    ctor.BindEventCallback("open_page", &HomeViewModel::onOpenPage, this);
    ctor.BindEventCallback("show_screen", &HomeViewModel::onShowScreen, this);
    ctor.BindEventCallback("set_filter", &HomeViewModel::onSetFilter, this);
    ctor.BindEventCallback("start_new_collection", &HomeViewModel::onStartNewCollection, this);
    ctor.BindEventCallback("delete_collection", &HomeViewModel::onDeleteCollection, this);
    ctor.BindEventCallback("card_mouse", &HomeViewModel::onCardMouse, this);
    ctor.BindEventCallback("menu_action", &HomeViewModel::onMenuAction, this);
    ctor.BindEventCallback("menu_collection", &HomeViewModel::onMenuCollection, this);
    ctor.BindEventCallback("drag_start", &HomeViewModel::onDragStart, this);
    ctor.BindEventCallback("drag_over", &HomeViewModel::onDragOver, this);
    ctor.BindEventCallback("drag_drop", &HomeViewModel::onDragDrop, this);
    ctor.BindEventCallback("drag_end", &HomeViewModel::onDragEnd, this);
    // A press inside the menu must not reach the body (which closes the menu).
    ctor.BindEventCallback("menu_stop", [](Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList&) {
        event.StopPropagation();
    });
    ctor.BindEventCallback("body_mouse", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
        closeMenu();
        closeSortMenu();
    });
    ctor.BindEventCallback("new_collection_blur", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
        stopAddingCollection();
    });
    ctor.BindEventCallback("new_collection_key", &HomeViewModel::onNewCollectionKey, this);
    model_ = ctor.GetModelHandle();
    searchPlaceholder_ = tr_.tr("nav.search");
    newCollectionPlaceholder_ = tr_.tr("home.new_collection");
    for (const auto& s : kSorts) {
        sortOptions_.push_back(SortOptionVM{s.key, tr_.tr(std::string("home.sort.") + s.key)});
    }
    refresh();
    return true;
}

void HomeViewModel::gameEnded() {
    status_.clear();
    refresh();
    if (model_) {
        model_.DirtyVariable("status");
    }
}

void HomeViewModel::refresh() {
    // Playtime and last session of every game, for the "Playtime" / "Last played" sorts.
    stats_.clear();
    for (const bool hidden : {false, true}) {
        for (const auto& g : library_.games({.showHidden = hidden})) {
            GameStats s;
            s.playtime = sessions_.totalPlaytime(g.id);
            if (const auto last = sessions_.lastSession(g.id)) {
                s.lastPlayed = last->end;
            }
            stats_.emplace(g.id, s);
        }
    }
    sheets_.clear(); // a session or a note may have changed
    readCollections();
    rebuildList(current_.id);
}

// Letters that fit along a spine (home.rcss, .bk .t).
constexpr std::size_t kSpineLetters = 27;

void HomeViewModel::rebuildList(const GameId& keepSelected) {
    list_ = library_.games({.favoritesOnly = filter_.kind == HomeFilterKind::Favorites,
                            .showHidden = filter_.kind == HomeFilterKind::Hidden,
                            .sort = sort_,
                            .search = query_,
                            .stats = &stats_});
    if (filter_.kind == HomeFilterKind::Collection && storage_ != nullptr) {
        list_ = onlyMembers(std::move(list_), storage_->gamesInCollection(filter_.collection));
    }
    games_.clear();
    games_.reserve(list_.size());
    const auto upper = [](std::string text) {
        std::ranges::transform(text, text.begin(), [](char ch) { return ch >= 'a' && ch <= 'z' ? static_cast<char>(ch - 'a' + 'A') : ch; });
        return text;
    };
    const auto now = Clock::now();
    for (const auto& g : list_) {
        const auto& stats = stats_[g.id];
        const auto hours = std::chrono::duration_cast<std::chrono::hours>(stats.playtime).count();
        const std::string tag = upperTag(tr_.tr("platform." + std::string(toKey(g.platform))));
        std::string sub = tr_.tr("home.never_played");
        if (stats.lastPlayed) {
            const int days = daysBetween(*stats.lastPlayed, now);
            // Under an hour: minutes ("25 MIN"), not "0 H".
            const auto minutes = std::chrono::duration_cast<std::chrono::minutes>(stats.playtime).count();
            const std::string played = hours > 0 ? std::format("{} {}", hours, tr_.tr("units.hour"))
                                                 : std::format("{} {}", minutes, tr_.tr("units.minute"));
            sub = upper(std::format("{} · {}", played,
                                    days == 0 ? tr_.tr("home.today_short") : std::format("{} {}", days, tr_.tr("home.days_short"))));
        }
        // Games of a local folder: the proper name found online wins over the folder's name,
        // unless the player typed their own name (Edit the visuals).
        std::string shown = g.name;
        if (g.platform == PlatformId::Local && !g.nameChosen && infoLookup_) {
            if (auto info = infoLookup_(g.id); !info.name.empty()) {
                shown = std::move(info.name);
            }
        }
        // With a cover, the card shows only the picture (mockup screen Main): the name is written
        // on the card only while the game has no cover yet, to tell the games apart.
        const std::string cover = coverLookup_ ? coverLookup_(g.id) : std::string();
        const GameColors colours = colorsFor(g.id, tintLookup_ ? tintLookup_(g.id) : std::nullopt);
        games_.push_back(GameCardVM{g.id, shown, tr_.tr("platform." + std::string(toKey(g.platform))), tag,
                                    std::to_string(hours) + " h", g.needsUpdate, g.favorite, !cover.empty(),
                                    cardDecorator(g.id, cover),
                                    cardReflection(!cover.empty(), reflectionLookup_ ? reflectionLookup_(g.id) : std::string(),
                                                   colours),
                                    spineDecorator(cover, colours), shortText(shown, kSpineLetters),
                                    sub});
    }
    // The same game stays selected after a new sort or a new scan, when it is still in the list.
    const auto it = std::ranges::find(list_, keepSelected, &Game::id);
    if (it != list_.end()) {
        selected_ = static_cast<int>(it - list_.begin());
    } else if (selected_ >= static_cast<int>(games_.size())) {
        selected_ = games_.empty() ? 0 : static_cast<int>(games_.size()) - 1;
    }
    // Letter index beside the grid, with the A to Z sort (design: Main.dc.html, .letters).
    showLetters_ = sort_ == LibrarySort::AToZ;
    letters_.clear();
    for (char ch = 'a'; ch <= 'z'; ++ch) {
        const std::string letter(1, ch);
        letters_.push_back(LetterVM{letter, std::string(1, static_cast<char>(ch - 'a' + 'A')),
                                    jumpToLetter(list_, letter, std::nullopt).has_value()});
    }
    sortKey_ = sortKey(sort_);
    sortLabel_ = tr_.tr(std::string("home.sort.") + sortKey_);
    // Cards can be moved only in "My layout", without a name filter, outside the hidden games.
    canDrag_ = sort_ == LibrarySort::MyLayout && query_.empty() && filter_.kind != HomeFilterKind::Hidden;
    updateCurrent();
    placeBooks();
    showCurrentColour(ambientSeconds(animationLevel_));
    if (inGrid() && view_ != nullptr) {
        view_->revealSelected();
    }
    if (model_) {
        model_.DirtyAllVariables();
    }
}

void HomeViewModel::setView(IHomeView* view) {
    view_ = view;
    shownColourOf_.clear();
    showCurrentColour(0.0F); // first display: no animation from black
}

// How long the selection stays on a game before its background comes (seconds).
constexpr float kBackdropRest = 0.3F;

void HomeViewModel::showCurrentColour(float seconds) {
    if (view_ == nullptr || current_.id.empty()) {
        return;
    }
    // Every time: the picture may have changed for the same game ("Edit the visuals"); the view
    // does nothing when it is already shown. Not while the carousel moves: each new picture is
    // read from the disk and sent to the graphics card, a full frame lost every time. It comes
    // once the selection has stayed on a game for a moment.
    if (seconds <= 0.0F) {
        ++backdropTicket_;
        view_->showBackdrop(currentBackdrop(), 0.0F);
    } else {
        const int ticket = ++backdropTicket_;
        view_->later(kBackdropRest, [this, ticket, seconds] {
            if (ticket == backdropTicket_ && view_ != nullptr) {
                view_->showBackdrop(currentBackdrop(), seconds);
            }
        });
    }
    if (current_.id == shownColourOf_) {
        return;
    }
    shownColourOf_ = current_.id;
    view_->showAmbient(colorsFor(current_.id, tintLookup_ ? tintLookup_(current_.id) : std::nullopt).accent, seconds);
}

std::string HomeViewModel::currentBackdrop() const {
    return backdropOn_ && bannerLookup_ && !current_.id.empty() ? bannerLookup_(current_.id) : std::string();
}

void HomeViewModel::setSheetShown(bool shown) {
    ++sheetTicket_;
    sheetOff_ = !shown;
    sheetGone_ = !shown;
    if (model_) {
        model_.DirtyVariable("sheet_off");
        model_.DirtyVariable("sheet_gone");
    }
}

// The panel's slide in home.rcss (#sheet transition), in seconds.
constexpr float kSheetSlide = 0.35F;

void HomeViewModel::toggleSheet() {
    const bool hide = !sheetOff_;
    if (saveSheet_) {
        saveSheet_(!hide);
    }
    if (view_ == nullptr || !model_) {
        setSheetShown(!hide);
        return;
    }
    const int ticket = ++sheetTicket_;
    if (hide) {
        // It slides out first, then leaves the layout (the controller can no longer reach it).
        sheetOff_ = true;
        model_.DirtyVariable("sheet_off");
        view_->later(kSheetSlide, [this, ticket] {
            if (ticket == sheetTicket_) {
                sheetGone_ = true;
                model_.DirtyVariable("sheet_gone");
            }
        });
    } else {
        // Back in the layout, still outside; slid in on the next frame (a transition needs a
        // starting place that was laid out).
        sheetGone_ = false;
        model_.DirtyVariable("sheet_gone");
        view_->later(0.02F, [this, ticket] {
            if (ticket == sheetTicket_) {
                sheetOff_ = false;
                model_.DirtyVariable("sheet_off");
            }
        });
    }
}

void HomeViewModel::setBackdropEnabled(bool on) {
    backdropOn_ = on;
    if (view_ != nullptr) {
        view_->showBackdrop(currentBackdrop(), ambientSeconds(animationLevel_));
    }
}

void HomeViewModel::onPlay(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    play(args.empty() ? selected_ : argIndex(args));
}

void HomeViewModel::play(int index) {
    if (index < 0 || index >= static_cast<int>(games_.size())) {
        return;
    }
    if (const auto game = library_.find(games_[static_cast<std::size_t>(index)].id)) {
        const auto result = launch_.play(*game, settings_ != nullptr ? settings_->launchOptions(game->id) : LaunchOptions{});
        if (!result.ok) {
            playSound("ui/deny.wav");
        }
        if (result.alreadyRunning) {
            playSound("ui/tap.wav");
        }
        status_ = !result.ok              ? tr_.tr(result.error)
                  : result.alreadyRunning ? tr_.tr("home.already_running")
                  : result.openedLauncher ? tr_.tr("home.launcher_opened")
                                          : tr_.tr("home.launching");
        model_.DirtyVariable("status");
    }
}

void HomeViewModel::onSelect(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    const int index = argIndex(args);
    if (index == selected_ && navigator_ != nullptr && !games_.empty()) {
        navigator_->openGame(games_[static_cast<std::size_t>(index)].id); // click on the chosen card: its page
        return;
    }
    select(index);
}

void HomeViewModel::onShowScreen(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    // Buttons of the empty library: the detected platforms, or the folders in Settings.
    const Rml::String name = args.empty() ? Rml::String() : args[0].Get<Rml::String>();
    if (navigator_ != nullptr) {
        navigator_->show(name == "platforms" ? Screen::Platforms : Screen::Settings);
    }
}

void HomeViewModel::setFriendActions(FriendActions actions) {
    friendActions_ = std::move(actions);
    friendsOn_ = true;
    if (model_) {
        model_.DirtyVariable("friends_on");
    }
}

void HomeViewModel::setFriends(std::vector<HomeFriendVM> friends) {
    friends_ = std::move(friends);
    showFriends();
}

void HomeViewModel::setFriendsKnown(bool known) {
    if (friendsOn_ != known) {
        friendsOn_ = known;
        if (model_) {
            model_.DirtyVariable("friends_on");
        }
    }
}

void HomeViewModel::setFriendsRoom(int room) {
    if (room != friendsRoom_) {
        friendsRoom_ = room;
        showFriends();
    }
}

void HomeViewModel::showFriends() {
    const auto spots = friendSpots(static_cast<int>(friends_.size()), friendsRoom_);
    friendsShown_.assign(friends_.begin(), friends_.begin() + spots.shown);
    friendsMore_ = spots.more > 0 ? "+" + std::to_string(spots.more) : Rml::String();
    if (model_) {
        model_.DirtyVariable("friends");
        model_.DirtyVariable("friends_more");
    }
}

void HomeViewModel::setFilter(const HomeFilter& filter) {
    filter_ = filter;
    confirmDelete_.clear();
    filterKey_ = toKey(filter);
    playSound("ui/tap.wav");
    selected_ = 0;
    rebuildList(current_.id); // the chosen game stays selected when it is in the new list
}

bool HomeViewModel::atTopRow() const {
    return !inGrid() || view_ == nullptr || selected_ < view_->gridColumns();
}

void HomeViewModel::setActivity(const std::string& text) {
    if (text == activity_) {
        return;
    }
    activity_ = text;
    if (model_) {
        model_.DirtyVariable("activity");
    }
}

void HomeViewModel::showFilter(const std::string& key) {
    readCollections();
    setFilter(parseHomeFilter(key));
}

void HomeViewModel::onSetFilter(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    setFilter(parseHomeFilter(args.empty() ? "all" : args[0].Get<Rml::String>()));
}

void HomeViewModel::onOpenPage(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    if (navigator_ != nullptr && !games_.empty()) {
        navigator_->openGame(games_[static_cast<std::size_t>(selected_)].id);
    }
}

void HomeViewModel::select(int index) {
    if (games_.empty()) {
        return;
    }
    index = std::clamp(index, 0, static_cast<int>(games_.size()) - 1);
    if (index == selected_) {
        return;
    }
    selected_ = index;
    // Two notes in turn (G6, A6): a fast run of moves is not monotonous.
    moveNote_ = !moveNote_;
    playSound(moveNote_ ? "ui/move.wav" : "ui/move-2.wav");
    status_.clear(); // le message « Lancement… » concernait le jeu d'avant
    updateCurrent();
    showCurrentColour(ambientSeconds(animationLevel_));
    dirtySelection();
}

void HomeViewModel::moveSelection(int delta) { select(selected_ + delta); }

void HomeViewModel::repeatMove(int delta) {
    // A held arrow key repeats about 30 times a second: the cards could not follow and would
    // smear. Moves closer than 150 ms switch to "fast" (short, linear transitions, no float),
    // and are kept at most one every 80 ms.
    const auto now = std::chrono::steady_clock::now();
    const auto since = now - lastMove_;
    if (since < std::chrono::milliseconds(80)) {
        return;
    }
    const bool repeating = since < std::chrono::milliseconds(150);
    lastMove_ = now;
    if (repeating != fast_) {
        fast_ = repeating;
        model_.DirtyVariable("fast");
    }
    moveSelection(delta);
    if (fast_ && view_ != nullptr) {
        const int ticket = ++fastTicket_;
        view_->later(0.25F, [this, ticket] { // the key was released: back to the normal motion
            if (ticket == fastTicket_ && fast_) {
                fast_ = false;
                model_.DirtyVariable("fast");
            }
        });
    }
}

void HomeViewModel::setAnimationLevel(AnimationLevel level) {
    animationLevel_ = level;
    animations_ = toString(level);
    if (model_) {
        model_.DirtyVariable("animations");
    }
}

void HomeViewModel::dirtySelection() {
    placeBooks();
    if (inGrid() && view_ != nullptr) {
        view_->revealSelected();
    }
    if (model_) {
        model_.DirtyVariable("selected");
        model_.DirtyVariable("current");
        model_.DirtyVariable("sheet");
        model_.DirtyVariable("counter");
        model_.DirtyVariable("status");
    }
}

void HomeViewModel::onKeyDown(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    const int key = args.empty() ? Rml::Input::KI_UNKNOWN : args[0].Get<int>(Rml::Input::KI_UNKNOWN);
    if (menuOpen_) {
        if (key == Rml::Input::KI_ESCAPE) {
            closeMenu();
        }
        return; // no other key while the menu is open
    }
    // Easter egg: up up down down left right left right B A toggles the retro mode.
    const KonamiKey konamiKey = key == Rml::Input::KI_UP      ? KonamiKey::Up
                                : key == Rml::Input::KI_DOWN  ? KonamiKey::Down
                                : key == Rml::Input::KI_LEFT  ? KonamiKey::Left
                                : key == Rml::Input::KI_RIGHT ? KonamiKey::Right
                                : key == Rml::Input::KI_B     ? KonamiKey::B
                                : key == Rml::Input::KI_A     ? KonamiKey::A
                                                              : KonamiKey::Other;
    if (!searchOpen_ && konami_.feed(konamiKey)) {
        retro_ = !retro_;
        skipLetter_ = true; // the "a" typed with this key is part of the code, not a letter jump
        model_.DirtyVariable("retro");
        playSound("launch/chime.wav");
        showToast(tr_.tr(retro_ ? "home.retro_on" : "home.retro_off"));
        return;
    }
    switch (key) {
    case Rml::Input::KI_APPS:
        if (!list_.empty()) {
            openMenu(selected_, 0.0F, 0.0F, true);
        }
        break;
    case Rml::Input::KI_V:
        if (!searchOpen_) { // while searching, V is a letter of the query
            toggleView();
        }
        break;
    case Rml::Input::KI_R:
        if (!searchOpen_) { // while searching, R is a letter of the query
            rollDice();
        }
        break;
    case Rml::Input::KI_I:
        if (!searchOpen_) { // while searching, I is a letter of the query
            toggleSheet();
        }
        break;
    case Rml::Input::KI_ESCAPE: closeSortMenu(); break;
    case Rml::Input::KI_LEFT: repeatMove(-1); break;
    case Rml::Input::KI_RIGHT: repeatMove(+1); break;
    case Rml::Input::KI_UP:   // in the grid, one row up or down
    case Rml::Input::KI_DOWN:
        if (inGrid() && !searchOpen_ && view_ != nullptr) {
            const int row = view_->gridColumns();
            repeatMove(key == Rml::Input::KI_UP ? -row : row);
        }
        break;
    case Rml::Input::KI_HOME:
        if (!searchOpen_) {
            select(0);
        }
        break;
    case Rml::Input::KI_END:
        if (!searchOpen_) {
            select(static_cast<int>(games_.size()) - 1);
        }
        break;
    case Rml::Input::KI_RETURN:
    case Rml::Input::KI_NUMPADENTER:
        if (!searchOpen_) { // in the search box, Enter is handled by onSearchKey
            play(selected_);
        }
        break;
    default: break;
    }
}

// Keys typed in the search box. The text box of RmlUi stops most keys there,
// so Esc and Enter never reach the body: they are handled here.
void HomeViewModel::onSearchKey(Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList& args) {
    switch (args.empty() ? Rml::Input::KI_UNKNOWN : args[0].Get<int>(Rml::Input::KI_UNKNOWN)) {
    case Rml::Input::KI_ESCAPE:
        closeSearch();
        event.StopPropagation();
        break;
    case Rml::Input::KI_RETURN:
    case Rml::Input::KI_NUMPADENTER:
        play(selected_);
        closeSearch();
        event.StopPropagation();
        break;
    case Rml::Input::KI_UP: moveSelection(-1); event.StopPropagation(); break;
    case Rml::Input::KI_DOWN: moveSelection(+1); event.StopPropagation(); break;
    default: break;
    }
}

void HomeViewModel::onTextInput(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    if (searchOpen_ || args.empty()) {
        return; // the text goes to the search box
    }
    if (skipLetter_) {
        skipLetter_ = false;
        return;
    }
    const auto text = args[0].Get<Rml::String>();
    if (text == "/") {
        openSearch();
        return;
    }
    // A letter (with or without accent) jumps to a game. "v" is kept for carousel/grid,
    // "r" for the dice, "i" for the info panel.
    const std::string letter = foldForSearch(text);
    if (letter.size() != 1 || letter[0] < 'a' || letter[0] > 'z' || letter == "v" || letter == "r" || letter == "i") {
        return;
    }
    // In the middle of the Konami code, B and A belong to the code, not to the letter jump.
    if (konami_.progress() >= 8 && (letter == "b" || letter == "a")) {
        return;
    }
    const std::optional<std::size_t> current =
        selected_ < static_cast<int>(list_.size()) ? std::optional<std::size_t>(selected_) : std::nullopt;
    if (const auto index = jumpToLetter(list_, letter, current)) {
        select(static_cast<int>(*index));
    }
}

void HomeViewModel::onToggleSortMenu(Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList&) {
    sortOpen_ = !sortOpen_;
    playSound("ui/tap.wav");
    model_.DirtyVariable("sort_open");
    event.StopPropagation(); // the body would close it at once
}

void HomeViewModel::closeSortMenu() {
    if (sortOpen_) {
        sortOpen_ = false;
        model_.DirtyVariable("sort_open");
    }
}

void HomeViewModel::onSetSort(Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList& args) {
    const Rml::String key = args.empty() ? Rml::String() : args[0].Get<Rml::String>();
    const auto it = std::ranges::find_if(kSorts, [&key](const SortChoice& s) { return key == s.key; });
    closeSortMenu();
    event.StopPropagation();
    if (it == kSorts.end() || it->sort == sort_) {
        return;
    }
    sort_ = it->sort;
    playSound("ui/tap.wav");
    rebuildList(current_.id);
}

void HomeViewModel::onMove(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    moveSelection(args.empty() ? 1 : args[0].Get<int>(1)); // the arrows on both sides of the carousel
}

void HomeViewModel::showToast(const Rml::String& text) {
    // The toast fades out by itself (its animation keeps frames coming until then).
    toast_.show(text, view_ == nullptr ? Toast::Later() : [this](float seconds, std::function<void()> work) {
        view_->later(seconds, std::move(work));
    }, 2.8F);
}

HomeSheetVM HomeViewModel::sheetFor(const Game& game) {
    // Read once per game, then kept: moving along the carousel does not read the disk again.
    if (const auto it = sheets_.find(game.id); it != sheets_.end()) {
        return it->second;
    }
    HomeSheetVM sheet;
    sheet.hours = std::to_string(std::chrono::duration_cast<std::chrono::hours>(stats_[game.id].playtime).count());
    std::size_t count = 0;
    if (storage_ != nullptr) {
        count = storage_->sessionsFor(game.id).size();
        sheet.note = storage_->note(game.id);
    }
    sheet.sessions = std::to_string(count);
    if (infoLookup_) {
        const GameInfo info = infoLookup_(game.id);
        sheet.description = shortText(info.description, 150);
        for (std::size_t i = 0; i < info.genres.size() && i < 2; ++i) {
            sheet.genres.push_back(SheetGenreVM{upperTag(info.genres[i])});
        }
    }
    if (const auto last = sessions_.lastSession(game.id)) {
        const int days = daysBetween(last->end, Clock::now());
        sheet.last = days == 0 ? tr_.tr("home.today_short") : std::format("{} {}", days, tr_.tr("home.days_short"));
        if (last->averageFps) {
            sheet.fps = std::format("{:.0f}", *last->averageFps);
            sheet.steady = steadyFrames(*last->averageFps, last->onePercentLowFps);
        }
    } else {
        sheet.last = tr_.tr("game.never");
    }
    sheets_.emplace(game.id, sheet);
    return sheet;
}

void HomeViewModel::openSearch() {
    if (searchOpen_) {
        return;
    }
    searchOpen_ = true;
    if (model_) {
        model_.DirtyVariable("search_open");
    }
    if (view_ != nullptr) {
        view_->focusSearch(true);
    }
}

void HomeViewModel::closeSearch() {
    const bool hadQuery = !query_.empty();
    searchOpen_ = false;
    query_.clear();
    if (model_) {
        model_.DirtyVariable("search_open");
        model_.DirtyVariable("query");
    }
    if (view_ != nullptr) {
        view_->focusSearch(false);
    }
    if (hadQuery) {
        rebuildList(current_.id); // all the games come back, the chosen one stays selected
    }
}

void HomeViewModel::onSearchFocus(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) { openSearch(); }

void HomeViewModel::onSearchBlur(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    if (query_.empty() && searchOpen_) {
        searchOpen_ = false;
        model_.DirtyVariable("search_open");
    }
}

void HomeViewModel::onSearchChanged(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    const auto value = args.empty() ? Rml::String() : args[0].Get<Rml::String>();
    if (value == query_) {
        return; // e.g. the box was cleared by Esc: nothing new to search
    }
    query_ = value;
    selected_ = 0; // the best match first
    rebuildList({});
}

void HomeViewModel::onToggleFavorite(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    const int index = args.empty() ? selected_ : argIndex(args);
    if (index < 0 || index >= static_cast<int>(games_.size())) {
        return;
    }
    auto& card = games_[static_cast<std::size_t>(index)];
    library_.setFavorite(card.id, !card.favorite);
    card.favorite = !card.favorite;
    list_[static_cast<std::size_t>(index)].favorite = card.favorite;
    updateCurrent();
    model_.DirtyVariable("games");
    model_.DirtyVariable("current");
}

void HomeViewModel::updateCurrent() {
    current_ = games_.empty() ? GameCardVM{} : games_[static_cast<std::size_t>(selected_)];
    sheet_ = games_.empty() ? HomeSheetVM{} : sheetFor(list_[static_cast<std::size_t>(selected_)]);
    counter_ = formatCounter(selected_ + 1, static_cast<int>(games_.size()));
}

void HomeViewModel::onToggleView(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    toggleView();
}

void HomeViewModel::toggleView() {
    changeView(nextHomeView(viewKey_));
}

void HomeViewModel::changeView(const std::string& key) {
    if (key == viewKey_) {
        return;
    }
    playSound("ui/switch.wav");
    setHomeView(key);
    if (saveView_) {
        saveView_(key);
    }
}

void HomeViewModel::setHomeView(std::string_view key) {
    viewKey_ = homeViewFrom(key);
    placeBooks();
    if (inGrid() && view_ != nullptr) {
        view_->revealSelected();
    }
    if (model_) {
        model_.DirtyVariable("view_mode");
    }
}

void HomeViewModel::setShelfRoom(int room) {
    if (room != shelfRoom_) {
        shelfRoom_ = room;
        placeBooks();
    }
}

void HomeViewModel::placeBooks() {
    // Out of the shelf nothing is kept standing: the elements of the other views are enough.
    const ShelfRange books = viewKey_ == "shelf" ? shelfRange(selected_, static_cast<int>(games_.size()), shelfRoom_) : ShelfRange{};
    // The case just left closes while the new one opens: only these two show their cover. After a
    // new sort or a new scan the places changed, so nothing closes.
    const std::string open = books.count > 0 ? std::string(games_[static_cast<std::size_t>(selected_)].id) : std::string();
    const bool sameList = shelfOpenAt_ >= 0 && shelfOpenAt_ < static_cast<int>(games_.size()) &&
                          games_[static_cast<std::size_t>(shelfOpenAt_)].id == shelfOpen_;
    if (const int closing = !sameList || books.count == 0 ? -1 : open == shelfOpen_ ? shelfClosing_ : shelfOpenAt_; closing != shelfClosing_) {
        shelfClosing_ = closing;
        if (model_) {
            model_.DirtyVariable("shelf_closing");
        }
    }
    shelfOpen_ = open;
    shelfOpenAt_ = books.count > 0 ? selected_ : -1;
    const bool resized = books.count != shelfCount_;
    if (!resized && books.first == shelfFirst_) {
        return;
    }
    shelfFirst_ = books.first;
    shelfCount_ = books.count;
    if (model_) {
        model_.DirtyVariable("shelf_first");
    }
    if (resized) {
        const float width = shelfWidth(books.count);
        shelfWidth_ = std::format("{:.0f}dp", width);
        shelfLeft_ = std::format("{:.0f}dp", -width / 2);
        if (model_) {
            for (const char* name : {"shelf_count", "shelf_width", "shelf_left"}) {
                model_.DirtyVariable(name);
            }
        }
    }
}

} // namespace hurbex
