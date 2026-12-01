#include "hurbex/platforms/ShowcasePlatform.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <string_view>
#include <utility>

namespace hurbex {

namespace {

struct ShowcaseGame {
    PlatformId store;
    std::string_view id;   // the game's id at its store (Steam app id, Epic app name…)
    std::string_view name;
    int weight;            // how often it is played in the sample history (bigger = more)
};

// Chosen by the owner (2026-11-27). Red Dead Redemption 2 comes first: it is the hero game.
constexpr std::array kGames = {
    ShowcaseGame{PlatformId::Steam, "1174180", "Red Dead Redemption 2", 30},
    ShowcaseGame{PlatformId::Steam, "1245620", "ELDEN RING", 14},
    ShowcaseGame{PlatformId::Steam, "1091500", "Cyberpunk 2077", 10},
    ShowcaseGame{PlatformId::Steam, "1086940", "Baldur's Gate 3", 12},
    ShowcaseGame{PlatformId::Steam, "730", "Counter-Strike 2", 16},
    ShowcaseGame{PlatformId::Steam, "2767030", "Marvel Rivals", 13},
    ShowcaseGame{PlatformId::Steam, "553850", "HELLDIVERS 2", 6},
    ShowcaseGame{PlatformId::Steam, "2358720", "Black Myth: Wukong", 5},
    ShowcaseGame{PlatformId::Steam, "1145350", "Hades II", 7},
    ShowcaseGame{PlatformId::Steam, "1030300", "Hollow Knight: Silksong", 6},
    ShowcaseGame{PlatformId::Steam, "2379780", "Balatro", 8},
    ShowcaseGame{PlatformId::Steam, "413150", "Stardew Valley", 5},
    ShowcaseGame{PlatformId::Steam, "1551360", "Forza Horizon 5", 4},
    ShowcaseGame{PlatformId::Steam, "2246340", "Monster Hunter Wilds", 4},
    ShowcaseGame{PlatformId::Steam, "1903340", "Clair Obscur: Expedition 33", 6},
    ShowcaseGame{PlatformId::Steam, "1593500", "God of War", 3},
    ShowcaseGame{PlatformId::Steam, "2050650", "Resident Evil 4", 3},
    ShowcaseGame{PlatformId::Epic, "Fortnite", "Fortnite", 11},
    ShowcaseGame{PlatformId::Riot, "valorant", "VALORANT", 12},
    ShowcaseGame{PlatformId::Riot, "league_of_legends", "League of Legends", 9},
    ShowcaseGame{PlatformId::HoYoPlay, "hk4e_global", "Genshin Impact", 8},
    ShowcaseGame{PlatformId::HoYoPlay, "hkrpg_global", "Honkai: Star Rail", 5},
    ShowcaseGame{PlatformId::HoYoPlay, "nap_global", "Zenless Zone Zero", 3},
    ShowcaseGame{PlatformId::BattleNet, "overwatch", "Overwatch 2", 5},
    ShowcaseGame{PlatformId::BattleNet, "diablo4", "Diablo IV", 3},
    ShowcaseGame{PlatformId::Ea, "fc25", "EA SPORTS FC 25", 4},
    ShowcaseGame{PlatformId::Ubisoft, "assassins-creed-shadows", "Assassin's Creed Shadows", 3},
    ShowcaseGame{PlatformId::Xbox, "minecraft", "Minecraft", 4},
    ShowcaseGame{PlatformId::Rockstar, "gta5", "Grand Theft Auto V", 5},
    ShowcaseGame{PlatformId::Gog, "the-witcher-3", "The Witcher 3: Wild Hunt", 3},
    ShowcaseGame{PlatformId::Local, "celeste", "Celeste", 2},
};

Game toGame(const ShowcaseGame& s) {
    Game g;
    g.platform = s.store;
    g.platformGameId = std::string(s.id);
    g.id = makeGameId(g.platform, g.platformGameId);
    g.name = std::string(s.name);
    return g;
}

} // namespace

std::vector<Game> ShowcasePlatform::allGames() {
    std::vector<Game> games;
    games.reserve(kGames.size());
    for (const auto& s : kGames) {
        games.push_back(toGame(s));
    }
    return games;
}

std::vector<PlatformId> ShowcasePlatform::stores() {
    std::vector<PlatformId> list;
    for (const auto& s : kGames) {
        if (std::ranges::find(list, s.store) == list.end()) {
            list.push_back(s.store);
        }
    }
    return list;
}

GameId ShowcasePlatform::heroGame() {
    return toGame(kGames.front()).id;
}

std::vector<Game> ShowcasePlatform::detect() const {
    std::vector<Game> games;
    for (const auto& s : kGames) {
        if (s.store == store_) {
            games.push_back(toGame(s));
        }
    }
    return games;
}

std::vector<Session> ShowcasePlatform::showcaseSessions(Clock::time_point now) {
    // Small fixed pseudo-random generator (same as the demo): same numbers on every PC.
    std::uint32_t state = 20261127U;
    const auto next = [&state](std::uint32_t range) {
        state = state * 1664525U + 1013904223U;
        return (state >> 8U) % range;
    };
    int totalWeight = 0;
    for (const auto& g : kGames) {
        totalWeight += g.weight;
    }
    // Picks a game: the bigger its weight, the more often it is chosen.
    const auto pickGame = [&] {
        int ticket = static_cast<int>(next(static_cast<std::uint32_t>(totalWeight)));
        for (const auto& g : kGames) {
            ticket -= g.weight;
            if (ticket < 0) {
                return makeGameId(g.store, g.id);
            }
        }
        return heroGame();
    };

    using namespace std::chrono;
    std::vector<Session> sessions;
    const auto today = floor<days>(now);
    for (int day = 364; day >= 1; --day) { // up to yesterday: the last evening is complete
        const auto date = today - days(day);
        const unsigned weekday = std::chrono::weekday(date).c_encoding(); // 0 = Sunday
        const bool weekend = weekday == 0 || weekday == 6;
        if (next(100) >= (weekend ? 85U : 60U)) {
            continue; // not played that day
        }
        const int count = 1 + static_cast<int>(next(weekend ? 3 : 2));
        Clock::time_point start = date + hours(18 + next(3)) + minutes(next(60));
        for (int i = 0; i < count; ++i) {
            Session s;
            s.game = pickGame();
            s.start = start;
            s.end = start + minutes(25 + next(weekend ? 180 : 100));
            if (next(3) != 0) {
                s.averageFps = 60.0 + static_cast<double>(next(85));
            }
            sessions.push_back(s);
            start = s.end + minutes(10 + next(30));
        }
    }
    // The hero game is the last one played: it opens in the middle of the carousel
    // (the library is sorted by "recent" by default).
    if (!sessions.empty()) {
        sessions.back().game = heroGame();
    }
    return sessions;
}

LaunchResult ShowcasePlatform::launch(const Game& /*game*/, const LaunchOptions& /*options*/) {
    return {.ok = true, .processId = std::nullopt, .error = {}}; // nothing is started
}

} // namespace hurbex
