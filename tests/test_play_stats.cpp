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
    REQUIRE(week.topGames.size() == 2);
    CHECK(week.topGames[0].game == "b");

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

TEST_CASE("Stats: nothing played, local time, top 5") {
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
    const auto top = computeStats(many, StatsPeriod::Week, kNow).topGames;
    REQUIRE(top.size() == 5);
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

TEST_CASE("Stats: a hidden game counts in the totals but is never named") {
    const std::vector<Session> sessions = {session("secret", 0, 300min), session("a", 1, 60min)};
    const auto s = computeStats(sessions, StatsPeriod::Week, kNow, {}, [](const GameId& id) { return id == "secret"; });
    CHECK(s.playtime == 360min);
    CHECK(s.sessions == 2);
    REQUIRE(s.topGames.size() == 1);
    CHECK(s.topGames[0].game == "a");
    REQUIRE(s.longestSession);
    CHECK(s.longestSession->game == "a");
}
