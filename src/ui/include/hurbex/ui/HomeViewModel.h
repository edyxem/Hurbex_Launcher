#pragma once
// Modèle de vue de l'accueil (ui/screens/home.rml) : la liste des jeux affichés,
// le jeu choisi, et les actions (jouer, favori, changer de vue).
// Il ne contient AUCUNE règle métier : il transforme les données des services
// en données d'écran, et transmet les actions aux services.
//
// Keyboard (A2): Left/Right move the selection, Enter plays, V switches carousel/grid,
// Home/End go to the first/last game, a letter jumps to the first game starting with it,
// "/" opens the search and Esc closes it, R rolls the dice. Sorting, letter jump and search
// are computed by the library service (LibraryQuery.h), not here.

#include "hurbex/launch/LaunchService.h"
#include "hurbex/core/News.h"
#include "hurbex/library/GameSettings.h"
#include "hurbex/library/LibraryQuery.h"
#include "hurbex/library/LibraryService.h"
#include "hurbex/sessions/SessionService.h"
#include "hurbex/ui/AnimationLevel.h"
#include "hurbex/core/ports/IStorage.h"
#include "hurbex/ui/GameColor.h"
#include "hurbex/ui/GameInfo.h"
#include "hurbex/ui/HomeFilter.h"
#include "hurbex/ui/HomeLayout.h"
#include "hurbex/ui/HomeSheet.h"
#include "hurbex/ui/Navigator.h"
#include "hurbex/ui/Translator.h"

#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Types.h>

#include <chrono>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <utility>
#include <random>
#include <string>
#include <vector>

namespace Rml {
class Context;
}

