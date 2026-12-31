#pragma once
// Controllers (services/gamepad + adapters/gamepad_sdl). The buttons become the keys Hurbex
// already knows (arrows, Enter, Esc, the menu key), so every screen that works with the
// keyboard works with a controller. The adapter stops while Hurbex sleeps during a game: the
// game has the controllers alone.

#include "Shell.h"
#include "hurbex/adapters/SdlGamepads.h"
#include "hurbex/gamepad/GamepadService.h"
#include "hurbex/ui/GamepadNavigation.h"
#include "hurbex/ui/InputMode.h"

namespace hurbex {

class FriendsPart;
class NotificationsViewModel;
class PaletteViewModel;

class ControllersPart {
  public:
    // `window`: Hurbex's own (HWND). The controllers drive it only when it is in front.
    ControllersPart(const Shell& shell, PaletteViewModel& palette, NotificationsViewModel& notes,
                    const FriendsPart& friends, void* window);
    ControllersPart(const ControllersPart&) = delete;
    ControllersPart& operator=(const ControllersPart&) = delete;

    void start();
    void stop();

  private:
    void showButtons();             // the hints of every screen: the keys, or the buttons of the controller
    void showBadges();              // the header's icons: the controllers, their battery, the one used last
    void act(GamepadAction action); // a button was pressed (UI thread)

    const Shell& shell_;
    PaletteViewModel& palette_;
    NotificationsViewModel& notes_;
    const FriendsPart& friends_;
    void* window_;
    GamepadService gamepads_;
    InputMode inputMode_;
    GamepadNavigation navigation_; // screens without arrow keys of their own
    SdlGamepads reader_;           // after `gamepads_`: stopped before it goes
};

} // namespace hurbex
