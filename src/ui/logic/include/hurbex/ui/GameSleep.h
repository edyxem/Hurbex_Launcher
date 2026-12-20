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

    // A game started. Sleep only for the first one (two games at once: still asleep).
    Action gameStarted();
    // A game ended. Wake up only when no game runs any more.
    Action gameEnded();
    // The player goes back to the running game from Hurbex: asleep again.
    Action gameResumed();
    // A launch came to nothing (the game was never found): forgotten, Hurbex stays where it is.
    void gameAbandoned();
    // The player opened Hurbex by hand (taskbar) during the game: it is awake again.
    void wokenByPlayer() { sleeping_ = false; }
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
