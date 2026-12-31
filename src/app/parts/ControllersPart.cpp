#include "ControllersPart.h"

#include "FriendsPart.h"
#include "Shortcuts.h"
#include "WindowSleep.h"
#include "hurbex/core/Events.h"
#include "hurbex/ui/NotificationsViewModel.h"
#include "hurbex/ui/PaletteViewModel.h"

#include <RmlUi/Core/ElementDocument.h>

namespace hurbex {
namespace {

// Right stick held: pixels per step (about 33 steps a second, GamepadService::kScrollRepeat).
constexpr float kPadScrollStep = 40.0f;

} // namespace

ControllersPart::ControllersPart(const Shell& shell, PaletteViewModel& palette, NotificationsViewModel& notes,
                                 const FriendsPart& friends, void* window)
    : shell_(shell), palette_(palette), notes_(notes), friends_(friends), window_(window),
      gamepads_(shell.app.bus, [window] { return isInFront(window); }) {
    shortcuts().keyTyped = [this] {
        if (inputMode_.keyTyped()) {
            showButtons();
        }
    };
    shell.app.bus.subscribe<events::ManettesChangees>([this](const auto&) {
        shell_.dispatcher.post([this] { // adapter thread -> UI thread
            showBadges();
            inputMode_.controllersChanged(gamepads_.controllers().size());
            showButtons(); // also when the family of the controller used last changed
        });
    });
    // Low battery (under 15 %): a notification and its sound, once per discharge.
    shell.app.bus.subscribe<events::ManetteBatterieFaible>([this](const auto& e) {
        shell_.dispatcher.post([this, pad = e.gamepad] {
            shell_.sounds.play("notify/ping.wav");
            shell_.app.notifications->add({.kind = NotificationKind::GamepadBatteryLow,
                                           .detail = pad.name,
                                           .count = pad.batteryPercent});
        });
    });
    gamepads_.setOnAction([this](GamepadAction action) {
        shell_.dispatcher.post([this, action] { act(action); }); // SDL thread -> UI thread
    });
    start();
}

void ControllersPart::start() {
    if (shell_.options.bench) {
        return; // the benchmark measures Hurbex alone
    }
    reader_.start({
        .connected = [this](const GamepadInfo& info) { gamepads_.connected(info); },
        .disconnected = [this](GamepadId id) { gamepads_.disconnected(id); },
        .powerChanged = [this](GamepadId id, GamepadPower power,
                               int percent) { gamepads_.powerChanged(id, power, percent); },
        .buttons = [this](GamepadId id, GamepadButtonMask held) { gamepads_.buttons(id, held); },
    });
}

void ControllersPart::stop() {
    reader_.stop();
    gamepads_.reset();
}

// PlayStation symbols or letters (InputMode.h); from the first frame when a controller is already
// plugged in.
void ControllersPart::showButtons() {
    GamepadNavigation::showButtons(shell_.context, inputMode_.gamepad(),
                                   showsPlayStationSymbols(gamepads_.controllers(), gamepads_.active()));
}

void ControllersPart::showBadges() {
    shell_.nav.setGamepads(
        gamepadBadges(gamepads_.controllers(), gamepads_.active(), shell_.nav.gamepadTexts()));
}

void ControllersPart::act(GamepadAction action) {
    using Action = GamepadAction;
    Rml::Context& context = shell_.context;
    HomeViewModel& home = shell_.home;
    if (action != Action::ShowHurbex) {
        inputMode_.padUsed();
        showButtons();
        showBadges(); // the controller used last stands out
    }
    const Screen current = shell_.screens.current();
    Rml::ElementDocument* screenDoc = shell_.screens.document(current);
    // The arrows go as keys where the screen has its own (Home's games, the search palette);
    // elsewhere (Settings, Statistics, a dialog, a panel…) they move the focus from control to control.
    const Rml::Element* focus = context.GetFocusElement();
    const bool focusOnScreen = focus == nullptr || focus->GetOwnerDocument() == screenDoc;
    const bool focusInHeader = focus != nullptr && focus->GetOwnerDocument() == shell_.screens.header();
    const bool onHome = current == Screen::Home && focusOnScreen && !palette_.isOpen() &&
                        !GamepadNavigation::dialogOpen(context) && screenDoc != nullptr;
    // Home: the game menu (Square / X) takes the arrows while it is open; the toolbar is
    // reached with Up from the games and left with Down (or Circle / B).
    Rml::Element* homeMenu = onHome && home.menuOpen() ? screenDoc->GetElementById("card-menu") : nullptr;
    Rml::Element* homeToolbar = onHome ? screenDoc->GetElementById("toolbar") : nullptr;
    const bool inToolbar = homeMenu == nullptr && GamepadNavigation::inside(focus, homeToolbar);
    const bool keys = palette_.isOpen() || (onHome && homeMenu == nullptr && !inToolbar);
    const auto direction = [&](Rml::Input::KeyIdentifier key, FocusDirection to) {
        if (homeMenu != nullptr) {
            navigation_.move(context, to, nullptr, screenDoc, homeMenu);
        } else if (inToolbar) {
            if (to == FocusDirection::Up) {
                navigation_.move(context, to, shell_.screens.header(), screenDoc); // up to the header
            } else if (!navigation_.move(context, to, nullptr, screenDoc, homeToolbar) &&
                       to == FocusDirection::Down) {
                screenDoc->Focus(); // nothing below in the toolbar: back to the games
            }
        } else if (keys && onHome && to == FocusDirection::Up && home.atTopRow() && homeToolbar != nullptr) {
            navigation_.move(context, to, nullptr, screenDoc, homeToolbar); // from the games to the toolbar
        } else if (keys) {
            pressKey(context, key);
        } else {
            navigation_.move(context, to, shell_.screens.header(), screenDoc);
        }
    };
    const bool welcome = current == Screen::Welcome; // no jumping away from the first start
    const auto go = [&](Screen screen) {
        if (welcome) {
            return;
        }
        if (palette_.isOpen()) {
            palette_.close();
        }
        shell_.screens.show(screen);
    };
    switch (action) {
    case Action::Up:
        direction(Rml::Input::KI_UP, FocusDirection::Up);
        break;
    case Action::Down:
        direction(Rml::Input::KI_DOWN, FocusDirection::Down);
        break;
    case Action::Left:
        direction(Rml::Input::KI_LEFT, FocusDirection::Left);
        break;
    case Action::Right:
        direction(Rml::Input::KI_RIGHT, FocusDirection::Right);
        break;
    case Action::Confirm:
        if (homeMenu != nullptr) {
            // A choice of the menu, or Play (the first one) when none is chosen yet.
            if (!(GamepadNavigation::inside(focus, homeMenu) && navigation_.press(context))) {
                GamepadNavigation::pressFirst(*homeMenu);
            }
        } else if (keys || !navigation_.press(context)) {
            pressKey(context, Rml::Input::KI_RETURN); // nothing focused: the screen's own Enter
        }
        break;
    case Action::Back:
        if (focusInHeader && screenDoc != nullptr) {
            screenDoc->Focus(); // from the header back to the screen
        } else if (inToolbar) {
            pressKey(context, Rml::Input::KI_ESCAPE); // closes the sort menu or the search
            screenDoc->Focus();                       // and back to the games
        } else {
            pressKey(context, Rml::Input::KI_ESCAPE);
        }
        break;
    case Action::GameMenu:
        pressKey(context, Rml::Input::KI_APPS);
        break;
    case Action::Search:
        if (!welcome && !palette_.isOpen()) {
            palette_.open();
        }
        break;
    case Action::PrevScreen:
    case Action::NextScreen:
        if (palette_.isOpen()) {
            pressKey(context, Rml::Input::KI_TAB); // the search: from the games to the actions and back
            break;
        }
        // The tabs of the screen (a game page, the settings, a friend), else the ones of the header.
        if (GamepadNavigation::cycleTabs(friends_.tabsDocument(screenDoc),
                                       action == Action::NextScreen ? 1 : -1)) {
            break;
        }
        if (const auto tab =
                nextTab(current, action == Action::NextScreen ? 1 : -1, friends_.page() != nullptr)) {
            go(*tab);
        }
        break;
    case Action::Settings:
        go(Screen::Settings);
        break;
    case Action::Home:
        if (current == Screen::Home && !palette_.isOpen()) {
            home.toggleSheet(); // already there: L3 hides or shows the info panel
        } else {
            go(Screen::Home);
        }
        break;
    case Action::Profile:
        go(Screen::Profile);
        break;
    case Action::Notifications:
        if (!welcome) {
            notes_.toggle();
        }
        break;
    case Action::ShowHurbex:
        bringToFront(window_);
        break;
    case Action::PageUp:
        navigation_.scroll(context, screenDoc, 0.0f, -1);
        break;
    case Action::PageDown:
        navigation_.scroll(context, screenDoc, 0.0f, 1);
        break;
    case Action::ScrollUp:
        navigation_.scroll(context, screenDoc, -kPadScrollStep, 0);
        break;
    case Action::ScrollDown:
        navigation_.scroll(context, screenDoc, kPadScrollStep, 0);
        break;
    case Action::Count:
        break;
    }
}

} // namespace hurbex
