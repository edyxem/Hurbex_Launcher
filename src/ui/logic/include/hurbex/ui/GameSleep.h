#pragma once
// "Sleep during a game" (budget: minimised during a game = <= 25 MB, GPU released).
// When a game starts, Hurbex hides itself in the taskbar and frees what it can; when the
// LAST running game ends, it comes back. This class only decides (tested); src/app
// does the Windows part (WindowSleep).

namespace hurbex {

class GameSleepPolicy {
public:
    enum class Action { None, Sleep, Wake };

    explicit GameSleepPolicy(bool enabled = true) : enabled_(enabled) {}

    // A game started: sleep, unless asleep already. Also for a second game, when the player came back
    // to Hurbex during the first one to start it: both run, Hurbex gets out of their way again.
    Action gameStarted();
    // A game ended. Wake up only when no game runs any more.
    Action gameEnded();
    // The game never came (cancelled in its store): it does not count any more.
    void launchAbandoned() { running_ = running_ > 0 ? running_ - 1 : 0; }
    // The player opened Hurbex by hand (taskbar) during the game: it is awake again.
    void wokenByPlayer() { sleeping_ = false; }
    // ... then minimised it while the game still runs: asleep again.
    Action minimisedByPlayer();
    // Settings > Game: "sleep during a game".
    void setEnabled(bool enabled) { enabled_ = enabled; }

    [[nodiscard]] bool sleeping() const { return sleeping_; }
    [[nodiscard]] int runningGames() const { return running_; }

private:
    bool enabled_;
    bool sleeping_ = false;
    int running_ = 0;
};

} // namespace hurbex
