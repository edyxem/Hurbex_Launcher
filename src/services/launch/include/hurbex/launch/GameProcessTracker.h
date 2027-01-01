#pragma once
// Follows a game that its PLATFORM started (Steam, Epic, Ubisoft…): Hurbex does not get
// its process id, so it looks for a running program inside the game's install folder.
//
// For each tracked game:
//   Searching  - every poll (2 s), look for a process in the install folder. Found ->
//                Running, the session starts when that process started (not at the click:
//                Steam may update the game first). Not found after 3 min -> GaveUp.
//   Running    - the process is watched by ProcessWatcher (no polling). When it ends ->
//                Relaunching.
//   Relaunching- many games start a small launcher that starts the real game and quits.
//                For 15 s, look for another process in the folder: found -> Running again
//                (same session); not found -> Ended, at the time the last process ended.
//
// This class only DECIDES (pure logic, thread-safe, unit-tested); src/app polls the
// processes and watches them.

#include "hurbex/core/Game.h"
#include "hurbex/core/Session.h"
#include "hurbex/core/ports/ISystem.h"

#include <chrono>
#include <cstdint>
#include <mutex>
#include <optional>
#include <unordered_map>
#include <vector>

namespace hurbex {

class GameProcessTracker {
public:
    struct Options {
        std::chrono::seconds searchFor{180};
        std::chrono::seconds relaunchGrace{15};
    };

    struct Update {
        enum class Kind {
            Started,   // first process found: `at` = session start, watch `pid`
            Relaunched,// the game's process changed (launcher -> game): watch `pid`, same session
            Ended,     // the game is closed: `at` = session end
            GaveUp,    // no process found: no session
        };
        Kind kind = Kind::Started;
        GameId game;
        std::uint32_t pid = 0;
        Clock::time_point at{};
    };

    GameProcessTracker() = default;
    explicit GameProcessTracker(Options options) : options_(options) {}

    // Starts following a game launched at `launchedAt`. Returns false if it cannot be
    // followed (no install folder known, e.g. the demo games).
    bool track(const Game& game, Clock::time_point launchedAt);

    // Follows a game that is ALREADY running, seen at `seenAt`, and whose start is known: no
    // Started and no GaveUp. Its process is found again -> Relaunched; gone meanwhile -> Ended at
    // `seenAt`. Returns false like track().
    bool follow(const Game& game, Clock::time_point seenAt);

    // The watched process `pid` of this game has ended at `at`.
    void processExited(const GameId& id, std::uint32_t pid, Clock::time_point at);

    // One poll: the processes running now. Returns what changed.
    std::vector<Update> tick(const std::vector<ProcessInfo>& processes, Clock::time_point now);

    // True while a game is Searching or Relaunching (polling is needed only then).
    [[nodiscard]] bool needsPolling() const;
    [[nodiscard]] bool isTracking(const GameId& id) const;

    // The process of this game among `processes`: inside its install folder, not a crash
    // reporter or helper; the one named like the game's executable first. `exclude` = pids
    // already known to have ended.
    [[nodiscard]] static std::optional<ProcessInfo> findGameProcess(const std::vector<ProcessInfo>& processes,
                                                                    const Game& game,
                                                                    const std::vector<std::uint32_t>& exclude = {});

    // The other way round: the game this process belongs to (inside its install folder, not a
    // crash reporter or helper). With one folder inside another, the closest one wins.
    [[nodiscard]] static const Game* gameOf(const ProcessInfo& process, const std::vector<Game>& games);

private:
    enum class State { Searching, Running, Relaunching };
    struct Tracked {
        Game game;
        State state = State::Searching;
        Clock::time_point launchedAt{};
        Clock::time_point lastExit{};
        std::uint32_t pid = 0;
        std::vector<std::uint32_t> ended; // pids that already ended (a crashed launcher may linger in a list)
    };

    Options options_;
    mutable std::mutex mutex_;
    std::unordered_map<GameId, Tracked> tracked_;
};

} // namespace hurbex
