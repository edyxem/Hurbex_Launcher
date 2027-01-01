#pragma once
// Bibliothèque : réunit les jeux installés de toutes les plateformes,
// garde les choix du joueur (favori, masqué, ordre) et prévient quand un jeu
// apparaît ou disparaît.

#include "hurbex/core/EventBus.h"
#include "hurbex/core/Game.h"
#include "hurbex/core/PlatformRegistry.h"
#include "hurbex/core/ports/IStorage.h"
#include "hurbex/library/LibraryQuery.h"

#include <cstddef>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace hurbex {

struct LibraryFilter {
    bool favoritesOnly = false;
    bool showHidden = false; // filtre « Masqués · N »
    LibrarySort sort = LibrarySort::AToZ;
    std::string search;                  // name contains this text (case and accents ignored)
    const GameStatsById* stats = nullptr; // needed by the Playtime and LastPlayed sorts
    bool allPlatforms = false; // also the games of the platforms excluded by the player
};

class LibraryService {
public:
    LibraryService(PlatformRegistry& platforms, IStorage& storage, EventBus& bus);

    // Charge la base locale (instantané, au démarrage).
    void loadFromStorage();

    // Relit les fichiers des plateformes. À appeler hors du fil de l'interface.
    void refresh();

    [[nodiscard]] std::vector<Game> games(const LibraryFilter& filter = {}) const;
    [[nodiscard]] std::optional<Game> find(const GameId& id) const;
    [[nodiscard]] std::size_t hiddenCount() const;

    // The player's own name for a game ("Edit the visuals" window), setting "game.<id>.name":
    // games() and find() give it as Game::name with Game::nameChosen. It is kept when the game
    // is uninstalled and installed again. An empty name, or the found name itself, goes back to
    // the found name. The name typed is trimmed and cut to 120 characters.
    void setDisplayName(const GameId& id, const std::string& name);
    // The name found by the store or the folder, whatever the player chose (empty if unknown).
    [[nodiscard]] std::string foundName(const GameId& id) const;
    // The name to show for a game, also when it is no longer installed (statistics, profile,
    // notifications). Empty when nothing is known of it: the screen says "Uninstalled game".
    [[nodiscard]] std::string nameOf(const GameId& id) const;
    static constexpr std::size_t kMaxNameLength = 120;

    void setFavorite(const GameId& id, bool favorite);
    // Kept when the game is uninstalled and installed again (setting "game.<id>.hidden").
    void setHidden(const GameId& id, bool hidden);
    // Also for a game no longer installed: its name must not come back in the statistics.
    [[nodiscard]] bool isHidden(const GameId& id) const;

    // Hidden from the friends only (F-AM-12): the player still sees it everywhere on this PC. Kept
    // like the above (setting "game.<id>.friends_hidden").
    void setHiddenFromFriends(const GameId& id, bool hidden);
    [[nodiscard]] bool isHiddenFromFriends(const GameId& id) const;
    // May the friends know about this game? Not when it is hidden, in one way or the other.
    // Whatever leaves this PC asks here first: a game that is hidden is never sent.
    [[nodiscard]] bool toldToFriends(const GameId& id) const;
    // The names of the installed games the friends may know, as their stores write them.
    [[nodiscard]] std::vector<std::string> namesForFriends() const;
    // Glisser-déposer d'une carte : place le jeu à la position donnée (« Ma disposition »).
    void moveTo(const GameId& id, std::size_t newIndex);
    // A card dropped on another one: the game takes the place of `target` (the games in
    // between shift by one). Works with any filter: the order is the one of all visible games.
    void moveToPlaceOf(const GameId& id, const GameId& target);

    // Platforms the player removed from the library (Platforms screen, "include in my library").
    // Their games stay known (page, sessions, notes) but are left out of games().
    void setExcludedPlatforms(std::vector<PlatformId> platforms);
    [[nodiscard]] std::vector<PlatformId> excludedPlatforms() const;

private:
    Game* findLocked(const GameId& id);
    // Reads the player's names of these games that are not known yet (settings, once each).
    void loadNames(const std::vector<Game>& games);
    // The game as the screens see it: with the player's name when there is one. Under mutex_.
    [[nodiscard]] Game shownLocked(const Game& game) const;
    std::vector<Game*> layoutOrderLocked();
    static void placeLocked(std::vector<Game*>& order, const GameId& id, std::size_t newIndex,
                            std::vector<Game>& changed);

    PlatformRegistry& platforms_;
    IStorage& storage_;
    EventBus& bus_;
    mutable std::mutex mutex_;
    std::mutex refreshMutex_; // two scans (start-up + folder watcher) never run at the same time
    std::vector<Game> games_; // with the names found (the database keeps those)
    std::map<GameId, std::string> names_; // the player's names, read once per game; empty = none
    mutable std::map<GameId, bool> friendsHidden_; // hidden from the friends? Read once per game: asked every few seconds
    std::vector<PlatformId> excluded_;
};

} // namespace hurbex
