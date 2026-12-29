#pragma once
// Statistics of the Statistics screen, computed from the recorded sessions only.
// Pure function (no database, no clock): unit-tested with hand-made sessions.
//
// Days are counted in the player's local time: the caller gives its UTC offset.

#include "hurbex/core/Session.h"
#include "hurbex/core/Types.h"

#include <chrono>
#include <functional>
#include <optional>
#include <vector>

namespace hurbex {

enum class StatsPeriod { Week, Month, Year };

struct GameTime {
    GameId game;
    std::chrono::seconds playtime{0};
};

struct PlayStats {
    std::chrono::seconds playtime{0};
    int sessions = 0;
    int daysPlayed = 0;
    int daysInPeriod = 0;
    std::optional<int> favoriteWeekday; // 0 = Monday … 6 = Sunday (most playtime)
    int currentStreak = 0;              // days in a row with a session, ending today or yesterday
    std::optional<Session> longestSession;
    // One value per day of the period, oldest first: 0 = not played, 1…4 = more and more.
    std::vector<int> calendar;
    int calendarFirstWeekday = 0;      // weekday of calendar[0] (to draw weeks as columns)
    std::vector<GameTime> topGames;    // most played first, at most 5
};

[[nodiscard]] int periodDays(StatsPeriod period);

// `now` and `utcOffset` decide what "today" is. `isHidden` tells the games the player hides: their
// time counts in the totals and the calendar, but they are never named (topGames, longestSession).
[[nodiscard]] PlayStats computeStats(const std::vector<Session>& sessions, StatsPeriod period,
                                     Clock::time_point now, std::chrono::seconds utcOffset = {},
                                     const std::function<bool(const GameId&)>& isHidden = {});

} // namespace hurbex