namespace hurbex {

// Une carte de jeu telle que l'écran la voit (que des textes et des booléens).
struct GameCardVM {
    Rml::String id;
    Rml::String name;
    Rml::String platform;  // nom traduit (« Steam », « Dossier local »)
    Rml::String tag;       // short platform label on the card ("STEAM", "LOCAL")
    Rml::String playtime;  // « 12 h »
    bool needsUpdate = false;
    bool favorite = false;
    bool hasCover = false; // a cover picture is shown: the name is not written on the card
    Rml::String art;       // card gradient in the game's colour (RCSS decorator)
    Rml::String reflection; // the card's reflection on the floor: its cover upside down, or its dark colour
    Rml::String sub;        // line under a grid tile: "78 H · 3 D", or "NEVER PLAYED"
};

// One letter of the index beside the grid (sort A to Z).
struct LetterVM {
    Rml::String letter;  // "a"
    Rml::String shown;   // "A"
    bool has = false;    // a game starts with it (the letter can be clicked)
};

// A genre tag of the sheet ("PLATFORM"). Its own type: RmlUi shares the registered types of all
// the screens, and each type may be registered once only.
struct SheetGenreVM {
    Rml::String text;
};

// The summary sheet on the left of the home screen: what Hurbex knows about the chosen game.
struct HomeSheetVM {
    Rml::String hours;     // "78"
    Rml::String sessions;  // "32"
    Rml::String last;      // "3 d", "today", "never"
    Rml::String note;      // "Where I was" note (empty = none)
    Rml::String fps;       // average frame rate of the last session ("73"), empty = not measured
    bool steady = true;    // the last session had no big stutters (HomeSheet.h)
    Rml::String description;            // short description (IGDB), empty when unknown
    std::vector<SheetGenreVM> genres;   // "PLATFORM", "ADVENTURE" (two at most)
    // The hub of the Row view (activity cards), in words ready to show.
    Rml::String lastAgo;       // "3 days ago", "today", "never"
    Rml::String lastDuration;  // "1 h 40 min played", empty when never played
    Rml::String lastFps;       // "94 FPS on average", empty when not measured
    Rml::String saves;         // "3 copies", "No copy yet"
    Rml::String lastSave;      // "latest 2 days ago", empty when none
};

// One choice of the sort menu.
struct SortOptionVM {
    Rml::String key;   // "recent", "time", "az", "layout"
    Rml::String name;  // translated
};

// What the view-model asks from the View (implemented by HomeView).
class IHomeView {
public:
    virtual ~IHomeView() = default;
    // The ambient background takes the colour of the selected game.
    virtual void showAmbient(Rgb colour, float seconds) = 0;
    // The selected game's banner behind everything (mockup screen LogoKeyArt), faded in over
    // `seconds`; "" = no picture (the colour alone).
    virtual void showBackdrop(const std::string& bannerUtf8, float seconds) = 0;
    // Row view: the chosen game's picture in its zone, fading into the wallpaper; "" = none.
    virtual void showZone(const std::string& pictureUtf8, float seconds) = 0;
    // Scrolls the grid (or the row) so that the selected card is visible.
    virtual void revealSelected() = 0;
    // Gives (true) or removes (false) the keyboard focus to the search box.
    virtual void focusSearch(bool focus) = 0;
    // Gives the keyboard focus to the "new collection" box (once it exists).
    virtual void focusNewCollection() = 0;
    // Places the right-click menu at (x, y) in pixels, or next to the selected card,
    // kept inside the window (MenuPlacement.h).
    virtual void placeMenu(float x, float y, bool atSelectedCard) = 0;
    // Runs `work` after the next update of the screen, outside any RmlUi event (a drop
    // must not rebuild the cards while RmlUi is still finishing the drag).
    virtual void afterNextUpdate(std::function<void()> work) = 0;
    // Runs `work` on the first frame drawn `seconds` from now. Frames are drawn only while
    // something moves on screen: use it while an animation runs (the spinning dice).
    virtual void later(float seconds, std::function<void()> work) = 0;
    // Number of cards on one row of the grid (it depends on the window width): Up and Down
    // move by one row. 1 when the grid is not shown.
    [[nodiscard]] virtual int gridColumns() const = 0;
    // End of a card drag. `reorder` (may be empty: dropped outside the cards) changes the order
    // of the games; `settled` turns the card transitions back on. The view runs both after the
    // next update, then makes every card glide from where it was to its new place.
    virtual void glideAfterDrop(std::function<void()> reorder, std::function<void()> settled) = 0;
};

// A collection line of the right-click menu (tick = the game is in it).
struct MenuCollectionVM {
    int index = 0;
    Rml::String name;
    bool member = false;
};

// A collection chip of the filter bar.
struct FilterChipVM {
    Rml::String key;  // "c:12"
    Rml::String name;
};

// The hub of the Row view: one capture of the chosen game (its thumbnail, an RCSS decorator).
struct HubCaptureVM {
    Rml::String image;
};

// The hub of the Row view: one news item of the chosen game.
struct HubNewsVM {
    Rml::String title;
    Rml::String date; // "3 days ago"
    Rml::String url;
};

// A news item given by src/app (Steam's API) to the hub.
struct HubNewsLine {
    std::string title;
    std::string url;
    std::chrono::system_clock::time_point date{};
};

struct NewsCategoryVM {
    Rml::String key;
    Rml::String label;
};

struct NewsArticleVM {
    Rml::String title;
    Rml::String source;
    Rml::String date;
    Rml::String language;
    Rml::String url;
    Rml::String image;
    bool saved = false;
    bool read = false;
};

class HomeViewModel {
public:
    HomeViewModel(LibraryService& library, LaunchService& launch, SessionService& sessions, const Translator& tr);

    // Crée le data-model "home". À appeler AVANT de charger home.rml.
    bool bind(Rml::Context& context);

    // Relit la bibliothèque (après une analyse, une partie…) et met l'écran à jour.
    void refresh();
    // A game ended: the "Launching…" line of the sheet is out of date, the play time changed.
    void gameEnded();

