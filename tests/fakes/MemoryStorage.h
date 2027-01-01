#pragma once
// Fausse base de données en mémoire pour tester les services sans SQLite.

#include "hurbex/core/ports/IStorage.h"

#include <algorithm>
#include <map>
#include <stdexcept>

namespace hurbex::test {

class MemoryStorage final : public IStorage {
public:
    std::map<GameId, Game> games;
    std::vector<Session> sessions;
    std::vector<SaveCopy> saves;
    std::map<std::string, std::string> settings;

    std::vector<Game> loadGames() override {
        std::vector<Game> out;
        for (const auto& [id, g] : games) {
            out.push_back(g);
        }
        return out;
    }
    void upsertGame(const Game& g) override { games[g.id] = g; }
    void removeGame(const GameId& id) override { games.erase(id); }
    void addSession(const Session& s) override { sessions.push_back(s); }
    std::vector<Session> sessionsFor(const GameId& id) override {
        std::vector<Session> out;
        std::ranges::copy_if(sessions, std::back_inserter(out), [&](const Session& s) { return s.game == id; });
        return out;
    }
    std::vector<Session> allSessions() override { return sessions; }
    void addSaveCopy(const SaveCopy& c) override { saves.push_back(c); }
    std::vector<SaveCopy> saveCopiesFor(const GameId& id) override {
        std::vector<SaveCopy> out;
        std::ranges::copy_if(saves, std::back_inserter(out), [&](const SaveCopy& c) { return c.game == id; });
        return out;
    }
    void removeSaveCopy(const SaveCopy& copy) override {
        std::erase_if(saves, [&](const SaveCopy& c) { return c.game == copy.game && c.location == copy.location; });
    }
    std::optional<std::string> setting(const std::string& key) override {
        const auto it = settings.find(key);
        return it == settings.end() ? std::nullopt : std::optional<std::string>(it->second);
    }
    bool refuses = false; // disk full, or the file held by another program
    void setSetting(const std::string& key, const std::string& value) override {
        if (refuses) {
            throw std::runtime_error("SQLite : database or disk is full");
        }
        settings[key] = value;
    }

    std::map<GameId, std::string> notes;
    std::vector<Collection> lists;
    std::map<std::int64_t, std::vector<GameId>> members;

    std::string note(const GameId& id) override { return notes.contains(id) ? notes[id] : std::string(); }
    void setNote(const GameId& id, const std::string& text) override {
        if (text.empty()) {
            notes.erase(id);
        } else {
            notes[id] = text;
        }
    }
    std::map<GameId, std::string> allNotes() override { return notes; }
    std::vector<Collection> collections() override { return lists; }
    Collection createCollection(const std::string& name) override {
        Collection c{static_cast<std::int64_t>(lists.size()) + 1, name, static_cast<int>(lists.size())};
        lists.push_back(c);
        return c;
    }
    void deleteCollection(std::int64_t id) override {
        std::erase_if(lists, [id](const Collection& c) { return c.id == id; });
        members.erase(id);
    }
    void addToCollection(std::int64_t id, const GameId& game) override {
        if (std::ranges::find(members[id], game) == members[id].end()) {
            members[id].push_back(game);
        }
    }
    void removeFromCollection(std::int64_t id, const GameId& game) override { std::erase(members[id], game); }
    std::vector<GameId> gamesInCollection(std::int64_t id) override { return members[id]; }

    std::vector<Notification> notices; // oldest first
    std::int64_t addNotification(const Notification& n) override {
        Notification copy = n;
        copy.id = static_cast<std::int64_t>(notices.size()) + 1;
        notices.push_back(copy);
        return copy.id;
    }
    void updateNotification(const Notification& n) override {
        for (auto& existing : notices) {
            if (existing.id == n.id) {
                existing = n;
            }
        }
    }
    std::vector<Notification> notifications(std::size_t limit) override {
        std::vector<Notification> out(notices.rbegin(), notices.rend());
        if (out.size() > limit) {
            out.resize(limit);
        }
        return out;
    }
    void markNotificationsRead() override {
        for (auto& n : notices) {
            n.read = true;
        }
    }
    void deleteNotification(std::int64_t id) override {
        std::erase_if(notices, [id](const Notification& n) { return n.id == id; });
    }
    void deleteNotifications() override { notices.clear(); }
};

} // namespace hurbex::test
