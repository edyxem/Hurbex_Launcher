#include "hurbex/adapters/SqliteStorage.h"
#include "hurbex/core/Utf8Path.h"

#include <array>
#include <chrono>
#include <sqlite3.h>
#include <stdexcept>
#include <string>

namespace hurbex {
namespace {

// Versioned schema. To change the database: ADD a migration at the end of this list
// (never edit an old one: some PCs already ran it). Each migration runs once, in a
// transaction, and is recorded in the table schema_version.
struct Migration {
    int version;
    const char* sql;
};

constexpr std::array kMigrations = {
    // v1 (October 2026): first schema.
    Migration{1, R"sql(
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
        CREATE TABLE settings (key TEXT PRIMARY KEY, value TEXT NOT NULL);)sql"},
    // v2 (November 2026, week 3): date a game was found, note date, order of the collections.
    Migration{2, R"sql(
        ALTER TABLE games ADD COLUMN added_ms INTEGER NOT NULL DEFAULT 0;
        ALTER TABLE notes ADD COLUMN updated_ms INTEGER NOT NULL DEFAULT 0;
        ALTER TABLE collections ADD COLUMN position INTEGER NOT NULL DEFAULT 0;
        ALTER TABLE collection_games ADD COLUMN position INTEGER NOT NULL DEFAULT 0;
        CREATE INDEX saves_game ON saves(game_id);
        CREATE INDEX collection_games_game ON collection_games(game_id);)sql"},
    // v3 (November 2026): notifications panel.
    Migration{3, R"sql(
        CREATE TABLE notifications (
            id INTEGER PRIMARY KEY, kind INTEGER NOT NULL, game_id TEXT NOT NULL DEFAULT '',
            detail TEXT NOT NULL DEFAULT '', count INTEGER NOT NULL DEFAULT 1,
            created_ms INTEGER NOT NULL, read INTEGER NOT NULL DEFAULT 0);
        CREATE INDEX notifications_created ON notifications(created_ms);)sql"},
    // v4 (December 2026, v1.1): who a notification comes from (friend, group).
    Migration{4, R"sql(
        ALTER TABLE notifications ADD COLUMN source TEXT NOT NULL DEFAULT '';)sql"},
};

std::int64_t toMs(Clock::time_point t) {
    return std::chrono::duration_cast<std::chrono::milliseconds>(t.time_since_epoch()).count();
}
Clock::time_point fromMs(std::int64_t ms) { return Clock::time_point(std::chrono::milliseconds(ms)); }

// Petite enveloppe RAII autour d'une requête préparée.
class Statement {
public:
    Statement(sqlite3* db, const char* sql) {
        if (sqlite3_prepare_v2(db, sql, -1, &stmt_, nullptr) != SQLITE_OK) {
            throw std::runtime_error(std::string("SQLite : ") + sqlite3_errmsg(db));
        }
    }
    ~Statement() { sqlite3_finalize(stmt_); }
    Statement(const Statement&) = delete;
    Statement& operator=(const Statement&) = delete;

