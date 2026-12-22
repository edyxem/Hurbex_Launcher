#include "hurbex/adapters/SqliteStorage.h"

#include <catch2/catch_test_macros.hpp>

using namespace hurbex;
using namespace std::chrono_literals;

TEST_CASE("SQLite: games, sessions and settings round-trip") {
    SqliteStorage db(":memory:");

    Game g;
    g.id = "steam:570";
    g.platform = PlatformId::Steam;
    g.platformGameId = "570";
    g.name = "Dota 2";
    g.favorite = true;
    g.customOrder = 3;
    db.upsertGame(g);
    g.name = "Dota 2 (renommé)";
    db.upsertGame(g);

    const auto games = db.loadGames();
    REQUIRE(games.size() == 1);
    CHECK(games[0].name == "Dota 2 (renommé)");
    CHECK(games[0].platform == PlatformId::Steam);
    CHECK(games[0].favorite);
    CHECK(games[0].customOrder == 3);

    Session s;
    s.game = g.id;
    s.start = Clock::time_point(1000h);
    s.end = s.start + 45min;
    s.averageFps = 144.0;
    db.addSession(s);
    db.removeGame(g.id); // le temps de jeu reste
    const auto sessions = db.sessionsFor(g.id);
    REQUIRE(sessions.size() == 1);
    CHECK(sessions[0].duration() == 45min);
    CHECK(sessions[0].averageFps == 144.0);
    CHECK_FALSE(sessions[0].onePercentLowFps);

    CHECK_FALSE(db.setting("language"));
    db.setSetting("language", "fr");
    db.setSetting("language", "en");
    CHECK(db.setting("language") == "en");
}

TEST_CASE("SQLite: a save copy is removed by its game and location, the others stay") {
    SqliteStorage db(":memory:");
    const SaveCopy first{"steam:1", Clock::time_point(1000h), u8"C:/Hurbex/saves/steam_1/été", 10, true};
    const SaveCopy second{"steam:1", Clock::time_point(1001h), "C:/Hurbex/saves/steam_1/b", 20, true};
    db.addSaveCopy(first);
    db.addSaveCopy(second);
    db.removeSaveCopy(db.saveCopiesFor("steam:1").back()); // as read back: the oldest one
    const auto left = db.saveCopiesFor("steam:1");
    REQUIRE(left.size() == 1);
    CHECK(left[0].location == second.location);
}
