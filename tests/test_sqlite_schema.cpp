// Tests of the versioned SQLite schema (migrations) and of notes / collections.
#include "TempDir.h"
#include "hurbex/adapters/SqliteStorage.h"

#include <catch2/catch_test_macros.hpp>
#include <sqlite3.h>

#include <stdexcept>
#include <string>

using namespace hurbex;
using hurbex::test::TempDir;

namespace {

// Runs SQL on a database file without Hurbex (to build "old" databases).
void rawExec(const std::filesystem::path& file, const std::string& sql) {
    sqlite3* db = nullptr;
    const auto u8 = file.u8string();
    REQUIRE(sqlite3_open(std::string(u8.begin(), u8.end()).c_str(), &db) == SQLITE_OK);
    char* error = nullptr;
    const int rc = sqlite3_exec(db, sql.c_str(), nullptr, nullptr, &error);
    const std::string message = error != nullptr ? error : "";
    sqlite3_free(error);
    sqlite3_close(db);
    REQUIRE(rc == SQLITE_OK);
    CHECK(message.empty());
}

// The database exactly as Hurbex created it before this change (schema v1, PRAGMA user_version = 1).
constexpr const char* kVersion1 = R"sql(
    CREATE TABLE games (
        id TEXT PRIMARY KEY, platform TEXT NOT NULL, platform_game_id TEXT NOT NULL,
        name TEXT NOT NULL, install_dir TEXT, executable TEXT,
        needs_update INTEGER NOT NULL DEFAULT 0, favorite INTEGER NOT NULL DEFAULT 0,
        hidden INTEGER NOT NULL DEFAULT 0, custom_order INTEGER NOT NULL DEFAULT -1);
    CREATE TABLE sessions (
        id INTEGER PRIMARY KEY, game_id TEXT NOT NULL, start_ms INTEGER NOT NULL, end_ms INTEGER NOT NULL,
        avg_fps REAL, low1_fps REAL, freed_ram INTEGER NOT NULL DEFAULT 0);
    CREATE INDEX sessions_game ON sessions(game_id);
    CREATE TABLE saves (
        id INTEGER PRIMARY KEY, game_id TEXT NOT NULL, created_ms INTEGER NOT NULL,
        location TEXT NOT NULL, size_bytes INTEGER NOT NULL, automatic INTEGER NOT NULL);
    CREATE TABLE notes (game_id TEXT PRIMARY KEY, text TEXT NOT NULL);
    CREATE TABLE collections (id INTEGER PRIMARY KEY, name TEXT NOT NULL);
    CREATE TABLE collection_games (collection_id INTEGER NOT NULL, game_id TEXT NOT NULL,
        PRIMARY KEY (collection_id, game_id));
    CREATE TABLE settings (key TEXT PRIMARY KEY, value TEXT NOT NULL);
    INSERT INTO games VALUES ('steam:570', 'steam', '570', 'Dota 2', 'C:/Games/dota', '', 0, 1, 0, 4);
    INSERT INTO sessions (game_id, start_ms, end_ms, avg_fps, low1_fps, freed_ram)
        VALUES ('steam:570', 0, 3600000, 120.0, NULL, 0);
    INSERT INTO notes VALUES ('steam:570', 'Act 2, before the boss');
    INSERT INTO settings VALUES ('language', 'fr');
    PRAGMA user_version = 1;)sql";

} // namespace

TEST_CASE("Schema: an empty database gets the latest version") {
    const TempDir dir;
    const auto file = dir.path() / "hurbex.db";
    {
        SqliteStorage db(file);
        CHECK(db.schemaVersion() == SqliteStorage::latestSchemaVersion());
        CHECK(SqliteStorage::latestSchemaVersion() >= 2);
        CHECK(db.loadGames().empty());
    }
    SqliteStorage reopened(file); // opening again runs no migration and keeps the version
    CHECK(reopened.schemaVersion() == SqliteStorage::latestSchemaVersion());
}

TEST_CASE("Schema: a version 1 database is migrated without losing data") {
    const TempDir dir;
    const auto file = dir.path() / "hurbex.db";
    rawExec(file, kVersion1);

    SqliteStorage db(file);
    CHECK(db.schemaVersion() == SqliteStorage::latestSchemaVersion());
    const auto games = db.loadGames();
    REQUIRE(games.size() == 1);
    CHECK(games[0].name == "Dota 2");
    CHECK(games[0].favorite);
    CHECK(games[0].customOrder == 4);
    REQUIRE(db.sessionsFor("steam:570").size() == 1);
    CHECK(db.sessionsFor("steam:570")[0].duration() == std::chrono::hours(1));
    CHECK(db.note("steam:570") == "Act 2, before the boss");
    CHECK(db.setting("language") == "fr");

    // The new columns work on the migrated database.
    Game g = games[0];
    g.name = "Dota 2 (updated)";
    db.upsertGame(g);
    CHECK(db.loadGames()[0].name == "Dota 2 (updated)");
    db.setNote("steam:570", "Act 3");
    CHECK(db.note("steam:570") == "Act 3");
}