    Statement& bind(int i, const std::string& v) {
        sqlite3_bind_text(stmt_, i, v.c_str(), static_cast<int>(v.size()), SQLITE_TRANSIENT);
        return *this;
    }
    Statement& bind(int i, std::int64_t v) {
        sqlite3_bind_int64(stmt_, i, v);
        return *this;
    }
    Statement& bind(int i, std::optional<double> v) {
        if (v) {
            sqlite3_bind_double(stmt_, i, *v);
        } else {
            sqlite3_bind_null(stmt_, i);
        }
        return *this;
    }
    bool step() {
        const int rc = sqlite3_step(stmt_);
        if (rc != SQLITE_ROW && rc != SQLITE_DONE) {
            throw std::runtime_error(std::string("SQLite : ") + sqlite3_errmsg(sqlite3_db_handle(stmt_)));
        }
        return rc == SQLITE_ROW;
    }
    [[nodiscard]] std::string text(int col) const {
        const auto* p = sqlite3_column_text(stmt_, col);
        return p != nullptr ? std::string(reinterpret_cast<const char*>(p)) : std::string();
    }
    [[nodiscard]] std::int64_t integer(int col) const { return sqlite3_column_int64(stmt_, col); }
    [[nodiscard]] std::optional<double> real(int col) const {
        if (sqlite3_column_type(stmt_, col) == SQLITE_NULL) {
            return std::nullopt;
        }
        return sqlite3_column_double(stmt_, col);
    }

private:
    sqlite3_stmt* stmt_ = nullptr;
};

} // namespace

void SqliteStorage::Closer::operator()(sqlite3* db) const { sqlite3_close(db); }

SqliteStorage::SqliteStorage(const std::filesystem::path& file) {
    sqlite3* raw = nullptr;
    const auto u8 = file.u8string(); // SQLite attend de l'UTF-8 (chemins avec accents)
    const std::string path(u8.begin(), u8.end());
    if (sqlite3_open(path.c_str(), &raw) != SQLITE_OK) {
        sqlite3_close(raw);
        throw std::runtime_error("Impossible d'ouvrir la base locale");
    }
    db_.reset(raw);
    // Another program holding the file for a moment (DB Browser for SQLite, a backup tool):
    // wait up to 3 s instead of failing at once with "database is locked".
    sqlite3_busy_timeout(db_.get(), 3000);
    exec("PRAGMA journal_mode=WAL;");
    exec("PRAGMA synchronous=NORMAL;");
    exec("PRAGMA foreign_keys=ON;");
    migrate();
}

SqliteStorage::~SqliteStorage() = default;

void SqliteStorage::exec(const char* sql) {
    char* err = nullptr;
    if (sqlite3_exec(db_.get(), sql, nullptr, nullptr, &err) != SQLITE_OK) {
        std::string msg = err != nullptr ? err : "?";
        sqlite3_free(err);
        throw std::runtime_error("SQLite : " + msg);
    }
}

int SqliteStorage::schemaVersion() {
    std::scoped_lock lock(mutex_);
    return readVersion();
}

int SqliteStorage::latestSchemaVersion() { return kMigrations.back().version; }

int SqliteStorage::readVersion() {
    // Databases made before the schema_version table only have PRAGMA user_version (v1).
    Statement table(db_.get(), "SELECT count(*) FROM sqlite_master WHERE type = 'table' AND name = 'schema_version'");
    table.step();
    if (table.integer(0) > 0) {
        Statement v(db_.get(), "SELECT coalesce(max(version), 0) FROM schema_version");
        v.step();
        return static_cast<int>(v.integer(0));
    }
    Statement v(db_.get(), "PRAGMA user_version;");
    v.step();
    return static_cast<int>(v.integer(0));
}

std::filesystem::path SqliteStorage::safetyCopyOf(std::filesystem::path file) { return file += ".bak"; }

bool SqliteStorage::safetyCopy(const std::filesystem::path& file, const std::filesystem::path& target) {
    auto beside = target;
    beside += ".tmp";
    std::error_code ec;
    std::filesystem::remove(beside, ec); // left by a power cut: VACUUM INTO refuses an existing file
    try {
        sqlite3* raw = nullptr;
        const auto u8 = file.u8string();
        const int rc = sqlite3_open_v2(std::string(u8.begin(), u8.end()).c_str(), &raw, SQLITE_OPEN_READWRITE, nullptr);
        const std::unique_ptr<sqlite3, Closer> db(raw);
        if (rc != SQLITE_OK) {
            return false;
        }
        sqlite3_busy_timeout(db.get(), 3000);
        { // closed before VACUUM, which refuses to run beside another statement
            Statement check(db.get(), "PRAGMA quick_check(1)");
            if (!check.step() || check.text(0) != "ok") {
                return false; // damaged: a good older copy must not be replaced by a bad one
            }
        }
        const auto to = beside.u8string();
        Statement copy(db.get(), "VACUUM INTO ?1");
        copy.bind(1, std::string(to.begin(), to.end())).step();
    } catch (const std::exception&) {
        std::filesystem::remove(beside, ec);
        return false;
    }
    std::filesystem::rename(beside, target, ec);
    return !ec;
}

void SqliteStorage::migrate() {
    const int current = readVersion();
    if (current > latestSchemaVersion()) {
        // Made by a newer Hurbex: do not touch it (an older version could damage it).
        throw std::runtime_error("SQLite: database made by a newer version of Hurbex");
    }
    if (current > 0 && current < latestSchemaVersion()) {
        // A new version of Hurbex is about to change the tables: the file as it was is kept.
        if (const char* path = sqlite3_db_filename(db_.get(), "main"); path != nullptr && *path != '\0') {
            const auto file = pathFromUtf8(path);
            safetyCopy(file, safetyCopyOf(file)); // not made (full disk): the change is still all or nothing
        }
    }
    exec("CREATE TABLE IF NOT EXISTS schema_version (version INTEGER PRIMARY KEY, applied_ms INTEGER NOT NULL);");
    const auto now = toMs(Clock::now());
    if (current > 0) {
        // Old database: remember the version it already had (applied before this table existed).
        Statement s(db_.get(), "INSERT OR IGNORE INTO schema_version VALUES (?1, ?2)");
        s.bind(1, std::int64_t{current}).bind(2, now).step();
    }
    for (const Migration& m : kMigrations) {
        if (m.version <= current) {
            continue;
        }
        exec("BEGIN;");
        try {
            exec(m.sql);
            Statement s(db_.get(), "INSERT INTO schema_version VALUES (?1, ?2)");
            s.bind(1, std::int64_t{m.version}).bind(2, now).step();
            exec(("PRAGMA user_version=" + std::to_string(m.version) + ";").c_str());
            exec("COMMIT;");
        } catch (...) {
            exec("ROLLBACK;"); // all or nothing: the database stays at the previous version
            throw;
        }
    }
}

std::vector<Game> SqliteStorage::loadGames() {
    std::scoped_lock lock(mutex_);
    std::vector<Game> games;
    Statement s(db_.get(), "SELECT id, platform, platform_game_id, name, install_dir, executable, needs_update, "
                           "favorite, hidden, custom_order FROM games");
    while (s.step()) {
        Game g;
        g.id = s.text(0);
        const auto key = s.text(1);
        for (int p = 0; p <= static_cast<int>(PlatformId::Demo); ++p) {
            if (toKey(static_cast<PlatformId>(p)) == key) {
                g.platform = static_cast<PlatformId>(p);
            }
        }
        g.platformGameId = s.text(2);
        g.name = s.text(3);
        g.installDir = pathFromUtf8(s.text(4));
        g.executable = pathFromUtf8(s.text(5));
        g.needsUpdate = s.integer(6) != 0;
        g.favorite = s.integer(7) != 0;
        g.hidden = s.integer(8) != 0;
        g.customOrder = static_cast<int>(s.integer(9));
        games.push_back(std::move(g));
    }
    return games;
}

void SqliteStorage::upsertGame(const Game& g) {
    std::scoped_lock lock(mutex_);
    // added_ms is written only the first time (the day Hurbex found the game).
    Statement s(db_.get(),
                "INSERT INTO games (id, platform, platform_game_id, name, install_dir, executable, needs_update, "
                "favorite, hidden, custom_order, added_ms) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11) "
                "ON CONFLICT(id) DO UPDATE SET "
                "platform=?2, platform_game_id=?3, name=?4, install_dir=?5, executable=?6, needs_update=?7, "
                "favorite=?8, hidden=?9, custom_order=?10");
    s.bind(1, g.id).bind(2, std::string(toKey(g.platform))).bind(3, g.platformGameId).bind(4, g.name);
    s.bind(5, pathToGenericUtf8(g.installDir)).bind(6, pathToGenericUtf8(g.executable));
    s.bind(7, std::int64_t{g.needsUpdate}).bind(8, std::int64_t{g.favorite}).bind(9, std::int64_t{g.hidden});
    s.bind(10, std::int64_t{g.customOrder}).bind(11, toMs(Clock::now()));
    s.step();
}

void SqliteStorage::removeGame(const GameId& id) {
    std::scoped_lock lock(mutex_);
    Statement s(db_.get(), "DELETE FROM games WHERE id = ?1");
    s.bind(1, id).step(); // les sessions sont gardées volontairement
}

void SqliteStorage::addSession(const Session& x) {
    std::scoped_lock lock(mutex_);
    Statement s(db_.get(), "INSERT INTO sessions (game_id, start_ms, end_ms, avg_fps, low1_fps, freed_ram) "
                           "VALUES (?1, ?2, ?3, ?4, ?5, ?6)");
    s.bind(1, x.game).bind(2, toMs(x.start)).bind(3, toMs(x.end)).bind(4, x.averageFps).bind(5, x.onePercentLowFps);
    s.bind(6, static_cast<std::int64_t>(x.freedRamBytes));
    s.step();
}

std::vector<Session> SqliteStorage::sessionsFor(const GameId& id) {
    std::scoped_lock lock(mutex_);
    std::vector<Session> out;
    Statement s(db_.get(), "SELECT start_ms, end_ms, avg_fps, low1_fps, freed_ram FROM sessions WHERE game_id = ?1 "
                           "ORDER BY start_ms");
    s.bind(1, id);
    while (s.step()) {
        Session x;
        x.game = id;
        x.start = fromMs(s.integer(0));
        x.end = fromMs(s.integer(1));
        x.averageFps = s.real(2);
        x.onePercentLowFps = s.real(3);
        x.freedRamBytes = static_cast<std::uint64_t>(s.integer(4));
        out.push_back(std::move(x));
    }
    return out;
}

std::vector<Session> SqliteStorage::allSessions() {
    std::scoped_lock lock(mutex_);
    std::vector<Session> out;
    Statement s(db_.get(), "SELECT game_id, start_ms, end_ms, avg_fps, low1_fps, freed_ram FROM sessions ORDER BY start_ms");
    while (s.step()) {
        Session x;
        x.game = s.text(0);
        x.start = fromMs(s.integer(1));
        x.end = fromMs(s.integer(2));
        x.averageFps = s.real(3);
        x.onePercentLowFps = s.real(4);
        x.freedRamBytes = static_cast<std::uint64_t>(s.integer(5));
        out.push_back(std::move(x));
    }
    return out;
}

void SqliteStorage::addSaveCopy(const SaveCopy& c) {
    std::scoped_lock lock(mutex_);
    Statement s(db_.get(), "INSERT INTO saves (game_id, created_ms, location, size_bytes, automatic) "
                           "VALUES (?1, ?2, ?3, ?4, ?5)");
    s.bind(1, c.game).bind(2, toMs(c.createdAt)).bind(3, pathToGenericUtf8(c.location));
    s.bind(4, static_cast<std::int64_t>(c.sizeBytes)).bind(5, std::int64_t{c.automatic});
    s.step();
}

std::vector<SaveCopy> SqliteStorage::saveCopiesFor(const GameId& id) {
    std::scoped_lock lock(mutex_);
    std::vector<SaveCopy> out;
    Statement s(db_.get(), "SELECT created_ms, location, size_bytes, automatic FROM saves WHERE game_id = ?1 "
                           "ORDER BY created_ms DESC");
    s.bind(1, id);
    while (s.step()) {
        out.push_back(SaveCopy{id, fromMs(s.integer(0)), pathFromUtf8(s.text(1)),
                               static_cast<std::uint64_t>(s.integer(2)), s.integer(3) != 0});
    }
    return out;
}

void SqliteStorage::removeSaveCopy(const SaveCopy& c) {
    std::scoped_lock lock(mutex_);
    Statement s(db_.get(), "DELETE FROM saves WHERE game_id = ?1 AND location = ?2");
    s.bind(1, c.game).bind(2, pathToGenericUtf8(c.location)).step();
}

std::optional<std::string> SqliteStorage::setting(const std::string& key) {
    std::scoped_lock lock(mutex_);
    Statement s(db_.get(), "SELECT value FROM settings WHERE key = ?1");
    s.bind(1, key);
    if (s.step()) {
        return s.text(0);
    }
    return std::nullopt;
}

void SqliteStorage::setSetting(const std::string& key, const std::string& value) {
    std::scoped_lock lock(mutex_);
    Statement s(db_.get(), "INSERT INTO settings VALUES (?1, ?2) ON CONFLICT(key) DO UPDATE SET value = ?2");
    s.bind(1, key).bind(2, value).step();
}

} // namespace hurbex