    // Connects the View once home.rml is loaded (may stay null, e.g. before loading).
    void setView(IHomeView* view);
    // Navigation to the game page, and the per-game launch options (both optional).
    void setNavigator(INavigator* navigator) { navigator_ = navigator; }
    void setGameSettings(const GameSettings* settings) { settings_ = settings; }
    // Plays a UI sound ("ui/move.wav"…), set by src/app; optional.
    void setSound(std::function<void(const char*)> sound) { sound_ = std::move(sound); }
    // The player's collections (filter chips); optional.
    void setStorage(IStorage* storage) { storage_ = storage; }
    // Opens a game's folder in the Explorer (right-click menu); optional.
    void setOpenFolder(std::function<void(const std::filesystem::path&)> open) { openFolder_ = std::move(open); }
    // Cover chosen by the player for a game (UTF-8 path, empty = colour gradient); optional.
    void setCoverLookup(std::function<std::string(const GameId&)> lookup) { coverLookup_ = std::move(lookup); }
    // The reflection of each cover on the floor, drawn in advance (path, empty = not made yet).
    void setReflectionLookup(std::function<std::string(const GameId&)> lookup) { reflectionLookup_ = std::move(lookup); }
    // The tint of a game's cover (CoverTint.h): the ambient colour and the card reflection.
    void setTintLookup(std::function<std::optional<Rgb>(const GameId&)> lookup) { tintLookup_ = std::move(lookup); }
    // The hub of the Row view asks src/app for the chosen game's captures and news (slow: disk and
    // network); the answers come back with setHubCaptures / setHubNews, on the UI thread.
    void setHubRequest(std::function<void(const Game&)> request) { hubRequest_ = std::move(request); }
    void setHubCaptures(const GameId& id, std::vector<std::string> thumbnailsUtf8, std::size_t total,
                        std::filesystem::path folder);
    void setHubNews(const GameId& id, std::vector<HubNewsLine> news);
    // The banner file of a game (UTF-8, "" when it has none): the picture behind Home.
    void setBannerLookup(std::function<std::string(const GameId&)> lookup) { bannerLookup_ = std::move(lookup); }
    // The picture of the Row view's zone (UTF-8, "" = none).
    void setZoneLookup(std::function<std::string(const GameId&)> lookup) { zoneLookup_ = std::move(lookup); }
    // The "Game picture behind Home" setting (Settings > Look); on by default.
    void setBackdropEnabled(bool on);
    // Home's info panel (the sheet on the left): shown at start or not, without animation.
    void setSheetShown(bool shown);
    // Hides or shows it again (I, L3, the toolbar button): it slides out and the carousel takes
    // the whole width, or the other way round. The new state goes to the saver.
    void toggleSheet();
    // The game that runs now ("" = none): its card says so, its button becomes "Resume", and a
    // pill in the toolbar goes back to it.
    void setRunningGame(const GameId& id);
    [[nodiscard]] const GameId& runningGame() const { return runningId_; }
    // Chooses this game when it is in the list shown.
    void selectGame(const GameId& id);
    // Back to the running game; tells the player when its window cannot be found.
    void resumeGame();
    // "Close the game", on the running one: asks the player (SwitchGameViewModel).
    void setQuitGame(std::function<void(const GameId&)> quit) { quitGame_ = std::move(quit); }
    // The next view of the games: carousel, grid, row (V, R3).
    void toggleView();
    void setSheetSaver(std::function<void(bool shown)> save) { saveSheet_ = std::move(save); }
    // What Hurbex is busy with ("Scanning your games…"), shown in the toolbar; empty = nothing.
    void setActivity(const std::string& text);
    // For the controller (src/app): the game menu is open; the selected game is on the top row
    // (always in the carousel), so Up leaves the games for the toolbar.
    [[nodiscard]] bool menuOpen() const { return menuOpen_; }
    [[nodiscard]] bool atTopRow() const;
    [[nodiscard]] HomeLayout layout() const { return layout_; }
    // Circle / B: closes the news panel. False when it was not open.
    bool closeNews();
    // Description and genres found online (IGDB); optional.
    void setInfoLookup(std::function<GameInfo(const GameId&)> lookup) { infoLookup_ = std::move(lookup); }
    // Shows the list of all keyboard shortcuts (Settings, Shortcuts section); optional.
    void setOpenShortcuts(std::function<void()> open) { openShortcuts_ = std::move(open); }
    void setNewsActions(std::function<void()> load, std::function<void()> refresh,
                        std::function<bool(const std::string&)> openLink,
                        std::function<bool(const std::string&, NewsArticleAction)> articleAction) {
        loadNews_ = std::move(load);
        refreshNews_ = std::move(refresh);
        openNewsLink_ = std::move(openLink);
        newsArticleAction_ = std::move(articleAction);
    }
    void setNewsItems(std::vector<NewsItem> items, bool loading, bool failed);
    void setNewsLoading(bool loading);
    void setNewsImage(const std::string& url, const std::string& path);

    // Shows the games of this filter ("all", "favorites", "hidden", "c:12"), e.g. from Settings.
    void showFilter(const std::string& key);

    // Moves the selection by `delta` games (used by the keyboard and by the benchmark).
    void moveSelection(int delta);
    // An arrow key: like moveSelection, but a held key moves at a pace the cards can follow.
    void repeatMove(int delta);
    [[nodiscard]] int selectedIndex() const { return selected_; }
    [[nodiscard]] int gameCount() const { return static_cast<int>(games_.size()); }

