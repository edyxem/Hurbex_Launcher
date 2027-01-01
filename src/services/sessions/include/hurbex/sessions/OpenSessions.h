#pragma once
// The game being played, written down so that it is never lost (F-ST-01). A session is recorded
// when its game ends; if Hurbex closes before that (the player quits, Windows shuts down, a power
// cut), only this record knows that a game was open.
//   - a game starts      -> a line in the setting "sessions.open": when it started, last seen;
//   - once a minute      -> "last seen" is written again;
//   - the game ends      -> the line goes away (SessionService has recorded the session);
//   - Hurbex starts again-> leftOpen() gives the lines that stayed. src/app either follows the
//     game again (it still runs) or calls recover(): a session that ends when last seen.
// A database error never goes out of here: it is tried again a minute later.
// Thread-safe: the app calls it from the UI thread and from the tracker thread.

#include "hurbex/core/EventBus.h"
#include "hurbex/core/Session.h"
#include "hurbex/core/ports/IStorage.h"

#include <chrono>
#include <functional>
#include <mutex>
#include <string_view>
#include <vector>

namespace hurbex {

struct OpenSession {
    GameId game;
    Clock::time_point start{};
    Clock::time_point lastSeen{};
};

class OpenSessions {
public:
    using Now = std::function<Clock::time_point()>;

    OpenSessions(IStorage& storage, EventBus& bus, Now now = Clock::now);
    ~OpenSessions();
    OpenSessions(const OpenSessions&) = delete;
    OpenSessions& operator=(const OpenSessions&) = delete;

    // Only for a game that really runs (not one its store is still updating) and whose end Hurbex
    // will see: otherwise time would be counted for nothing.
    void add(const GameId& id, Clock::time_point start);
    void forget(const GameId& id);

    // "Still there": call it as often as you like, it writes at most once a minute.
    void tick();
    void saveNow(); // Hurbex closes while a game runs
    [[nodiscard]] bool any() const; // something for tick() to write

    // What the last run of Hurbex left open. Ask it once, before any game starts.
    [[nodiscard]] std::vector<OpenSession> leftOpen() const;
    // The game ended without Hurbex: publishes PartieRetrouvee (recorded by SessionService),
    // unless nothing was played or the session is already there. Then the line goes away.
    void recover(const OpenSession& open);

    static constexpr std::string_view kSettingKey = "sessions.open";
    static constexpr std::chrono::seconds kEvery{55}; // just under the minute of the app's timer

private:
    void writeLocked();

    IStorage& storage_;
    EventBus& bus_;
    Now now_;
    EventBus::SubscriptionId subscription_ = 0;
    mutable std::mutex mutex_;
    std::vector<OpenSession> open_;
    Clock::time_point written_{};
    bool unsaved_ = false; // the last writing failed
};

} // namespace hurbex
