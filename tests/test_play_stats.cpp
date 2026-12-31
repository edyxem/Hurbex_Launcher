// Tests of the statistics (src/services/sessions/PlayStats.cpp) with hand-made sessions.
#include "hurbex/sessions/PlayStats.h"

#include <catch2/catch_test_macros.hpp>

using namespace hurbex;
using namespace std::chrono_literals;

namespace {

// 2026-11-19 12:00 UTC (a Thursday).
const Clock::time_point kNow = Clock::time_point(std::chrono::sys_days(std::chrono::year(2026) / 11 / 19)) + 12h;

Session session(const GameId& game, int daysAgo, std::chrono::minutes length, std::chrono::hours at = 20h) {
    Session s;
    s.game = game;
    s.start = std::chrono::floor<std::chrono::days>(kNow) - std::chrono::days(daysAgo) + at;
    s.end = s.start + length;
    return s;
}

} // namespace

TEST_CASE("Stats: totals, days played and the period limit") {
    const std::vector<Session> sessions = {
        session("a", 0, 60min), session("a", 0, 30min), session("b", 2, 120min),
        session("b", 10, 45min),  // outside the week, inside the month
        session("a", 400, 600min) // outside every period
    };
    const auto week = computeStats(sessions, StatsPeriod::Week, kNow);
    CHECK(week.playtime == 210min);
    CHECK(week.sessions == 3);
    CHECK(week.daysPlayed == 2);
    CHECK(week.daysInPeriod == 7);
    CHECK(week.calendar.size() == 7);
    CHECK(week.calendar.back() == 3);  // today: 90 min, busiest day 120 min -> 0.75 -> level 3
    CHECK(week.calendar[4] == 4);      // two days ago: the busiest day
    REQUIRE(week.longestSession);
    CHECK(week.longestSession->game == "b");
    REQUIRE(week.games.size() == 2);
    CHECK(week.games[0].game == "b");

    const auto month = computeStats(sessions, StatsPeriod::Month, kNow);
    CHECK(month.sessions == 4);
    CHECK(month.playtime == 255min);
}

TEST_CASE("Stats: favourite weekday and current streak") {
    // 2026-11-19 is a Thursday (3); 2026-11-14 a Saturday (5).
    const std::vector<Session> sessions = {session("a", 5, 300min), session("a", 0, 20min), session("a", 1, 20min),
                                           session("a", 2, 20min), session("a", 4, 20min)};
    const auto s = computeStats(sessions, StatsPeriod::Week, kNow);
    REQUIRE(s.favoriteWeekday);
    CHECK(*s.favoriteWeekday == 5);
    CHECK(s.currentStreak == 3); // today, yesterday, two days ago (then a gap)

    // Not played yet today: the streak still counts from yesterday.
    const auto fromYesterday = computeStats({session("a", 1, 10min), session("a", 2, 10min)}, StatsPeriod::Week, kNow);
    CHECK(fromYesterday.currentStreak == 2);
    CHECK(computeStats({session("a", 3, 10min)}, StatsPeriod::Week, kNow).currentStreak == 0);
}

TEST_CASE("Stats: nothing played, local time, every game listed") {
    const auto empty = computeStats({}, StatsPeriod::Year, kNow);
    CHECK(empty.playtime == 0s);
    CHECK(empty.daysPlayed == 0);
    CHECK_FALSE(empty.favoriteWeekday);
    CHECK_FALSE(empty.longestSession);
    CHECK(empty.calendar.size() == 365);

    // 23:30 UTC is already tomorrow for a player at UTC+2: it is not "today" for them.
    const auto late = session("a", 0, 10min, 23h + std::chrono::hours(0)) ;
    CHECK(computeStats({late}, StatsPeriod::Week, kNow, 2h).calendar.back() == 0);
    CHECK(computeStats({late}, StatsPeriod::Week, kNow).calendar.back() > 0);

    std::vector<Session> many;
    for (int g = 0; g < 8; ++g) {
        many.push_back(session("game" + std::to_string(g), 1, std::chrono::minutes(10 + g)));
    }
    const auto top = computeStats(many, StatsPeriod::Week, kNow).games;
    REQUIRE(top.size() == 8);
    CHECK(top[0].game == "game7");
}

#include "hurbex/sessions/Progress.h"

