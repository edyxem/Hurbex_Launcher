#pragma once
// One line of an activity list: "a joué 2 h 05 min à Iron Vale". The same lines are used for the
// player (Profile screen) and for their friends (Friends screen).
//
// Hurbex never looks inside a game: it knows when a game starts and stops, nothing else. So there
// is no "beat this boss" here, only what the sessions tell, and what the player says themself.

#include "hurbex/core/Session.h"

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>

namespace hurbex {

class IStorage;

enum class NewsKind : std::uint8_t {
    Started,  // first session of this game with Hurbex
    Played,   // an ordinary session; `time` = how long
    Record,   // the longest session of this game so far; `time` = how long
    Hours,    // the playtime of this game went past a round number; `time` = that number
    Finished, // the player said so ("I finished this game", game page)
    Badge,    // a badge was unlocked (no game)
};

struct PlayNews {
    NewsKind kind = NewsKind::Played;
    GameId game;
    std::string badge; // Badge only: its id ("night_owl")
    std::chrono::seconds time{0};
    Clock::time_point at{};
};

// When the player said they finished a game; nothing = not finished. Kept in the setting
// "game.<id>.finished" (seconds since 1970), so also after the game is uninstalled.
[[nodiscard]] std::optional<Clock::time_point> finishedAt(IStorage& storage, const GameId& id);
void setFinished(IStorage& storage, const GameId& id, std::optional<Clock::time_point> when);

} // namespace hurbex
