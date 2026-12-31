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

// The figures of one game over the period.
struct GameFigures {
    GameId game;
    std::chrono::seconds playtime{0};
    int sessions = 0;
    std::chrono::seconds longest{0};       // its longest session
    Clock::time_point lastPlayed{};        // the end of its last session
    std::optional<double> averageFps;      // over the sessions where it was measured
    std::vector<std::chrono::seconds> bars; // its playtime, cut like PlayStats::barDays
};

struct PlayStats {
    std::chrono::seconds playtime{0};
    int sessions = 0;
    int daysPlayed = 0;
    int daysInPeriod = 0;
    std::optional<int> favoriteWeekday; // 0 = Monday … 6 = Sunday (most playtime)
    std::optional<int> favoriteHour;    // 0 … 23, local time (most playtime)
    int currentStreak = 0;              // days in a row with a session, ending today or yesterday
    int bestStreak = 0;                 // the longest one ever, the current one included
    std::chrono::seconds playtimeBefore{0}; // over the period just before, of the same length
    std::optional<Session> longestSession;
    // One value per day of the period, oldest first: 0 = not played, 1…4 = more and more.
    std::vector<int> calendar;
    std::vector<std::chrono::seconds> perDay; // the playtime of these same days
    int calendarFirstWeekday = 0;      // weekday of calendar[0] (to draw weeks as columns)
    // The first day of each bar of a game's small chart, oldest first: one bar per day, or per
    // calendar month for a year (12 or 13: a year often begins and ends in the middle of a month).
    std::vector<std::chrono::sys_days> barDays;
    std::vector<GameFigures> games; // every game played, most played first
};

[[nodiscard]] int periodDays(StatsPeriod period);

// `now` and `utcOffset` decide what "today" is. `isHidden` tells the games the player hides: their
// time counts in the totals and the calendar, but they are never named (games, longestSession).
[[nodiscard]] PlayStats computeStats(const std::vector<Session>& sessions, StatsPeriod period,
                                     Clock::time_point now, std::chrono::seconds utcOffset = {},
                                     const std::function<bool(const GameId&)>& isHidden = {});

} // namespace hurbex
