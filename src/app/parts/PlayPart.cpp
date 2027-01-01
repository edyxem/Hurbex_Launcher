#include "PlayPart.h"

#include "ControllersPart.h"
#include "CoversPart.h"
#include "GamePart.h"
#include "WindowSleep.h"
#include "hurbex/core/Events.h"
#include "hurbex/ui/GameSleep.h"
#include "hurbex/ui/ProfileViewModel.h"
#include "hurbex/ui/SettingValues.h"

#include <RmlUi_Backend.h>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <windows.h>

namespace hurbex {

PlayPart::PlayPart(const Shell& shell, const CoversPart& covers, GamePart& game, ProfileViewModel& profile,
                   ControllersPart& controllers, WindowSleep& window, GameSleepPolicy& policy)
    : shell_(shell), profile_(profile), controllers_(controllers), window_(window), policy_(policy),
      session_(*shell.app.library, *shell.app.sessions, *shell.app.storage, shell.translator),
      settleAlarm_(shell.dispatcher, [&window] { window.settle(); }, true) {
    session_.setCoverLookup(covers.coverOf);
    session_.setTintLookup(covers.tintOf);
    session_.bind(shell.context);
    session_.setVisibility(
        shell.screens.dialog(shell.load("session.rml"), Motion::Entrance::Page, ScreenHost::Over::Beside));
    session_.setTroubleActions({
        .runAsAdministrator =
            [&gameSettings = shell.gameSettings, &game](const GameId& id) {
                auto properties = gameSettings.load(id);
                properties.runAsAdministrator = true;
                gameSettings.save(id, properties);
                game.page.refresh();
            },
        .openGame = [&screens = shell.screens](const GameId& id) { screens.openGame(id); },
    });
    session_.setOnLaunchDone([this] {
        shell_.sounds.play("launch/sleep.ogg");
        fallAsleep();
    });
    if (!shell.options.bench) {
        followGames();
    }
}

// The games' events are published on the UI thread (play() from a click, the end through UiDispatcher).
void PlayPart::followGames() {
    App& app = shell_.app;
    app.bus.subscribe<events::PartieCommencee>([this](const events::PartieCommencee& e) { gameStarted(e); });
    app.bus.subscribe<events::PartieTerminee>([this](const events::PartieTerminee& e) { gameEnded(e); });
    app.bus.subscribe<events::PartieAbandonnee>(
        [this](const events::PartieAbandonnee&) { policy_.launchAbandoned(); });
    if (shell_.options.mode == LibraryMode::Real) { // after the subscriptions: a game may run already
        app.setOutsideGames(shell_.isOn(settings::kOutsideGames, true));
    }
    // The automatic copy ends after the recap is shown: its line is added then (never if it failed).
    app.bus.subscribe<events::SauvegardeCopiee>([this](const events::SauvegardeCopiee& e) {
        if (e.copy.automatic) { // published on the queue's thread
            shell_.dispatcher.post([this, id = e.copy.game] { session_.savesCopied(id); });
        }
    });
}

void PlayPart::gameStarted(const events::PartieCommencee& e) {
    if (e.outside) {
        return; // started without Hurbex: it only counts the time, its window does not move
    }
    shell_.sounds.stopMusic(); // no menu music over a game, even when "sleep during a game" is off
    if (policy_.gameStarted() != GameSleepPolicy::Action::Sleep) {
        return; // already asleep (a second game at the same time), or "sleep during a game" is off
    }
    // How long the launching screen stays at most, from the animations setting; none when
    // the player switched it off. It also ends as soon as the game's window is in front.
    const auto level = shell_.home.animationLevel();
    const bool screenOn = shell_.isOn(settings::kLaunchScreen, true);
    const auto shown = !screenOn                          ? std::chrono::milliseconds(0)
                       : level == AnimationLevel::Full    ? std::chrono::milliseconds(1500)
                       : level == AnimationLevel::Reduced ? std::chrono::milliseconds(600)
                                                          : std::chrono::milliseconds(0);
    shell_.sounds.play("launch/chime.wav");
    session_.gameStarted(e.game, e.at);
    if (shown.count() == 0) {
        session_.launchTimeUp();
        return;
    }
    const HWND self = GetActiveWindow(); // this thread's window: Hurbex
    launchTimer_ = std::jthread([this, shown, self](std::stop_token stop) {
        std::mutex m;
        std::condition_variable_any cv;
        std::unique_lock lock(m);
        const auto end = std::chrono::steady_clock::now() + shown;
        // Every 100 ms: another window in front (the game's) ends the screen at once.
        while (!stop.stop_requested() && std::chrono::steady_clock::now() < end) {
            cv.wait_for(lock, stop, std::chrono::milliseconds(100), [] { return false; });
            const HWND front = GetForegroundWindow();
            if (front != nullptr && self != nullptr && front != self) {
                break;
            }
        }
        if (!stop.stop_requested()) {
            shell_.dispatcher.post([this] { session_.launchTimeUp(); });
        }
    });
}

void PlayPart::showNewBadges() {
    for (const auto& badge : profile_.lastSessionNewBadges()) {
        shell_.sounds.play("notify/badge.wav");
        shell_.app.notifications->add({.kind = NotificationKind::BadgeUnlocked, .detail = badge});
    }
}

void PlayPart::gameEnded(const events::PartieTerminee& e) {
    if (e.outside) {
        showNewBadges(); // no recap in front of a player who did not come from Hurbex
        return;
    }
    if (policy_.gameEnded() == GameSleepPolicy::Action::Wake) {
        controllers_.start();
        window_.wake();
        if (!shell_.options.windowed && Backend::IsFullScreen()) {
            Backend::SetFullScreen(true); // the whole screen again, even if the game changed its resolution
        }
        shell_.sounds.play("launch/wake.ogg");
    }
    if (policy_.runningGames() == 0) {
        shell_.sounds.playMusic(kMenuMusic); // the last game ended: the menu music comes back
    }
    session_.gameEnded(e.session);
    const auto xp = profile_.lastSessionXpText();
    session_.setRecapExtra(xp);
    showNewBadges();
}

void PlayPart::fallAsleep() {
    controllers_.stop(); // the game has the controllers alone
    window_.sleep();
    settleAlarm_.set(Clock::now() + std::chrono::seconds(10));
}

void PlayPart::windowMinimised() {
    if (policy_.minimisedByPlayer() == GameSleepPolicy::Action::Sleep) {
        fallAsleep(); // opened by the player during the game, then minimised again
    }
}

void PlayPart::windowShown() {
    if (policy_.sleeping()) {
        policy_.wokenByPlayer(); // shown again by the player during the game
        controllers_.start();
        session_.windowShownDuringGame();
    }
}

} // namespace hurbex
