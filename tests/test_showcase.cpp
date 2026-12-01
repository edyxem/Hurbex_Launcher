#include "hurbex/platforms/ShowcasePlatform.h"

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <map>
#include <set>

using namespace hurbex;

TEST_CASE("Showcase: about thirty real games, unique ids, real stores (never Demo)") {
    const auto games = ShowcasePlatform::allGames();
    CHECK(games.size() >= 25);
    CHECK(games.size() <= 40);
    std::set<GameId> ids;
    for (const auto& g : games) {
        CHECK_FALSE(g.name.empty());
        CHECK_FALSE(g.platformGameId.empty());
        CHECK(g.platform != PlatformId::Demo);
        CHECK(g.id == makeGameId(g.platform, g.platformGameId));
        CHECK(g.executable.empty()); // nothing to start on the PC
        ids.insert(g.id);
    }
    CHECK(ids.size() == games.size());
}

TEST_CASE("Showcase: Red Dead Redemption 2 is the hero game") {
    CHECK(ShowcasePlatform::heroGame() == "steam:1174180");
}

TEST_CASE("Showcase: each store stand-in detects only its own games, all games covered once") {
    std::size_t total = 0;
    for (const PlatformId store : ShowcasePlatform::stores()) {
        ShowcasePlatform platform(store);
        CHECK(platform.id() == store);
        CHECK(platform.isInstalled());
        for (const auto& g : platform.detect()) {
            CHECK(g.platform == store);
            ++total;
        }
    }
    CHECK(total == ShowcasePlatform::allGames().size());
    CHECK(ShowcasePlatform::stores().size() >= 10); // most stores show up on the Platforms screen
}

TEST_CASE("Showcase: launch starts nothing and never touches a launcher") {
    ShowcasePlatform steam(PlatformId::Steam);
    const auto result = steam.launch(steam.detect().front(), {});
    CHECK(result.ok);
    CHECK_FALSE(result.processId.has_value());
    CHECK_FALSE(steam.launcherProcess().has_value());
    CHECK(steam.closeLauncher());
}

TEST_CASE("Showcase: a year of sessions, always the same, hero game most played and last played") {
    const auto now = Clock::time_point(std::chrono::sys_days(std::chrono::year(2026) / 11 / 27)) + std::chrono::hours(15);
    const auto a = ShowcasePlatform::showcaseSessions(now);
    const auto b = ShowcasePlatform::showcaseSessions(now);
    REQUIRE(a.size() > 150);
    REQUIRE(a.size() == b.size());
    CHECK(a.front().game == b.front().game);

    std::set<GameId> known;
    for (const auto& g : ShowcasePlatform::allGames()) {
        known.insert(g.id);
    }
    std::map<GameId, std::chrono::seconds> played;
    for (const auto& s : a) {
        CHECK(s.end <= now);
        CHECK(s.end > s.start);
        CHECK(known.contains(s.game));
        played[s.game] += s.duration();
    }
    CHECK(a.back().game == ShowcasePlatform::heroGame());
    const auto hero = played[ShowcasePlatform::heroGame()];
    for (const auto& [game, time] : played) {
        CHECK(time <= hero);
    }
}
