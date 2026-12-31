#pragma once
// What Hurbex does around a game: the session screen ("launching" for a moment, then the recap at
// the end), its sleep in between (GameSleep.h), the menu music and the controllers.

#include "Alarm.h"
#include "Shell.h"
#include "hurbex/ui/SessionViewModel.h"

#include <thread>

namespace hurbex {

class ControllersPart;
class CoversPart;
class GamePart;
class GameSleepPolicy;
class ProfileViewModel;
class WindowSleep;
namespace events {
struct PartieCommencee;
struct PartieTerminee;
} // namespace events

class PlayPart {
  public:
    PlayPart(const Shell& shell, const CoversPart& covers, GamePart& game, ProfileViewModel& profile,
             ControllersPart& controllers, WindowSleep& window, GameSleepPolicy& policy);
    PlayPart(const PlayPart&) = delete;
    PlayPart& operator=(const PlayPart&) = delete;

    void windowMinimised(); // by the player: during a game, Hurbex sleeps again
    void windowShown();     // before a frame: during a game, Hurbex wakes up

  private:
    void followGames();
    void gameStarted(const events::PartieCommencee& e);
    void gameEnded(const events::PartieTerminee& e);
    void showNewBadges();
    void fallAsleep();

    const Shell& shell_;
    ProfileViewModel& profile_;
    ControllersPart& controllers_;
    WindowSleep& window_;
    GameSleepPolicy& policy_;
    SessionViewModel session_;
    Alarm settleAlarm_;
    std::jthread launchTimer_; // ends the launching screen; replaced (stopped) at each launch
};

} // namespace hurbex