TEST_CASE("Progress: XP, levels and badges") {
    CHECK(xpToNextLevel(1) == 350);
    CHECK(xpToNextLevel(12) == 2000);

    const auto empty = computeProgress({}, 0);
    CHECK(empty.xp == 0);
    CHECK(empty.level == 1);
    CHECK(empty.unlockedBadges == 0);
    CHECK(empty.badges.size() == 8);

    // 3 days in a row of 2 h: 6 h = 60 XP, 2 streak days = 60 XP.
    const std::vector<Session> threeDays = {session("a", 2, 120min), session("a", 1, 120min), session("a", 0, 120min)};
    const auto p = computeProgress(threeDays, 3);
    CHECK(p.xp == 120);
    CHECK(p.level == 1);
    CHECK(p.xpInLevel == 120);

    // A 5-hour session unlocks "marathon" (+200 XP): 50 + 200 = 250.
    const auto marathon = computeProgress({session("a", 0, 300min)}, 1);
    CHECK(marathon.unlockedBadges == 1);
    CHECK(marathon.badges[1].id == "marathon");
    CHECK(marathon.badges[1].unlocked);
    CHECK(marathon.xp == 250);

    // Enough XP to pass levels: 120 h on one game -> 1200 + loyal 300 + centurion 500 = 2000 XP.
    std::vector<Session> lots;
    for (int i = 0; i < 40; ++i) {
        lots.push_back(session("a", i * 2, 180min)); // every other day: no streak bonus
    }
    const auto big = computeProgress(lots, 1);
    CHECK(big.xp == 2000);
    CHECK(big.level == 4);        // 350 + 500 + 650 = 1500 used, 500 left
    CHECK(big.xpInLevel == 500);
    CHECK(big.xpForNextLevel == 800);

    // Night owl: sessions started before 5 am local time.
    std::vector<Session> nights;
    for (int i = 0; i < 5; ++i) {
        nights.push_back(session("a", i * 2, 30min, 2h));
    }
    CHECK(computeProgress(nights, 1).badges[0].unlocked);
    CHECK(computeProgress(nights, 1, -std::chrono::hours(3)).badges[0].progress < 1.0); // 23:00 at UTC-3
}

TEST_CASE("Stats: the figures of each game") {
    auto measured = session("a", 0, 60min);
    measured.averageFps = 100.0;
    auto slower = session("a", 1, 30min);
    slower.averageFps = 60.0;
    const auto s = computeStats({session("a", 3, 90min), slower, measured, session("b", 2, 20min), session("a", 40, 500min)},
                                StatsPeriod::Week, kNow);
    REQUIRE(s.games.size() == 2);
    const auto& a = s.games[0];
    CHECK(a.game == "a");
    CHECK(a.playtime == 180min);
    CHECK(a.sessions == 3);
    CHECK(a.longest == 90min); // the 500 minutes are outside the week
    CHECK(a.lastPlayed == measured.end);
    REQUIRE(a.averageFps);
    CHECK(*a.averageFps == 80.0); // the session without a measure does not count
    CHECK_FALSE(s.games[1].averageFps);
    REQUIRE(a.bars.size() == 7); // one bar per day, today last
    CHECK(a.bars[6] == 60min);
    CHECK(a.bars[5] == 30min);
    CHECK(a.bars[4] == 0min);
    CHECK(a.bars[3] == 90min);
    CHECK(s.perDay[4] == 20min);
}

TEST_CASE("Stats: the bars of a year are calendar months") {
    // From 2025-11-20 to 2026-11-19: the end of a November, eleven months, the start of another.
    const auto s = computeStats({session("a", 364, 10min), session("a", 0, 20min), session("a", 19, 30min)}, StatsPeriod::Year, kNow);
    REQUIRE(s.barDays.size() == 13);
    CHECK(s.barDays[0] == std::chrono::sys_days(std::chrono::year(2025) / 11 / 20));
    CHECK(s.barDays[1] == std::chrono::sys_days(std::chrono::year(2025) / 12 / 1));
    CHECK(s.barDays[12] == std::chrono::sys_days(std::chrono::year(2026) / 11 / 1));
    const auto& bars = s.games[0].bars;
    CHECK(bars[0] == 10min);
    CHECK(bars[11] == 30min); // 31 October
    CHECK(bars[12] == 20min);

    // A year that starts on the first of a month: twelve bars, none of them empty by nature.
    const auto lastDay = Clock::time_point(std::chrono::sys_days(std::chrono::year(2026) / 12 / 31)) + 12h;
    CHECK(computeStats({}, StatsPeriod::Year, lastDay).barDays.size() == 12);
}

TEST_CASE("Stats: favourite hour, best streak and the period before") {
    // 20:30 to 22:30: one hour at 21, half an hour at 20 and at 22.
    auto s = session("a", 0, 120min, 20h);
    s.start += 30min;
    s.end += 30min;
    const auto one = computeStats({s}, StatsPeriod::Week, kNow);
    REQUIRE(one.favoriteHour);
    CHECK(*one.favoriteHour == 21);
    CHECK(*computeStats({s}, StatsPeriod::Week, kNow, 2h).favoriteHour == 23); // UTC+2
    CHECK_FALSE(computeStats({}, StatsPeriod::Week, kNow).favoriteHour);

    const auto many = computeStats({session("a", 0, 10min), session("a", 20, 10min), session("a", 21, 10min), session("a", 21, 5min),
                                    session("a", 22, 10min), session("a", 8, 45min), session("a", 14, 99min)},
                                   StatsPeriod::Week, kNow);
    CHECK(many.currentStreak == 1);
    CHECK(many.bestStreak == 3);
    CHECK(many.playtimeBefore == 45min); // 7 to 13 days ago
    CHECK(computeStats({}, StatsPeriod::Week, kNow).bestStreak == 0);
}

TEST_CASE("Stats: a hidden game counts in the totals but is never named") {
    const std::vector<Session> sessions = {session("secret", 0, 300min), session("a", 1, 60min)};
    const auto s = computeStats(sessions, StatsPeriod::Week, kNow, {}, [](const GameId& id) { return id == "secret"; });
    CHECK(s.playtime == 360min);
    CHECK(s.sessions == 2);
    REQUIRE(s.games.size() == 1);
    CHECK(s.games[0].game == "a");
    REQUIRE(s.longestSession);
    CHECK(s.longestSession->game == "a");
}
