#include "hurbex/ui/HomeViewModel.h"

#include "hurbex/ui/Format.h"
#include "hurbex/ui/HomeSheet.h"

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

// Replaces "{name}" in a translated text (the word order differs between languages).
std::string fillValue(std::string text, const std::string& name, const std::string& value) {
    const std::string mark = "{" + name + "}";
    if (const auto at = text.find(mark); at != std::string::npos) {
        text.replace(at, mark.size(), value);
    }
    return text;
}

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

const char* newsCategoryKey(NewsCategory category) {
    switch (category) {
    case NewsCategory::Gaming: return "gaming";
    case NewsCategory::Hardware: return "hardware";
    case NewsCategory::Comics: return "comics";
    case NewsCategory::AnimeManga: return "anime";
    case NewsCategory::Films: return "films";
    case NewsCategory::Tech: return "tech";
    case NewsCategory::GeekCulture: return "geek";
    case NewsCategory::BenchmarksGaming: return "benchmarks";
    }
    return "";
}

Rml::String imageDecorator(const std::string& path) {
    if (path.empty()) {
        return {};
    }
    std::string normalized = path;
    std::replace(normalized.begin(), normalized.end(), '\\', '/');
    return std::format("image(\"{}\" cover)", normalized);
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
        sheet.RegisterMember("last_ago", &HomeSheetVM::lastAgo);
        sheet.RegisterMember("last_duration", &HomeSheetVM::lastDuration);
        sheet.RegisterMember("last_fps", &HomeSheetVM::lastFps);
        sheet.RegisterMember("saves", &HomeSheetVM::saves);
        sheet.RegisterMember("last_save", &HomeSheetVM::lastSave);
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
    ctor.Bind("sheet", &sheet_);
    ctor.Bind("counter", &counter_);
    ctor.Bind("sort_key", &sortKey_);
    ctor.Bind("sort_options", &sortOptions_);
    ctor.Bind("sort_open", &sortOpen_);
    ctor.Bind("rolling", &rolling_);
    ctor.Bind("picked", &picked_);
    ctor.Bind("toast", &toast_);
    ctor.Bind("retro", &retro_);
    ctor.Bind("sheet_off", &sheetOff_);
    ctor.Bind("sheet_gone", &sheetGone_);
    ctor.BindEventCallback("toggle_sheet",
                           [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) { toggleSheet(); });
    ctor.Bind("activity", &activity_);
    ctor.Bind("fast", &fast_);
    ctor.Bind("running", &running_);
    ctor.RegisterArray<std::vector<GameCardVM>>();
    if (auto chip = ctor.RegisterStruct<FilterChipVM>()) {
        chip.RegisterMember("key", &FilterChipVM::key);
        chip.RegisterMember("name", &FilterChipVM::name);
    }
    ctor.RegisterArray<std::vector<FilterChipVM>>();
    ctor.Bind("chips", &chips_);
    if (auto category = ctor.RegisterStruct<NewsCategoryVM>()) {
        category.RegisterMember("key", &NewsCategoryVM::key);
        category.RegisterMember("label", &NewsCategoryVM::label);
    }
    ctor.RegisterArray<std::vector<NewsCategoryVM>>();
    if (auto article = ctor.RegisterStruct<NewsArticleVM>()) {
        article.RegisterMember("title", &NewsArticleVM::title);
        article.RegisterMember("source", &NewsArticleVM::source);
        article.RegisterMember("date", &NewsArticleVM::date);
        article.RegisterMember("language", &NewsArticleVM::language);
        article.RegisterMember("url", &NewsArticleVM::url);
        article.RegisterMember("image", &NewsArticleVM::image);
        article.RegisterMember("saved", &NewsArticleVM::saved);
        article.RegisterMember("read", &NewsArticleVM::read);
    }
    ctor.RegisterArray<std::vector<NewsArticleVM>>();
    if (auto capture = ctor.RegisterStruct<HubCaptureVM>()) {
        capture.RegisterMember("image", &HubCaptureVM::image);
    }
    ctor.RegisterArray<std::vector<HubCaptureVM>>();
    if (auto line = ctor.RegisterStruct<HubNewsVM>()) {
        line.RegisterMember("title", &HubNewsVM::title);
        line.RegisterMember("date", &HubNewsVM::date);
        line.RegisterMember("url", &HubNewsVM::url);
    }
    ctor.RegisterArray<std::vector<HubNewsVM>>();
    ctor.Bind("hub_captures", &hubCaptures_);
    ctor.Bind("hub_capture_count", &hubCaptureCount_);
    ctor.Bind("hub_has_captures", &hubHasCaptures_);
    ctor.Bind("hub_news", &hubNews_);
    ctor.Bind("hub_has_news", &hubHasNews_);
    ctor.BindEventCallback("open_captures", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
        const auto it = hubCaptureCache_.find(current_.id);
        if (it != hubCaptureCache_.end() && !it->second.folder.empty() && openFolder_) {
            openFolder_(it->second.folder);
        }
    });
    ctor.BindEventCallback("open_game_news", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
        if (!args.empty() && openNewsLink_ && !openNewsLink_(args[0].Get<Rml::String>())) {
            playSound("ui/deny.wav");
        }
    });
    ctor.Bind("news_open", &newsOpen_);
    ctor.Bind("news_loading", &newsLoading_);
    ctor.Bind("news_filter", &newsFilter_);
    ctor.Bind("news_status", &newsStatus_);
    ctor.Bind("news_categories", &newsCategories_);
    ctor.Bind("news_items", &newsItems_);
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
    ctor.Bind("menu_running", &menuRunning_);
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
    ctor.Bind("grid_view", &gridView_);
    ctor.Bind("row_view", &rowView_);
    ctor.Bind("status", &status_);
    ctor.Bind("running_id", &runningId_);
    ctor.Bind("running_name", &runningName_);
    ctor.BindEventCallback("quit_game", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) { quitGame(); });
    ctor.BindEventCallback("resume", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) { resumeGame(); });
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
        if (const auto layout = homeLayoutFromKey(args.empty() ? "" : args[0].Get<Rml::String>());
            layout && *layout != layout_) {
            setLayout(*layout);
        }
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
    ctor.BindEventCallback("toggle_news", &HomeViewModel::onToggleNews, this);
    ctor.BindEventCallback("close_news", &HomeViewModel::onCloseNews, this);
    ctor.BindEventCallback("set_news_filter", &HomeViewModel::onSetNewsFilter, this);
    ctor.BindEventCallback("refresh_news", &HomeViewModel::onRefreshNews, this);
    ctor.BindEventCallback("open_news", &HomeViewModel::onOpenNews, this);
    ctor.BindEventCallback("save_news", &HomeViewModel::onSaveNews, this);
    ctor.BindEventCallback("dismiss_news", &HomeViewModel::onDismissNews, this);
    ctor.BindEventCallback("read_news", &HomeViewModel::onReadNews, this);
    ctor.BindEventCallback("open_news_page", &HomeViewModel::onOpenNewsPage, this);
    ctor.BindEventCallback("news_stop", [](Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList&) {
        event.StopPropagation();
    });
    // A press inside the menu must not reach the body (which closes the menu).
    ctor.BindEventCallback("menu_stop", [](Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList&) {
        event.StopPropagation();
    });
    ctor.BindEventCallback("body_mouse", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
        closeMenu();
        closeSortMenu();
        if (newsOpen_) {
            newsOpen_ = false;
            model_.DirtyVariable("news_open");
        }
    });
    ctor.BindEventCallback("new_collection_blur", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
        stopAddingCollection();
    });
    ctor.BindEventCallback("new_collection_key", &HomeViewModel::onNewCollectionKey, this);
    model_ = ctor.GetModelHandle();
    searchPlaceholder_ = tr_.tr("nav.search");
    newCollectionPlaceholder_ = tr_.tr("home.new_collection");
    newsCategories_ = {{"all", tr_.tr("news.category.all")},
                       {"gaming", tr_.tr("news.category.gaming")},
                       {"hardware", tr_.tr("news.category.hardware")},
                       {"comics", tr_.tr("news.category.comics")},
                       {"anime", tr_.tr("news.category.anime")},
                       {"films", tr_.tr("news.category.films")},
                       {"tech", tr_.tr("news.category.tech")},
                       {"geek", tr_.tr("news.category.geek")},
                       {"benchmarks", tr_.tr("news.category.benchmarks")},
    };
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
    hubAsked_.clear(); // a new capture or news may be there: asked again when shown
    readCollections();
    rebuildList(current_.id);
}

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
        games_.push_back(GameCardVM{g.id, shown, tr_.tr("platform." + std::string(toKey(g.platform))), tag,
                                    std::to_string(hours) + " h", g.needsUpdate, g.favorite, !cover.empty(),
                                    cardDecorator(g.id, cover),
                                    cardReflection(!cover.empty(), reflectionLookup_ ? reflectionLookup_(g.id) : std::string(),
                                                   colorsFor(g.id, tintLookup_ ? tintLookup_(g.id) : std::nullopt)),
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
    showCurrentColour(ambientSeconds(animationLevel_));
    if (layout_ != HomeLayout::Carousel && view_ != nullptr) {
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
        showBehind(0.0F);
    } else {
        const int ticket = ++backdropTicket_;
        view_->later(kBackdropRest, [this, ticket, seconds] {
            if (ticket == backdropTicket_ && view_ != nullptr) {
                showBehind(seconds);
            }
        });
    }
    if (current_.id == shownColourOf_) {
        return;
    }
    shownColourOf_ = current_.id;
    view_->showAmbient(colorsFor(current_.id, tintLookup_ ? tintLookup_(current_.id) : std::nullopt).accent, seconds);
}

void HomeViewModel::showBehind(float seconds) {
    if (view_ == nullptr) {
        return;
    }
    const bool row = layout_ == HomeLayout::Row;
    view_->showBackdrop(currentBackdrop(), seconds);
    view_->showZone(row && zoneLookup_ && !current_.id.empty() ? zoneLookup_(current_.id) : std::string(), seconds);
    if (row) {
        requestHub(current_.id); // its captures and news, once per game
    }
}

std::string HomeViewModel::currentBackdrop() const {
    // The Row view has its own zone, over the player's wallpaper.
    return layout_ != HomeLayout::Row && backdropOn_ && bannerLookup_ && !current_.id.empty() ? bannerLookup_(current_.id) : std::string();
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
    if (rowView_) {
        return; // the Row view has no info panel
    }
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
    showBehind(ambientSeconds(animationLevel_));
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
                  : result.noWindow       ? tr_.tr("home.no_game_window")
                  : result.alreadyRunning ? tr_.tr("home.already_running")
                  : result.heldBack       ? Rml::String() // the player is being asked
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

void HomeViewModel::readCollections() {
    chips_.clear();
    if (storage_ != nullptr) {
        for (const auto& c : storage_->collections()) {
            chips_.push_back(FilterChipVM{toKey(HomeFilter{HomeFilterKind::Collection, c.id}), c.name});
        }
    }
    hiddenCount_ = static_cast<int>(library_.games({.showHidden = true}).size());
    // The chosen collection was deleted, or nothing is hidden any more: back to All.
    const bool gone = (filter_.kind == HomeFilterKind::Collection &&
                       std::ranges::find(chips_, toKey(filter_), &FilterChipVM::key) == chips_.end()) ||
                      (filter_.kind == HomeFilterKind::Hidden && hiddenCount_ == 0);
    if (gone) {
        filter_ = {};
        filterKey_ = "all";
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
    return !gridView_ || view_ == nullptr || selected_ < view_->gridColumns();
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

void HomeViewModel::setNewsItems(std::vector<NewsItem> items, bool loading, bool failed) {
    newsData_ = std::move(items);
    newsLoading_ = loading;
    newsLoadedOnce_ = true;
    newsStatus_ = failed ? tr_.tr("news.refresh_failed")
                         : (newsData_.empty() && !loading ? tr_.tr("news.empty") : Rml::String());
    rebuildNewsItems();
    if (model_) {
        model_.DirtyVariable("news_loading");
        model_.DirtyVariable("news_status");
        model_.DirtyVariable("news_items");
    }
}

void HomeViewModel::setNewsImage(const std::string& url, const std::string& path) {
    const auto item = std::ranges::find(newsData_, url, &NewsItem::url);
    if (item == newsData_.end()) {
        return;
    }
    item->imagePath = path;
    rebuildNewsItems();
    if (model_) {
        model_.DirtyVariable("news_items");
    }
}

void HomeViewModel::setNewsLoading(bool loading) {
    if (newsLoading_ == loading) {
        return;
    }
    newsLoading_ = loading;
    if (loading) {
        newsStatus_.clear();
    }
    if (model_) {
        model_.DirtyVariable("news_loading");
        model_.DirtyVariable("news_status");
    }
}

void HomeViewModel::rebuildNewsItems() {
    newsItems_.clear();
    constexpr std::size_t kMaxVisible = 7;
    for (const auto& item : newsData_) {
        if (item.dismissed || (newsFilter_ != "all" &&
            std::ranges::none_of(item.categories, [this](NewsCategory category) {
                return newsCategoryKey(category) == newsFilter_;
            }))) {
            continue;
        }
        newsItems_.push_back(
            NewsArticleVM{item.title, item.source, item.published, item.language == "fr" ? "FR" : "EN", item.url,
                          imageDecorator(item.imagePath), item.saved, item.read});
        if (newsItems_.size() == kMaxVisible) {
            break;
        }
    }
}

void HomeViewModel::onToggleNews(Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList&) {
    event.StopPropagation();
    newsOpen_ = !newsOpen_;
    playSound("ui/tap.wav");
    model_.DirtyVariable("news_open");
    if (newsOpen_) {
        if (!newsLoadedOnce_ && loadNews_) {
            newsLoadedOnce_ = true;
            setNewsLoading(true);
            loadNews_();
        } else if (!newsLoadedOnce_) {
            newsLoadedOnce_ = true;
            newsStatus_ = tr_.tr("news.demo");
            model_.DirtyVariable("news_status");
        }
        if (refreshNews_) {
            setNewsLoading(true);
            refreshNews_();
        }
    }
}

void HomeViewModel::onCloseNews(Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList&) {
    event.StopPropagation();
    closeNews();
}

bool HomeViewModel::closeNews() {
    if (!newsOpen_) {
        return false;
    }
    newsOpen_ = false;
    model_.DirtyVariable("news_open");
    return true;
}

void HomeViewModel::onSetNewsFilter(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    if (args.empty()) {
        return;
    }
    const Rml::String key = args[0].Get<Rml::String>();
    if (std::ranges::find(newsCategories_, key, &NewsCategoryVM::key) == newsCategories_.end() ||
        key == newsFilter_) {
        return;
    }
    newsFilter_ = key;
    rebuildNewsItems();
    model_.DirtyVariable("news_filter");
    model_.DirtyVariable("news_items");
}

void HomeViewModel::onRefreshNews(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    if (newsLoading_) {
        return;
    }
    if (refreshNews_) {
        setNewsLoading(true);
        refreshNews_();
    }
}

void HomeViewModel::onOpenNews(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    if (args.empty() || !openNewsLink_) {
        return;
    }
    if (!openNewsLink_(args[0].Get<Rml::String>())) {
        newsStatus_ = tr_.tr("news.open_failed");
        model_.DirtyVariable("news_status");
    }
}

void HomeViewModel::onSaveNews(Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList& args) {
    event.StopPropagation();
    if (args.empty() || !newsArticleAction_) {
        return;
    }
    const std::string url = args[0].Get<Rml::String>();
    if (!newsArticleAction_(url, NewsArticleAction::ToggleSaved)) {
        newsStatus_ = tr_.tr("news.action_failed");
        model_.DirtyVariable("news_status");
        return;
    }
    if (const auto item = std::ranges::find(newsData_, url, &NewsItem::url); item != newsData_.end()) {
        item->saved = !item->saved;
        if (item->saved) {
            item->dismissed = false;
        }
    }
    rebuildNewsItems();
    model_.DirtyVariable("news_items");
}

void HomeViewModel::onDismissNews(Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList& args) {
    event.StopPropagation();
    if (args.empty() || !newsArticleAction_) {
        return;
    }
    const std::string url = args[0].Get<Rml::String>();
    if (!newsArticleAction_(url, NewsArticleAction::NotInterested)) {
        newsStatus_ = tr_.tr("news.action_failed");
        model_.DirtyVariable("news_status");
        return;
    }
    if (const auto item = std::ranges::find(newsData_, url, &NewsItem::url); item != newsData_.end()) {
        item->dismissed = true;
        item->saved = false;
    }
    rebuildNewsItems();
    model_.DirtyVariable("news_items");
}

void HomeViewModel::onReadNews(Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList& args) {
    event.StopPropagation();
    if (args.empty() || !newsArticleAction_ || !openNewsLink_) {
        return;
    }
    const std::string url = args[0].Get<Rml::String>();
    if (!newsArticleAction_(url, NewsArticleAction::MarkRead)) {
        newsStatus_ = tr_.tr("news.action_failed");
        model_.DirtyVariable("news_status");
        return;
    }
    if (const auto item = std::ranges::find(newsData_, url, &NewsItem::url); item != newsData_.end()) {
        item->read = true;
    }
    rebuildNewsItems();
    model_.DirtyVariable("news_items");
    if (!openNewsLink_(url)) {
        newsStatus_ = tr_.tr("news.open_failed");
        model_.DirtyVariable("news_status");
    }
}

void HomeViewModel::onOpenNewsPage(Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList&) {
    event.StopPropagation();
    if (navigator_ != nullptr) {
        if (view_ != nullptr) {
            view_->afterNextUpdate([navigator = navigator_] { navigator->show(Screen::ActuGeek); });
        } else {
            navigator_->show(Screen::ActuGeek);
        }
    }
}

void HomeViewModel::showFilter(const std::string& key) {
    readCollections();
    setFilter(parseHomeFilter(key));
}

void HomeViewModel::onSetFilter(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    setFilter(parseHomeFilter(args.empty() ? "all" : args[0].Get<Rml::String>()));
}

void HomeViewModel::onStartNewCollection(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    if (storage_ == nullptr) {
        return;
    }
    addingCollection_ = true;
    model_.DirtyVariable("adding_collection");
    if (view_ != nullptr) {
        view_->focusNewCollection();
    }
}

void HomeViewModel::stopAddingCollection() {
    if (!addingCollection_) {
        return;
    }
    addingCollection_ = false;
    newName_.clear();
    model_.DirtyVariable("adding_collection");
    model_.DirtyVariable("new_name");
}

void HomeViewModel::createCollection() {
    // The box sends a change event at every letter: the collection is created on Enter only.
    Rml::String name = newName_;
    while (!name.empty() && name.back() == ' ') {
        name.pop_back();
    }
    stopAddingCollection();
    if (name.empty() || storage_ == nullptr) {
        return;
    }
    const auto created = storage_->createCollection(name);
    readCollections();
    setFilter(HomeFilter{HomeFilterKind::Collection, created.id});
}

void HomeViewModel::onDeleteCollection(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    // Two clicks: the first one asks "Delete?", the second deletes the list (the games stay).
    const Rml::String key = args.empty() ? Rml::String() : args[0].Get<Rml::String>();
    const HomeFilter filter = parseHomeFilter(key);
    if (filter.kind != HomeFilterKind::Collection || storage_ == nullptr) {
        return;
    }
    if (confirmDelete_ != key) {
        confirmDelete_ = key;
        model_.DirtyVariable("confirm_delete");
        return;
    }
    confirmDelete_.clear();
    storage_->deleteCollection(filter.collection);
    readCollections(); // the filter goes back to All
    setFilter(filter_);
}

void HomeViewModel::onNewCollectionKey(Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList& args) {
    const int key = args.empty() ? Rml::Input::KI_UNKNOWN : args[0].Get<int>(Rml::Input::KI_UNKNOWN);
    if (key == Rml::Input::KI_ESCAPE) {
        stopAddingCollection();
        event.StopPropagation();
    } else if (key == Rml::Input::KI_RETURN || key == Rml::Input::KI_NUMPADENTER) {
        createCollection();
        event.StopPropagation();
    }
}

void HomeViewModel::onCardMouse(Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList& args) {
    // card_mouse(i, ev.button, ev.mouse_x, ev.mouse_y): button 1 is the right button.
    if (args.size() < 4 || args[1].Get<int>(0) != 1) {
        return;
    }
    const int index = args[0].Get<int>(-1);
    if (index < 0 || index >= static_cast<int>(list_.size())) {
        return;
    }
    select(index);
    openMenu(index, args[2].Get<float>(0.0F), args[3].Get<float>(0.0F), false);
    event.StopPropagation(); // the body would close it at once
}

void HomeViewModel::openMenu(int index, float x, float y, bool atSelectedCard) {
    menuGame_ = list_[static_cast<std::size_t>(index)];
    menuName_ = menuGame_.name;
    menuFavorite_ = menuGame_.favorite;
    menuHidden_ = menuGame_.hidden;
    menuRunning_ = !runningId_.empty() && menuGame_.id == runningId_;
    menuHasFolder_ = !menuGame_.installDir.empty() && openFolder_ != nullptr;
    menuCollections_.clear();
    menuCollectionIds_.clear();
    if (storage_ != nullptr) {
        for (const auto& c : storage_->collections()) {
            const auto members = storage_->gamesInCollection(c.id);
            menuCollections_.push_back(MenuCollectionVM{static_cast<int>(menuCollections_.size()), c.name,
                                                        std::ranges::find(members, menuGame_.id) != members.end()});
            menuCollectionIds_.push_back(c.id);
        }
    }
    menuOpen_ = true;
    playSound("ui/open.ogg");
    model_.DirtyAllVariables();
    if (view_ != nullptr) {
        view_->placeMenu(x, y, atSelectedCard);
    }
}

void HomeViewModel::closeMenu() {
    if (!menuOpen_) {
        return;
    }
    menuOpen_ = false;
    model_.DirtyVariable("menu_open");
}

void HomeViewModel::onMenuAction(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    const Rml::String action = args.empty() ? Rml::String() : args[0].Get<Rml::String>();
    const Game game = menuGame_;
    closeMenu();
    if (action == "play") {
        const auto it = std::ranges::find(list_, game.id, &Game::id);
        if (it != list_.end()) {
            play(static_cast<int>(it - list_.begin()));
        }
    } else if (action == "quit") {
        if (game.id == runningId_) { // it may have ended while the menu was open
            quitGame();
        }
    } else if (action == "page") {
        if (navigator_ != nullptr) {
            navigator_->openGame(game.id);
        }
    } else if (action == "favorite") {
        library_.setFavorite(game.id, !game.favorite);
        rebuildList(current_.id);
    } else if (action == "hide") {
        playSound("ui/switch.wav");
        library_.setHidden(game.id, !game.hidden);
        refresh(); // the game leaves (or comes back to) the list, the "Hidden" count changes
    } else if (action == "folder") {
        if (openFolder_ && !game.installDir.empty()) {
            openFolder_(game.installDir);
        }
    }
}

void HomeViewModel::onMenuCollection(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    // The menu stays open: several collections can be ticked in a row.
    const int i = args.empty() ? -1 : args[0].Get<int>(-1);
    if (i < 0 || i >= static_cast<int>(menuCollections_.size()) || storage_ == nullptr) {
        return;
    }
    auto& line = menuCollections_[static_cast<std::size_t>(i)];
    const auto id = menuCollectionIds_[static_cast<std::size_t>(i)];
    if (line.member) {
        storage_->removeFromCollection(id, menuGame_.id);
    } else {
        storage_->addToCollection(id, menuGame_.id);
    }
    line.member = !line.member;
    playSound("ui/switch.wav");
    model_.DirtyVariable("menu_collections");
    if (filter_.kind == HomeFilterKind::Collection) {
        rebuildList(current_.id); // the shown collection changed
    }
}

void HomeViewModel::onDragStart(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    closeMenu();
    dragFrom_ = canDrag_ ? argIndex(args) : -1;
    if (dragFrom_ >= 0 && !settling_) {
        settling_ = true; // no card transition from now until the cards are back in place
        model_.DirtyVariable("settling");
    }
}

void HomeViewModel::onDragOver(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    // The card under the mouse is outlined (drag_over(-1) when the mouse leaves a card).
    const int target = dragFrom_ < 0 ? -1 : argIndex(args);
    if (target != dropTarget_) {
        dropTarget_ = target == dragFrom_ ? -1 : target;
        model_.DirtyVariable("drop_target");
    }
}

void HomeViewModel::onDragDrop(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    const int target = argIndex(args);
    const int from = dragFrom_;
    dragFrom_ = -1;
    dropTarget_ = -1;
    model_.DirtyVariable("drop_target");
    if (from < 0 || target < 0 || from == target || from >= static_cast<int>(list_.size()) ||
        target >= static_cast<int>(list_.size())) {
        return;
    }
    // Applied at the end of the drag (onDragEnd), which comes right after the drop.
    pendingMove_ = std::make_pair(list_[static_cast<std::size_t>(from)].id, list_[static_cast<std::size_t>(target)].id);
}

void HomeViewModel::onDragEnd(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    dragFrom_ = -1;
    if (dropTarget_ != -1) {
        dropTarget_ = -1;
        model_.DirtyVariable("drop_target");
    }
    // The new order (when the card was dropped on another one), then the card transitions back
    // on. The view runs both after the next update and makes every card glide to its place.
    std::function<void()> reorder;
    if (pendingMove_) {
        reorder = [this, move = *pendingMove_] {
            library_.moveToPlaceOf(move.first, move.second);
            playSound("ui/arrange.wav");
            rebuildList(move.first); // the moved game stays selected, at its new place
        };
        pendingMove_.reset();
    }
    const auto settled = [this] {
        if (settling_) {
            settling_ = false;
            model_.DirtyVariable("settling");
        }
    };
    if (view_ != nullptr) {
        view_->glideAfterDrop(std::move(reorder), settled);
    } else {
        if (reorder) {
            reorder();
        }
        settled();
    }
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

void HomeViewModel::setRunningGame(const GameId& id) {
    const auto game = library_.find(id);
    runningId_ = id;
    runningName_ = game ? game->name : Rml::String();
    status_.clear(); // "Launching…" is over
    if (model_) {
        model_.DirtyVariable("running_id");
        model_.DirtyVariable("running_name");
        model_.DirtyVariable("status");
    }
}

void HomeViewModel::selectGame(const GameId& id) {
    const auto it = std::ranges::find(games_, id, &GameCardVM::id);
    if (it != games_.end()) {
        select(static_cast<int>(it - games_.begin()));
        if (view_ != nullptr) {
            view_->revealSelected();
        }
    }
}

void HomeViewModel::quitGame() {
    if (!runningId_.empty() && quitGame_) {
        quitGame_(runningId_);
    }
}

void HomeViewModel::resumeGame() {
    if (runningId_.empty() || launch_.resume(runningId_)) {
        return;
    }
    playSound("ui/deny.wav");
    status_ = tr_.tr("home.no_game_window");
    model_.DirtyVariable("status");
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
    // A run through the games (a held key, or the controller's D-pad held: one move every 170 ms,
    // slow enough for the normal motion of the cards): the tiles of the Row keep one size.
    const bool running = since < std::chrono::milliseconds(250);
    lastMove_ = now;
    if (repeating != fast_) {
        fast_ = repeating;
        model_.DirtyVariable("fast");
    }
    if (running != running_) {
        running_ = running;
        model_.DirtyVariable("running");
    }
    moveSelection(delta);
    if (running_ && view_ != nullptr) {
        const int ticket = ++fastTicket_;
        view_->later(0.3F, [this, ticket] { // released: back to the normal motion
            if (ticket != fastTicket_ || !running_) {
                return;
            }
            running_ = false;
            model_.DirtyVariable("running"); // the game where the run stopped grows
            if (fast_) {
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
    if (layout_ != HomeLayout::Carousel && view_ != nullptr) {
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
        if (gridView_ && !searchOpen_ && view_ != nullptr) {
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

void HomeViewModel::onRoll(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) { rollDice(); }

void HomeViewModel::rollDice() {
    const int count = static_cast<int>(games_.size());
    const int moves = diceMoves(count, static_cast<unsigned>(random_()));
    if (rolling_ || moves == 0) {
        return;
    }
    closeMenu();
    closeSortMenu();
    picked_ = false;
    playSound("ui/dice.wav");
    model_.DirtyVariable("picked");
    const int ticket = ++rollTicket_;
    if (view_ == nullptr || animationLevel_ == AnimationLevel::None) {
        // Nothing moves on screen: the dice gives its answer at once, without glow nor message
        // (no frame would come to take them away).
        select((selected_ + moves) % count);
        return;
    }
    // The dice icon spins during the whole roll (home.rcss): frames keep coming, so each
    // move happens on time.
    rolling_ = true;
    model_.DirtyVariable("rolling");
    for (int move = 1; move <= moves; ++move) {
        view_->later(static_cast<float>(diceMoveTime(move, moves)), [this, ticket, move, moves] {
            if (ticket != rollTicket_ || games_.empty()) {
                return; // a newer roll, or the list changed meanwhile
            }
            select((selected_ + 1) % static_cast<int>(games_.size()));
            if (move == moves) {
                diceDone();
            }
        });
    }
}

void HomeViewModel::diceDone() {
    // The chosen card glows twice (home.rcss) and a message says which game it is.
    rolling_ = false;
    picked_ = true;
    model_.DirtyVariable("rolling");
    model_.DirtyVariable("picked");
    playSound("ui/enter.wav");
    showToast(tr_.tr("home.dice_chose") + " " + current_.name + tr_.tr("home.dice_enjoy"));
    const int ticket = rollTicket_;
    if (view_ != nullptr) {
        view_->later(2.2F, [this, ticket] {
            if (ticket == rollTicket_ && picked_) {
                picked_ = false;
                model_.DirtyVariable("picked");
            }
        });
    }
}

void HomeViewModel::showToast(const Rml::String& text) {
    toast_ = text;
    model_.DirtyVariable("toast");
    const int ticket = ++toastTicket_;
    if (view_ != nullptr) {
        // The toast fades out by itself (its animation keeps frames coming until then).
        view_->later(2.8F, [this, ticket] {
            if (ticket == toastTicket_) {
                toast_.clear();
                model_.DirtyVariable("toast");
            }
        });
    }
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
        sheet.lastAgo = ago(last->end);
        const Units units{tr_.tr("units.hour"), tr_.tr("units.minute"), tr_.tr("units.gigabyte"), tr_.tr("units.megabyte")};
        sheet.lastDuration = fillValue(tr_.tr("hub.played_for"), "duration", formatDuration(last->duration(), units));
        if (last->averageFps) {
            sheet.fps = std::format("{:.0f}", *last->averageFps);
            sheet.steady = steadyFrames(*last->averageFps, last->onePercentLowFps);
            sheet.lastFps = fillValue(tr_.tr("hub.fps_average"), "fps", sheet.fps);
        }
    } else {
        sheet.last = tr_.tr("game.never");
        sheet.lastAgo = tr_.tr("game.never");
    }
    // Copies of the saves (the newest first or not: the latest date is looked for).
    if (storage_ != nullptr) {
        const auto copies = storage_->saveCopiesFor(game.id);
        if (copies.empty()) {
            sheet.saves = tr_.tr("hub.no_copy");
        } else {
            sheet.saves = fillValue(tr_.tr(copies.size() == 1 ? "hub.one_copy" : "hub.copies"), "count",
                                    std::to_string(copies.size()));
            auto newest = copies.front().createdAt;
            for (const auto& copy : copies) {
                newest = std::max(newest, copy.createdAt);
            }
            sheet.lastSave = fillValue(tr_.tr("hub.latest_copy"), "when", ago(newest));
        }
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
    showHub();
}

std::string HomeViewModel::ago(std::chrono::system_clock::time_point when) const {
    const int days = daysBetween(when, Clock::now());
    return days <= 0 ? tr_.tr("hub.today") : fillValue(tr_.tr("hub.days_ago"), "days", std::to_string(days));
}

void HomeViewModel::requestHub(const GameId& id) {
    if (!hubRequest_ || hubAsked_.contains(id)) {
        return;
    }
    if (const auto game = library_.find(id)) {
        hubAsked_[id] = true;
        hubRequest_(*game);
    }
}

void HomeViewModel::setHubCaptures(const GameId& id, std::vector<std::string> thumbnailsUtf8, std::size_t total,
                                   std::filesystem::path folder) {
    hubCaptureCache_[id] = HubCaptures{std::move(thumbnailsUtf8), total, std::move(folder)};
    if (id == current_.id) {
        showHub();
    }
}

void HomeViewModel::setHubNews(const GameId& id, std::vector<HubNewsLine> news) {
    hubNewsCache_[id] = std::move(news);
    if (id == current_.id) {
        showHub();
    }
}

void HomeViewModel::showHub() {
    hubCaptures_.clear();
    hubNews_.clear();
    hubCaptureCount_.clear();
    if (const auto it = hubCaptureCache_.find(current_.id); it != hubCaptureCache_.end()) {
        for (const auto& file : it->second.thumbnails) {
            hubCaptures_.push_back(HubCaptureVM{cardDecorator(current_.id, file)});
        }
        hubCaptureCount_ = fillValue(tr_.tr(it->second.total == 1 ? "hub.one_capture" : "hub.capture_count"), "count",
                                     std::to_string(it->second.total));
    }
    if (const auto it = hubNewsCache_.find(current_.id); it != hubNewsCache_.end()) {
        for (std::size_t i = 0; i < it->second.size() && i < 2; ++i) {
            const auto& line = it->second[i];
            hubNews_.push_back(HubNewsVM{line.title, line.date.time_since_epoch().count() == 0 ? Rml::String() : ago(line.date),
                                         line.url});
        }
    }
    hubHasCaptures_ = !hubCaptures_.empty();
    hubHasNews_ = !hubNews_.empty();
    if (model_) {
        for (const char* name : {"hub_captures", "hub_capture_count", "hub_has_captures", "hub_news", "hub_has_news"}) {
            model_.DirtyVariable(name);
        }
    }
}

void HomeViewModel::onToggleView(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    toggleView();
}

void HomeViewModel::toggleView() { setLayout(nextHomeLayout(layout_)); }

void HomeViewModel::setLayout(HomeLayout layout) {
    layout_ = layout;
    gridView_ = layout == HomeLayout::Grid;
    rowView_ = layout == HomeLayout::Row;
    playSound("ui/switch.wav");
    if (layout != HomeLayout::Carousel && view_ != nullptr) {
        view_->revealSelected();
    }
    ++backdropTicket_; // a picture waiting was for the layout before
    showBehind(ambientSeconds(animationLevel_));
    model_.DirtyVariable("grid_view");
    model_.DirtyVariable("row_view");
}

} // namespace hurbex
