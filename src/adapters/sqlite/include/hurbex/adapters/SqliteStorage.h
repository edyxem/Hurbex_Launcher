#pragma once
// Base locale SQLite (mode WAL) dans %LOCALAPPDATA%\Hurbex\hurbex.db.
// Implémente IStorage. Un seul objet, utilisé depuis le fil « base de données ».

#include "hurbex/core/ports/IStorage.h"

#include <filesystem>
#include <memory>
#include <mutex>

struct sqlite3;

namespace hurbex {

class SqliteStorage final : public IStorage {
public:
    // ":memory:" pour les tests.
    explicit SqliteStorage(const std::filesystem::path& file);
    ~SqliteStorage() override;
    SqliteStorage(const SqliteStorage&) = delete;
    SqliteStorage& operator=(const SqliteStorage&) = delete;

    std::vector<Game> loadGames() override;
    void upsertGame(const Game& game) override;
    void removeGame(const GameId& id) override;

    void addSession(const Session& session) override;
    std::vector<Session> sessionsFor(const GameId& id) override;
    std::vector<Session> allSessions() override;

    void addSaveCopy(const SaveCopy& copy) override;
    std::vector<SaveCopy> saveCopiesFor(const GameId& id) override;
    void removeSaveCopy(const SaveCopy& copy) override;

    std::optional<std::string> setting(const std::string& key) override;
    void setSetting(const std::string& key, const std::string& value) override;

    std::string note(const GameId& id) override;
    void setNote(const GameId& id, const std::string& text) override;
    std::map<GameId, std::string> allNotes() override;

    std::vector<Collection> collections() override;
    Collection createCollection(const std::string& name) override;
    void deleteCollection(std::int64_t collectionId) override;
    void addToCollection(std::int64_t collectionId, const GameId& game) override;
    void removeFromCollection(std::int64_t collectionId, const GameId& game) override;
    std::vector<GameId> gamesInCollection(std::int64_t collectionId) override;

    std::int64_t addNotification(const Notification& notification) override;
    void updateNotification(const Notification& notification) override;
    std::vector<Notification> notifications(std::size_t limit) override;
    void markNotificationsRead() override;
    void deleteNotification(std::int64_t id) override;
    void deleteNotifications() override;

    // Version of the schema of this database, and the newest version this Hurbex knows.
    [[nodiscard]] int schemaVersion();
    [[nodiscard]] static int latestSchemaVersion();

    // Safety copy of a database file into `target` (replaced only once the new copy is complete).
    // False, and the older copy stays, when the database is damaged or the copy fails. Opens the
    // file on its own: may run on any thread while Hurbex uses the database.
    static bool safetyCopy(const std::filesystem::path& file, const std::filesystem::path& target);
    // Where the safety copy of this database goes: "hurbex.db" -> "hurbex.db.bak".
    [[nodiscard]] static std::filesystem::path safetyCopyOf(std::filesystem::path file);

private:
    void exec(const char* sql);
    void migrate();
    int readVersion();

    struct Closer {
        void operator()(sqlite3* db) const;
    };
    std::unique_ptr<sqlite3, Closer> db_;
    std::mutex mutex_;
};

} // namespace hurbex
