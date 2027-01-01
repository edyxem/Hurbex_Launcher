#include "hurbex/library/LibraryService.h"

#include "hurbex/core/Events.h"
#include "hurbex/library/KeptGame.h"

#include <algorithm>
#include <unordered_map>

namespace hurbex {

LibraryService::LibraryService(PlatformRegistry& platforms, IStorage& storage, EventBus& bus)
    : platforms_(platforms), storage_(storage), bus_(bus) {}

namespace {

std::string trimmed(const std::string& text) {
    constexpr const char* kBlanks = " \t\r\n";
    const auto first = text.find_first_not_of(kBlanks);
    if (first == std::string::npos) {
        return {};
    }
    const auto last = text.find_last_not_of(kBlanks);
    return text.substr(first, last - first + 1);
}

std::string friendsKey(const GameId& id) { return "game." + id + ".friends_hidden"; }

// At most `max` bytes, never cutting a UTF-8 character in two.
std::string cutUtf8(std::string text, std::size_t max) {
    if (text.size() <= max) {
        return text;
    }
    std::size_t end = max;
    while (end > 0 && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80) {
        --end; // a continuation byte: step back to the start of its character
    }
    text.resize(end);
    return text;
}

} // namespace

void LibraryService::loadFromStorage() {
    auto loaded = storage_.loadGames();
    loadNames(loaded);
    std::scoped_lock lock(mutex_);
    games_ = std::move(loaded);
}

void LibraryService::loadNames(const std::vector<Game>& games) {
    std::vector<GameId> unknown;
    {
        std::scoped_lock lock(mutex_);
        for (const auto& g : games) {
            if (!names_.contains(g.id)) {
                unknown.push_back(g.id);
            }
        }
    }
    std::map<GameId, std::string> read; // the database is read outside the lock
    for (const auto& id : unknown) {
        read.emplace(id, storage_.setting(chosenNameKey(id)).value_or(""));
    }
    std::scoped_lock lock(mutex_);
    names_.merge(read);
}

Game LibraryService::shownLocked(const Game& game) const {
    Game shown = game;
    if (const auto it = names_.find(game.id); it != names_.end() && !it->second.empty()) {
        shown.name = it->second;
        shown.nameChosen = true;
    }
    return shown;
}

void LibraryService::setDisplayName(const GameId& id, const std::string& name) {
    std::string chosen = cutUtf8(trimmed(name), kMaxNameLength);
    {
        std::scoped_lock lock(mutex_);
        const auto it = std::ranges::find(games_, id, &Game::id);
        if (it != games_.end() && chosen == it->name) {
            chosen.clear(); // the found name itself: nothing to remember
        }
        names_[id] = chosen;
    }
    storage_.setSetting(chosenNameKey(id), chosen);
}

std::string LibraryService::foundName(const GameId& id) const {
    std::scoped_lock lock(mutex_);
    const auto it = std::ranges::find(games_, id, &Game::id);
    return it != games_.end() ? it->name : std::string();
}

std::string LibraryService::nameOf(const GameId& id) const {
    if (const auto game = find(id)) {
        return game->name;
    }
    return keptName(storage_, id);
}

void LibraryService::refresh() {
    std::scoped_lock scan(refreshMutex_);
    // 1. Ce que les plateformes voient maintenant (lecture des fichiers locaux).
    std::vector<Game> detected;
    for (const auto& platform : platforms_.all()) {
        if (!platform->isInstalled()) {
            continue;
        }
        auto found = platform->detect();
        detected.insert(detected.end(), std::make_move_iterator(found.begin()),
                        std::make_move_iterator(found.end()));
    }
    loadNames(detected); // a game installed again finds its name again
    // A game that comes back (installed again, disk plugged in again) finds its choices again too.
    std::map<GameId, KeptGame> back; // the database is read outside the lock
    for (const auto& g : detected) {
        if (!find(g.id)) {
            back.emplace(g.id, keptGame(storage_, g.id));
        }
    }

    std::vector<Game> added;
    std::vector<Game> removed;
    std::vector<GameId> needUpdate;
    std::vector<Game> toSave;
    {
        std::scoped_lock lock(mutex_);
        std::unordered_map<GameId, const Game*> previous;
        for (const auto& g : games_) {
            previous.emplace(g.id, &g);
        }

        std::vector<Game> merged;
        merged.reserve(detected.size());
        for (auto& g : detected) {
            if (const auto it = previous.find(g.id); it != previous.end()) {
                // Le jeu existait : on garde les choix du joueur.
                const Game& old = *it->second;
                g.favorite = old.favorite;
                g.hidden = old.hidden;
                g.customOrder = old.customOrder;
                if (g.name.empty()) {
                    g.name = old.name;
                }
                if (g.needsUpdate && !old.needsUpdate && !g.hidden) {
                    needUpdate.push_back(g.id);
                }
                previous.erase(it);
            } else {
                if (const auto kept = back.find(g.id); kept != back.end()) {
                    g.favorite = kept->second.favorite;
                    g.hidden = kept->second.hidden;
                    g.customOrder = kept->second.customOrder;
                }
                if (!g.hidden) { // nothing is told about a hidden game
                    added.push_back(g);
                    if (g.needsUpdate) {
                        needUpdate.push_back(g.id);
                    }
                }
            }
            merged.push_back(g);
        }
        for (const auto& [id, game] : previous) {
            removed.push_back(*game);
        }
        games_ = std::move(merged);
        toSave = games_;
    }

    // 2. Base locale et événements, hors du verrou.
    for (const auto& g : toSave) {
        storage_.upsertGame(g);
    }
    for (const auto& g : removed) {
        keepGame(storage_, g);     // first: stopped in between, the game is still in the library
        storage_.removeGame(g.id); // les sessions restent : le temps de jeu est gardé
        if (!g.hidden) {
            bus_.publish(events::JeuRetire{g.id});
        }
    }
    for (auto& g : added) {
        bus_.publish(events::JeuDetecte{std::move(g)});
    }
    for (auto& id : needUpdate) {
        bus_.publish(events::MiseAJourRequise{std::move(id)});
    }
}

std::vector<Game> LibraryService::games(const LibraryFilter& filter) const {
    std::vector<Game> out;
    {
        std::scoped_lock lock(mutex_);
        for (const auto& g : games_) {
            if (g.hidden != filter.showHidden) {
                continue;
            }
            if (filter.favoritesOnly && !g.favorite) {
                continue;
            }
            if (!filter.allPlatforms && std::ranges::find(excluded_, g.platform) != excluded_.end()) {
                continue;
            }
            out.push_back(shownLocked(g));
        }
    }
    static const GameStatsById kNoStats;
    sortGames(out, filter.sort, filter.stats != nullptr ? *filter.stats : kNoStats);
    if (!filter.search.empty()) {
        out = filterByName(std::move(out), filter.search);
    }
    return out;
}

std::optional<Game> LibraryService::find(const GameId& id) const {
    std::scoped_lock lock(mutex_);
    for (const auto& g : games_) {
        if (g.id == id) {
            return shownLocked(g);
        }
    }
    return std::nullopt;
}

void LibraryService::setExcludedPlatforms(std::vector<PlatformId> platforms) {
    std::scoped_lock lock(mutex_);
    excluded_ = std::move(platforms);
}

std::vector<PlatformId> LibraryService::excludedPlatforms() const {
    std::scoped_lock lock(mutex_);
    return excluded_;
}

std::size_t LibraryService::hiddenCount() const {
    std::scoped_lock lock(mutex_);
    return static_cast<std::size_t>(std::ranges::count_if(games_, [](const Game& g) { return g.hidden; }));
}

Game* LibraryService::findLocked(const GameId& id) {
    for (auto& g : games_) {
        if (g.id == id) {
            return &g;
        }
    }
    return nullptr;
}

void LibraryService::setFavorite(const GameId& id, bool favorite) {
    std::optional<Game> changed;
    {
        std::scoped_lock lock(mutex_);
        if (Game* g = findLocked(id)) {
            g->favorite = favorite;
            changed = *g;
        }
    }
    if (changed) {
        storage_.upsertGame(*changed);
    }
}

void LibraryService::setHidden(const GameId& id, bool hidden) {
    std::optional<Game> changed;
    {
        std::scoped_lock lock(mutex_);
        if (Game* g = findLocked(id)) {
            g->hidden = hidden;
            changed = *g;
        }
    }
    if (changed) {
        storage_.upsertGame(*changed);
        keepHidden(storage_, id, hidden);
        bus_.publish(events::JeuMasque{id, hidden});
    }
}

bool LibraryService::isHidden(const GameId& id) const {
    if (const auto game = find(id)) {
        return game->hidden;
    }
    return keptHidden(storage_, id);
}

void LibraryService::setHiddenFromFriends(const GameId& id, bool hidden) {
    if (!find(id) || hidden == isHiddenFromFriends(id)) {
        return;
    }
    {
        std::scoped_lock lock(mutex_);
        friendsHidden_[id] = hidden;
    }
    storage_.setSetting(friendsKey(id), hidden ? "1" : "");
    bus_.publish(events::JeuCacheAuxAmis{id, hidden});
}

bool LibraryService::isHiddenFromFriends(const GameId& id) const {
    {
        std::scoped_lock lock(mutex_);
        if (const auto it = friendsHidden_.find(id); it != friendsHidden_.end()) {
            return it->second;
        }
    }
    const bool hidden = storage_.setting(friendsKey(id)).value_or("") == "1"; // the database is read outside the lock
    std::scoped_lock lock(mutex_);
    return friendsHidden_.try_emplace(id, hidden).first->second;
}

bool LibraryService::toldToFriends(const GameId& id) const { return !isHidden(id) && !isHiddenFromFriends(id); }

std::vector<std::string> LibraryService::namesForFriends() const {
    std::vector<std::string> names;
    for (const auto& game : games()) { // without the hidden ones, nor the platforms left out
        if (!isHiddenFromFriends(game.id)) {
            names.push_back(game.nameChosen ? foundName(game.id) : game.name);
        }
    }
    return names;
}

std::vector<Game*> LibraryService::layoutOrderLocked() {
    // Current "My layout" order of the visible games: placed games first, then by name.
    std::vector<Game*> order;
    for (auto& g : games_) {
        if (!g.hidden) {
            order.push_back(&g);
        }
    }
    std::ranges::stable_sort(order, [](const Game* a, const Game* b) {
        const bool aPlaced = a->customOrder >= 0;
        const bool bPlaced = b->customOrder >= 0;
        if (aPlaced != bPlaced) {
            return aPlaced;
        }
        if (aPlaced && a->customOrder != b->customOrder) {
            return a->customOrder < b->customOrder;
        }
        return a->name < b->name;
    });
    return order;
}

void LibraryService::placeLocked(std::vector<Game*>& order, const GameId& id, std::size_t newIndex,
                                 std::vector<Game>& changed) {
    const auto it = std::ranges::find_if(order, [&](const Game* g) { return g->id == id; });
    if (it == order.end()) {
        return;
    }
    Game* moving = *it;
    order.erase(it);
    newIndex = std::min(newIndex, order.size());
    order.insert(order.begin() + static_cast<std::ptrdiff_t>(newIndex), moving);
    for (std::size_t i = 0; i < order.size(); ++i) {
        if (order[i]->customOrder != static_cast<int>(i)) {
            order[i]->customOrder = static_cast<int>(i);
            changed.push_back(*order[i]);
        }
    }
}

void LibraryService::moveTo(const GameId& id, std::size_t newIndex) {
    std::vector<Game> changed;
    {
        std::scoped_lock lock(mutex_);
        auto order = layoutOrderLocked();
        placeLocked(order, id, newIndex, changed);
    }
    for (const auto& g : changed) {
        storage_.upsertGame(g);
    }
}

void LibraryService::moveToPlaceOf(const GameId& id, const GameId& target) {
    std::vector<Game> changed;
    {
        std::scoped_lock lock(mutex_);
        auto order = layoutOrderLocked();
        const auto it = std::ranges::find_if(order, [&](const Game* g) { return g->id == target; });
        if (it == order.end() || id == target) {
            return;
        }
        placeLocked(order, id, static_cast<std::size_t>(it - order.begin()), changed);
    }
    for (const auto& g : changed) {
        storage_.upsertGame(g);
    }
}

} // namespace hurbex