TEST_CASE("Schema: a database from a newer Hurbex is not touched") {
    const TempDir dir;
    const auto file = dir.path() / "hurbex.db";
    rawExec(file, "CREATE TABLE settings (key TEXT PRIMARY KEY, value TEXT NOT NULL); PRAGMA user_version = 99;");
    CHECK_THROWS_AS(SqliteStorage(file), std::runtime_error);
}

TEST_CASE("SQLite: notes and collections round-trip") {
    SqliteStorage db(":memory:");
    CHECK(db.note("demo:001").empty());
    db.setNote("demo:001", "Find the blue key");
    CHECK(db.note("demo:001") == "Find the blue key");
    db.setNote("demo:001", "");
    CHECK(db.note("demo:001").empty()); // an empty note removes it

    const Collection coop = db.createCollection("Coop");
    const Collection finish = db.createCollection("To finish");
    CHECK(coop.position == 0);
    CHECK(finish.position == 1);
    db.addToCollection(coop.id, "demo:002");
    db.addToCollection(coop.id, "demo:001");
    db.addToCollection(coop.id, "demo:002"); // twice: kept once
    CHECK(db.gamesInCollection(coop.id) == std::vector<GameId>{"demo:002", "demo:001"});
    db.removeFromCollection(coop.id, "demo:002");
    CHECK(db.gamesInCollection(coop.id) == std::vector<GameId>{"demo:001"});

    db.deleteCollection(coop.id);
    const auto lists = db.collections();
    REQUIRE(lists.size() == 1);
    CHECK(lists[0].name == "To finish");
    CHECK(db.gamesInCollection(coop.id).empty());
}

TEST_CASE("Safety copy: the whole library, while it is in use") {
    const TempDir dir;
    const auto file = dir.path() / "hurbex.db";
    const auto copy = SqliteStorage::safetyCopyOf(file);
    CHECK(copy.filename() == "hurbex.db.bak");
    SqliteStorage db(file);
    db.setSetting("language", "fr");
    REQUIRE(SqliteStorage::safetyCopy(file, copy));
    db.setSetting("language", "en");
    {
        SqliteStorage old(copy); // a complete database of its own
        CHECK(old.setting("language") == "fr");
    }
    REQUIRE(SqliteStorage::safetyCopy(file, copy)); // replaces the one of the day before
    CHECK(SqliteStorage(copy).setting("language") == "en");
    CHECK_FALSE(std::filesystem::exists(dir.path() / "hurbex.db.bak.tmp"));
}

TEST_CASE("Safety copy: a damaged or missing library never replaces a good copy") {
    const TempDir dir;
    const auto file = dir.path() / "hurbex.db";
    const auto copy = SqliteStorage::safetyCopyOf(file);
    {
        SqliteStorage db(file);
        db.setSetting("language", "fr");
        REQUIRE(SqliteStorage::safetyCopy(file, copy));
    }
    dir.write("hurbex.db", "this is not a database any more, whatever its name says");
    CHECK_FALSE(SqliteStorage::safetyCopy(file, copy));
    std::filesystem::remove(file);
    CHECK_FALSE(SqliteStorage::safetyCopy(file, copy));
    CHECK_FALSE(std::filesystem::exists(file)); // and no empty library is made on the way
    CHECK(SqliteStorage(copy).setting("language") == "fr");
}

TEST_CASE("Safety copy: made before a new version changes the tables") {
    const TempDir dir;
    const auto file = dir.path() / "hurbex.db";
    rawExec(file, kVersion1);
    { const SqliteStorage db(file); }
    REQUIRE(std::filesystem::exists(SqliteStorage::safetyCopyOf(file)));
    // Still the old tables: "PRAGMA user_version" is copied too.
    sqlite3* raw = nullptr;
    REQUIRE(sqlite3_open(SqliteStorage::safetyCopyOf(file).string().c_str(), &raw) == SQLITE_OK);
    sqlite3_stmt* s = nullptr;
    REQUIRE(sqlite3_prepare_v2(raw, "PRAGMA user_version", -1, &s, nullptr) == SQLITE_OK);
    REQUIRE(sqlite3_step(s) == SQLITE_ROW);
    CHECK(sqlite3_column_int(s, 0) == 1);
    sqlite3_finalize(s);
    sqlite3_close(raw);
}