    // The "animations" setting (read from the database by src/app at start-up).
    void setAnimationLevel(AnimationLevel level);
    [[nodiscard]] AnimationLevel animationLevel() const { return animationLevel_; }

private:
    void onPlay(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onSelect(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onToggleFavorite(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onToggleView(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onKeyDown(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args); // V, ←, →, Entrée
    void onTextInput(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args); // letters, "/"
    void onToggleSortMenu(Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList& args);
    void onSetSort(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onSearchFocus(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onSearchBlur(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onSearchChanged(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onSearchKey(Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList& args); // Esc, Enter, Up, Down
    void onOpenPage(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onShowScreen(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onSetFilter(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onStartNewCollection(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onDeleteCollection(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onCardMouse(Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList& args);
    void onMenuAction(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onMenuCollection(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onDragStart(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onDragOver(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onDragDrop(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onDragEnd(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onNewCollectionKey(Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList& args);
    void onRoll(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onMove(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onToggleNews(Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList& args);
    void onCloseNews(Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList& args);
    void onSetNewsFilter(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onRefreshNews(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onOpenNews(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onSaveNews(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onDismissNews(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onReadNews(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onOpenNewsPage(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);

    void play(int index);
    Rml::String runningId_, runningName_;
    bool menuRunning_ = false; // the card menu is the running game's
    void quitGame();
    std::function<void(const GameId&)> quitGame_;
    void select(int index);
    void setLayout(HomeLayout layout);
    void showBehind(float seconds); // the picture behind Home, for the layout shown
    void requestHub(const GameId& id);
    void showHub();
    [[nodiscard]] std::string ago(std::chrono::system_clock::time_point when) const;
    void openSearch();
    void closeSearch();
    void rebuildList(const GameId& keepSelected);
    void updateCurrent();
    void showCurrentColour(float seconds);
    void dirtySelection();
    void setFilter(const HomeFilter& filter);
    void readCollections();
    void createCollection();
    void openMenu(int index, float x, float y, bool atSelectedCard);
    void closeMenu();
    void stopAddingCollection();
    void closeSortMenu();
    void rollDice();
    void diceDone();
    void showToast(const Rml::String& text);
    [[nodiscard]] HomeSheetVM sheetFor(const Game& game);
    void rebuildNewsItems();

    LibraryService& library_;
    LaunchService& launch_;
    SessionService& sessions_;
    const Translator& tr_;

    Rml::DataModelHandle model_;
    std::vector<Game> list_;    // games shown, in display order (sorted and filtered)
    std::vector<GameCardVM> games_;
    GameStatsById stats_;       // playtime and last session of every game
    GameCardVM current_;        // copie du jeu choisi (affiché en grand)
    int selected_ = 0;
    HomeLayout layout_ = HomeLayout::Carousel; // V: carousel -> grid -> row
    bool gridView_ = false;     // layout_ == Grid, for the RML
    bool rowView_ = false;      // layout_ == Row, for the RML
    Rml::String status_;        // message bref (« Lancement de… »)
    LibrarySort sort_ = LibrarySort::MyLayout;
    Rml::String sortLabel_;     // translated name of the current sort
    Rml::String sortKey_;       // key of the current sort ("recent"…), to tick it in the menu
    std::vector<SortOptionVM> sortOptions_;
    bool sortOpen_ = false;     // the sort menu is open
    HomeSheetVM sheet_;         // summary of the chosen game
    std::map<GameId, HomeSheetVM> sheets_; // read once per game (sessions, note), until refresh()
    Rml::String counter_;       // "03 / 28"
    std::vector<LetterVM> letters_; // index beside the grid, A to Z
    bool showLetters_ = false;  // only with the A to Z sort
    // "Random" dice: it spins, moves the selection like a wheel, then the chosen card glows.
    bool rolling_ = false;
    bool picked_ = false;
    int rollTicket_ = 0;        // a new roll or a refresh cancels the steps of the previous one
    std::mt19937 random_{std::random_device{}()};
    Rml::String toast_;         // short message at the bottom ("The dice chose…")
    int toastTicket_ = 0;
    std::function<void()> openShortcuts_;
    std::function<void()> loadNews_;
    std::function<void()> refreshNews_;
    std::function<bool(const std::string&)> openNewsLink_;
    std::function<bool(const std::string&, NewsArticleAction)> newsArticleAction_;
    std::vector<NewsItem> newsData_;
    std::vector<NewsArticleVM> newsItems_;
    std::vector<NewsCategoryVM> newsCategories_;
    Rml::String newsFilter_ = "all";
    Rml::String newsStatus_;
    bool newsOpen_ = false;
    bool newsLoading_ = false;
    bool newsLoadedOnce_ = false;
    std::function<std::string(const GameId&)> coverLookup_;
    std::function<std::string(const GameId&)> reflectionLookup_;
    std::function<std::optional<Rgb>(const GameId&)> tintLookup_;
    std::function<std::string(const GameId&)> bannerLookup_;
    std::function<std::string(const GameId&)> zoneLookup_;
    bool backdropOn_ = true;
    int backdropTicket_ = 0; // the last background asked: an older one waiting is dropped
    [[nodiscard]] std::string currentBackdrop() const; // banner of the selected game, or ""
    std::function<GameInfo(const GameId&)> infoLookup_;
    Rml::String activity_;
    // Held arrow key (repeatMove): time of the last move, fast motion on, and its end.
    std::chrono::steady_clock::time_point lastMove_{};
    bool fast_ = false;
    bool running_ = false;      // a run through the games is going on: the Row's tiles keep one size
    int fastTicket_ = 0;
    KonamiCode konami_;      // easter egg: the Konami code toggles the retro mode
    bool retro_ = false;
    bool sheetOff_ = false;  // the panel slides out (class "off": margin and opacity, home.rcss)
    bool sheetGone_ = false; // then it leaves the layout (class "gone": no longer reachable)
    int sheetTicket_ = 0;    // the last toggle: an older one still waiting is dropped
    std::function<void(bool)> saveSheet_;
    bool skipLetter_ = false;
    bool searchOpen_ = false;
    Rml::String query_;         // text typed in the search box
    Rml::String searchPlaceholder_;
    AnimationLevel animationLevel_ = AnimationLevel::Full;
    Rml::String animations_ = "full"; // same, as text for the RML classes (anim-reduced, anim-none)
    IHomeView* view_ = nullptr;
    INavigator* navigator_ = nullptr;
    const GameSettings* settings_ = nullptr;
    IStorage* storage_ = nullptr;
    HomeFilter filter_;
    Rml::String filterKey_ = "all";
    std::vector<FilterChipVM> chips_;
    int hiddenCount_ = 0;
    bool addingCollection_ = false;
    Rml::String newName_;          // typed in the "new collection" box
    Rml::String confirmDelete_;    // key of the collection whose delete button was clicked once
    std::function<void(const std::filesystem::path&)> openFolder_;
    // Right-click menu.
    bool menuOpen_ = false, menuFavorite_ = false, menuHidden_ = false, menuHasFolder_ = false;
    Game menuGame_;
    Rml::String menuName_;
    std::vector<MenuCollectionVM> menuCollections_;
    std::vector<std::int64_t> menuCollectionIds_;
    // Drag and drop of the cards ("My layout" only).
    bool canDrag_ = false;
    int dragFrom_ = -1;
    int dropTarget_ = -1;
    std::optional<std::pair<GameId, GameId>> pendingMove_; // dropped: (moved game, the game whose place it takes)
    bool moveNote_ = false; // which of the two "move" notes plays next
    bool settling_ = false; // the cards were just reordered: no transition for one frame
    Rml::String newCollectionPlaceholder_;
    std::function<void(const char*)> sound_;
    void playSound(const char* name) const {
        if (sound_) {
            sound_(name);
        }
    }
    GameId shownColourOf_;      // game whose colour is currently on the ambient background
    // Hub of the Row view: captures and news of each game asked once (until refresh()).
    struct HubCaptures {
        std::vector<std::string> thumbnails;
        std::size_t total = 0;
        std::filesystem::path folder;
    };
    std::function<void(const Game&)> hubRequest_;
    std::map<GameId, HubCaptures> hubCaptureCache_;
    std::map<GameId, std::vector<HubNewsLine>> hubNewsCache_;
    std::map<GameId, bool> hubAsked_;
    std::vector<HubCaptureVM> hubCaptures_;
    std::vector<HubNewsVM> hubNews_;
    Rml::String hubCaptureCount_;
    bool hubHasCaptures_ = false, hubHasNews_ = false;
};

} // namespace hurbex
