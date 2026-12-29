#include "hurbex/sessions/PlayStats.h"

#include <algorithm>
#include <array>
#include <map>
#include <set>

namespace hurbex {
namespace {

using Days = std::chrono::duration<std::int64_t, std::ratio<86400>>;

// Day number since 1970-01-01 in local time.
std::int64_t dayOf(Clock::time_point t, std::chrono::seconds utcOffset) {
    return std::chrono::floor<Days>(t.time_since_epoch() + utcOffset).count();
}

// 1970-01-01 was a Thursday: with Monday = 0, Thursday = 3.
int weekdayOf(std::int64_t day) { return static_cast<int>(((day % 7) + 7 + 3) % 7); }

} // namespace

int periodDays(StatsPeriod period) {
    switch (period) {
    case StatsPeriod::Week: return 7;
    case StatsPeriod::Month: return 30;
    case StatsPeriod::Year: return 365;
    }
    return 365;
}

PlayStats computeStats(const std::vector<Session>& sessions, StatsPeriod period, Clock::time_point now,
                       std::chrono::seconds utcOffset, const std::function<bool(const GameId&)>& isHidden) {
    PlayStats stats;
    std::map<GameId, bool> hidden; // asked once per game
    const auto canName = [&](const GameId& game) {
        if (!isHidden) {
            return true;
        }
        const auto [it, isNew] = hidden.try_emplace(game, false);
        if (isNew) {
            it->second = isHidden(game);
        }
        return !it->second;
    };
    const int days = periodDays(period);
    const std::int64_t today = dayOf(now, utcOffset);
    const std::int64_t first = today - days + 1;
    stats.daysInPeriod = days;
    stats.calendarFirstWeekday = weekdayOf(first);

    std::vector<std::chrono::seconds> perDay(static_cast<std::size_t>(days), std::chrono::seconds{0});
    std::array<std::chrono::seconds, 7> perWeekday{};
    std::map<GameId, std::chrono::seconds> perGame;
    std::set<std::int64_t> allDays; // every day with a session (for the streak, not limited to the period)

    for (const auto& s : sessions) {
        const auto d = dayOf(s.start, utcOffset);
        allDays.insert(d);
        if (d < first || d > today) {
            continue;
        }
        const auto length = std::max(std::chrono::seconds{0}, s.duration());
        stats.playtime += length;
        ++stats.sessions;
        perDay[static_cast<std::size_t>(d - first)] += length;
        perWeekday[static_cast<std::size_t>(weekdayOf(d))] += length;
        perGame[s.game] += length;
        if ((!stats.longestSession || length > stats.longestSession->duration()) && canName(s.game)) {
            stats.longestSession = s;
        }
    }

    // Calendar levels: compared with the busiest day of the period.
    const auto busiest = *std::ranges::max_element(perDay);
    stats.calendar.reserve(perDay.size());
    for (const auto& t : perDay) {
        if (t.count() <= 0) {
            stats.calendar.push_back(0);
            continue;
        }
        ++stats.daysPlayed;
        const double ratio = static_cast<double>(t.count()) / static_cast<double>(busiest.count());
        stats.calendar.push_back(ratio > 0.75 ? 4 : ratio > 0.5 ? 3 : ratio > 0.25 ? 2 : 1);
    }

    const auto bestDay = std::ranges::max_element(perWeekday);
    if (bestDay->count() > 0) {
        stats.favoriteWeekday = static_cast<int>(bestDay - perWeekday.begin());
    }

    // Streak: today (or yesterday, if not played yet today) and the days before it.
    std::int64_t day = allDays.contains(today) ? today : today - 1;
    while (allDays.contains(day)) {
        ++stats.currentStreak;
        --day;
    }

    for (const auto& [game, time] : perGame) {
        if (canName(game)) {
            stats.topGames.push_back({game, time});
        }
    }
    std::ranges::sort(stats.topGames, [](const GameTime& a, const GameTime& b) {
        return a.playtime != b.playtime ? a.playtime > b.playtime : a.game < b.game;
    });
    if (stats.topGames.size() > 5) {
        stats.topGames.resize(5);
    }
    return stats;
}

} // namespace hurbex
