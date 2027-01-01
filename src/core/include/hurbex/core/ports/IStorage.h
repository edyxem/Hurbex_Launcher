#pragma once
// Port « stockage » : la base locale. Implémenté par src/adapters/sqlite.

#include "hurbex/core/Collection.h"
#include "hurbex/core/Game.h"
#include "hurbex/core/Notification.h"
#include "hurbex/core/SaveCopy.h"
#include "hurbex/core/Session.h"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace hurbex {

class IStorage {
public:
    virtual ~IStorage() = default;

    virtual std::vector<Game> loadGames() = 0;
    virtual void upsertGame(const Game& game) = 0;
    virtual void removeGame(const GameId& id) = 0;

    virtual void addSession(const Session& session) = 0;
    virtual std::vector<Session> sessionsFor(const GameId& id) = 0;
    // Every session of every game, even uninstalled ones (statistics, profile).
    virtual std::vector<Session> allSessions() = 0;

    virtual void addSaveCopy(const SaveCopy& copy) = 0;
    virtual std::vector<SaveCopy> saveCopiesFor(const GameId& id) = 0;
    // Forgets one copy (found by its game and location); its files are the caller's job.
    virtual void removeSaveCopy(const SaveCopy& copy) = 0;

    virtual std::optional<std::string> setting(const std::string& key) = 0;
    virtual void setSetting(const std::string& key, const std::string& value) = 0;

    // "Where I was" note of a game (empty text = no note).
    virtual std::string note(const GameId& id) = 0;
    virtual void setNote(const GameId& id, const std::string& text) = 0;
    // Every note, also of the games no longer installed (export of the data).
    virtual std::map<GameId, std::string> allNotes() = 0;

    // Collections of the player, in their display order.
    virtual std::vector<Collection> collections() = 0;
    virtual Collection createCollection(const std::string& name) = 0;
    virtual void deleteCollection(std::int64_t collectionId) = 0;
    virtual void addToCollection(std::int64_t collectionId, const GameId& game) = 0;
    virtual void removeFromCollection(std::int64_t collectionId, const GameId& game) = 0;
    virtual std::vector<GameId> gamesInCollection(std::int64_t collectionId) = 0;

    // Notifications panel: newest first.
    virtual std::int64_t addNotification(const Notification& notification) = 0;
    virtual void updateNotification(const Notification& notification) = 0;
    virtual std::vector<Notification> notifications(std::size_t limit) = 0;
    virtual void markNotificationsRead() = 0;
    // Deletes one notification (by its id), or all of them.
    virtual void deleteNotification(std::int64_t id) = 0;
    virtual void deleteNotifications() = 0;
};

} // namespace hurbex
