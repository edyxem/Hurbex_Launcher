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

std::chrono::sys_days dateOf(std::int64_t day) { return std::chrono::sys_days(std::chrono::days(day)); }

// The first day of each bar: every day of the period, or every calendar month of a year.
std::vector<std::chrono::sys_days> barDaysOf(StatsPeriod period, std::int64_t first, std::int64_t today) {
    std::vector<std::chrono::sys_days> bars;
    if (period != StatsPeriod::Year) {
        for (std::int64_t d = first; d <= today; ++d) {
            bars.push_back(dateOf(d));
        }
        return bars;
    }
    bars.push_back(dateOf(first));
    const std::chrono::year_month_day begin{dateOf(first)};
    for (auto month = begin.year() / begin.month() + std::chrono::months(1); std::chrono::sys_days(month / 1) <= dateOf(today);
         month += std::chrono::months(1)) {
        bars.push_back(std::chrono::sys_days(month / 1));
    }
    return bars;
}

// Shares the time of a session between the hours of the day it covers (20:30 to 22:00: half an
// hour for 20, one hour for 21).
void addHours(std::array<std::chrono::seconds, 24>& perHour, const Session& s, std::chrono::seconds utcOffset) {
    using std::chrono::seconds;
    auto at = std::chrono::floor<seconds>(s.start.time_since_epoch()) + utcOffset;
    auto left = std::min<seconds>(s.duration(), std::chrono::hours(24)); // the rest adds nothing to know
    while (left > seconds{0}) {
        const auto hour = std::chrono::floor<std::chrono::hours>(at);
        const seconds here = std::min<seconds>(left, hour + std::chrono::hours(1) - at);
        perHour[static_cast<std::size_t>(((hour.count() % 24) + 24) % 24)] += here;
        at += here;
        left -= here;
    }
}

int longestRun(const std::set<std::int64_t>& days) {
    int best = 0;
    int run = 0;
    std::int64_t before = 0;
    for (const auto day : days) {
        run = run > 0 && day == before + 1 ? run + 1 : 1;
        before = day;
        best = std::max(best, run);
    }
    return best;
}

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

    stats.barDays = barDaysOf(period, first, today);
    stats.perDay.assign(static_cast<std::size_t>(days), std::chrono::seconds{0});
    auto& perDay = stats.perDay;
    std::array<std::chrono::seconds, 24> perHour{};
    std::array<std::chrono::seconds, 7> perWeekday{};
    struct Sum {
        GameFigures figures;
        double fps = 0;
        int measured = 0;
    };
    std::map<GameId, Sum> perGame;
    std::set<std::int64_t> allDays; // every day with a session (for the streak, not limited to the period)

    for (const auto& s : sessions) {
        const auto d = dayOf(s.start, utcOffset);
        allDays.insert(d);
        const auto length = std::max(std::chrono::seconds{0}, s.duration());
        if (d < first && d >= first - days) {
            stats.playtimeBefore += length;
        }
        if (d < first || d > today) {
            continue;
        }
        stats.playtime += length;
        ++stats.sessions;
        perDay[static_cast<std::size_t>(d - first)] += length;
        perWeekday[static_cast<std::size_t>(weekdayOf(d))] += length;
        addHours(perHour, s, utcOffset);
        Sum& sum = perGame[s.game];
        GameFigures& game = sum.figures;
        game.playtime += length;
        ++game.sessions;
        game.longest = std::max(game.longest, length);
        game.lastPlayed = std::max(game.lastPlayed, s.end);
        if (s.averageFps) {
            sum.fps += *s.averageFps;
            ++sum.measured;
        }
        game.bars.resize(stats.barDays.size());
        const auto bar = std::ranges::upper_bound(stats.barDays, dateOf(d)) - stats.barDays.begin() - 1;
        game.bars[static_cast<std::size_t>(bar)] += length;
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

    const auto bestHour = std::ranges::max_element(perHour);
    if (bestHour->count() > 0) {
        stats.favoriteHour = static_cast<int>(bestHour - perHour.begin());
    }

    // Streak: today (or yesterday, if not played yet today) and the days before it.
    std::int64_t day = allDays.contains(today) ? today : today - 1;
    while (allDays.contains(day)) {
        ++stats.currentStreak;
        --day;
    }
    stats.bestStreak = longestRun(allDays);

    for (auto& [game, sum] : perGame) {
        if (canName(game)) {
            sum.figures.game = game;
            if (sum.measured > 0) {
                sum.figures.averageFps = sum.fps / sum.measured;
            }
            stats.games.push_back(std::move(sum.figures));
        }
    }
    std::ranges::sort(stats.games, [](const GameFigures& a, const GameFigures& b) {
        return a.playtime != b.playtime ? a.playtime > b.playtime : a.game < b.game;
    });
    return stats;
}

} // namespace hurbex