namespace hurbex {

std::string SqliteStorage::note(const GameId& id) {
    std::scoped_lock lock(mutex_);
    Statement s(db_.get(), "SELECT text FROM notes WHERE game_id = ?1");
    s.bind(1, id);
    return s.step() ? s.text(0) : std::string();
}

std::map<GameId, std::string> SqliteStorage::allNotes() {
    std::scoped_lock lock(mutex_);
    std::map<GameId, std::string> notes;
    Statement s(db_.get(), "SELECT game_id, text FROM notes");
    while (s.step()) {
        notes.emplace(s.text(0), s.text(1));
    }
    return notes;
}

void SqliteStorage::setNote(const GameId& id, const std::string& text) {
    std::scoped_lock lock(mutex_);
    if (text.empty()) {
        Statement s(db_.get(), "DELETE FROM notes WHERE game_id = ?1");
        s.bind(1, id).step();
        return;
    }
    Statement s(db_.get(), "INSERT INTO notes (game_id, text, updated_ms) VALUES (?1, ?2, ?3) "
                           "ON CONFLICT(game_id) DO UPDATE SET text = ?2, updated_ms = ?3");
    s.bind(1, id).bind(2, text).bind(3, toMs(Clock::now())).step();
}

std::vector<Collection> SqliteStorage::collections() {
    std::scoped_lock lock(mutex_);
    std::vector<Collection> out;
    Statement s(db_.get(), "SELECT id, name, position FROM collections ORDER BY position, id");
    while (s.step()) {
        out.push_back(Collection{s.integer(0), s.text(1), static_cast<int>(s.integer(2))});
    }
    return out;
}

Collection SqliteStorage::createCollection(const std::string& name) {
    std::scoped_lock lock(mutex_);
    Statement insert(db_.get(), "INSERT INTO collections (name, position) "
                                "VALUES (?1, (SELECT coalesce(max(position) + 1, 0) FROM collections))");
    insert.bind(1, name).step();
    const std::int64_t id = sqlite3_last_insert_rowid(db_.get());
    Statement read(db_.get(), "SELECT position FROM collections WHERE id = ?1");
    read.bind(1, id).step();
    return Collection{id, name, static_cast<int>(read.integer(0))};
}

void SqliteStorage::deleteCollection(std::int64_t collectionId) {
    std::scoped_lock lock(mutex_);
    exec("BEGIN;");
    Statement members(db_.get(), "DELETE FROM collection_games WHERE collection_id = ?1");
    members.bind(1, collectionId).step();
    Statement list(db_.get(), "DELETE FROM collections WHERE id = ?1");
    list.bind(1, collectionId).step();
    exec("COMMIT;");
}

void SqliteStorage::addToCollection(std::int64_t collectionId, const GameId& game) {
    std::scoped_lock lock(mutex_);
    Statement s(db_.get(), "INSERT OR IGNORE INTO collection_games (collection_id, game_id, position) VALUES (?1, ?2, "
                           "(SELECT coalesce(max(position) + 1, 0) FROM collection_games WHERE collection_id = ?1))");
    s.bind(1, collectionId).bind(2, game).step();
}

void SqliteStorage::removeFromCollection(std::int64_t collectionId, const GameId& game) {
    std::scoped_lock lock(mutex_);
    Statement s(db_.get(), "DELETE FROM collection_games WHERE collection_id = ?1 AND game_id = ?2");
    s.bind(1, collectionId).bind(2, game).step();
}

std::vector<GameId> SqliteStorage::gamesInCollection(std::int64_t collectionId) {
    std::scoped_lock lock(mutex_);
    std::vector<GameId> out;
    Statement s(db_.get(), "SELECT game_id FROM collection_games WHERE collection_id = ?1 ORDER BY position");
    s.bind(1, collectionId);
    while (s.step()) {
        out.push_back(s.text(0));
    }
    return out;
}

std::int64_t SqliteStorage::addNotification(const Notification& n) {
    std::scoped_lock lock(mutex_);
    Statement s(db_.get(), "INSERT INTO notifications (kind, game_id, detail, count, created_ms, read, source) "
                           "VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7)");
    s.bind(1, static_cast<std::int64_t>(n.kind)).bind(2, n.game).bind(3, n.detail);
    s.bind(4, std::int64_t{n.count}).bind(5, toMs(n.createdAt)).bind(6, std::int64_t{n.read}).bind(7, n.source);
    s.step();
    return sqlite3_last_insert_rowid(db_.get());
}

void SqliteStorage::updateNotification(const Notification& n) {
    std::scoped_lock lock(mutex_);
    Statement s(db_.get(), "UPDATE notifications SET kind = ?2, game_id = ?3, detail = ?4, count = ?5, "
                           "created_ms = ?6, read = ?7, source = ?8 WHERE id = ?1");
    s.bind(1, n.id).bind(2, static_cast<std::int64_t>(n.kind)).bind(3, n.game).bind(4, n.detail);
    s.bind(5, std::int64_t{n.count}).bind(6, toMs(n.createdAt)).bind(7, std::int64_t{n.read}).bind(8, n.source);
    s.step();
}

std::vector<Notification> SqliteStorage::notifications(std::size_t limit) {
    std::scoped_lock lock(mutex_);
    std::vector<Notification> out;
    Statement s(db_.get(), "SELECT id, kind, game_id, detail, count, created_ms, read, source FROM notifications "
                           "ORDER BY created_ms DESC, id DESC LIMIT ?1");
    s.bind(1, static_cast<std::int64_t>(limit));
    while (s.step()) {
        Notification n;
        n.id = s.integer(0);
        n.kind = static_cast<NotificationKind>(s.integer(1));
        n.game = s.text(2);
        n.detail = s.text(3);
        n.count = static_cast<int>(s.integer(4));
        n.createdAt = fromMs(s.integer(5));
        n.read = s.integer(6) != 0;
        n.source = s.text(7);
        out.push_back(std::move(n));
    }
    return out;
}

void SqliteStorage::markNotificationsRead() {
    std::scoped_lock lock(mutex_);
    exec("UPDATE notifications SET read = 1 WHERE read = 0;");
}

void SqliteStorage::deleteNotification(std::int64_t id) {
    std::scoped_lock lock(mutex_);
    Statement s(db_.get(), "DELETE FROM notifications WHERE id = ?1");
    s.bind(1, id);
    s.step();
}

void SqliteStorage::deleteNotifications() {
    std::scoped_lock lock(mutex_);
    exec("DELETE FROM notifications;");
}

} // namespace hurbex
