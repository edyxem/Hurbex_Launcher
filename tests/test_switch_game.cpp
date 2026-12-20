// Tests of the PS button during a game: back to the running game, and one game replacing another
// (SwitchGame.h, LaunchService.h, GameProcessTracker::gameProcesses).
#include "FakePlatform.h"
#include "FakeSystem.h"
#include "hurbex/core/Events.h"
#include "hurbex/launch/GameProcessTracker.h"
#include "hurbex/launch/LaunchService.h"
#include "hurbex/ui/GameSleep.h"
#include "hurbex/ui/SwitchGame.h"

#include <catch2/catch_test_macros.hpp>

using namespace hurbex;

namespace {

Game folderGame(const std::string& id, const std::string& name) {
    Game game = test::FakePlatform::game(PlatformId::Steam, id, name);
    game.installDir = "C:/Games/" + name;
    game.executable = "C:/Games/" + name + "/game.exe";
    return game;
}

ProcessInfo process(std::uint32_t pid, const std::string& exe) { return {.pid = pid, .exe = exe, .started = {}}; }

struct Fixture {
    Fixture() { platforms.add(std::make_unique<test::FakePlatform>(PlatformId::Steam)); }
    PlatformRegistry platforms;
    test::FakeSystem system;
    EventBus bus;
    LaunchService launch{platforms, system, bus};
};

} // namespace

TEST_CASE("Switch: asked, closed, then the other game starts") {
    SwitchGame rules;
    CHECK_FALSE(rules.confirm().has_value()); // nothing asked
    rules.ask("a", {folderGame("2", "B"), {}});
    CHECK(rules.state() == SwitchGame::State::Ask);
    CHECK_FALSE(rules.isClosing("a")); // not yet: its recap would still be shown
    REQUIRE(rules.confirm().has_value());
    CHECK_FALSE(rules.confirm().has_value()); // a second press while it closes
    CHECK(rules.isClosing("a"));
    CHECK_FALSE(rules.ended("c").has_value()); // another game
    const auto wanted = rules.ended("a");
    REQUIRE(wanted.has_value());
    CHECK(wanted->game.name == "B");
    CHECK(rules.state() == SwitchGame::State::Hidden);
    CHECK_FALSE(rules.ended("a").has_value()); // started once only
}

TEST_CASE("Switch: a game that does not close, an old timer, giving up") {
    SwitchGame rules;
    rules.ask("a", {folderGame("2", "B"), {}});
    const auto first = rules.confirm();
    REQUIRE(first.has_value());
    rules.timeUp(*first);
    CHECK(rules.state() == SwitchGame::State::Stuck);
    const auto second = rules.confirm(); // forced
    REQUIRE(second.has_value());
    rules.timeUp(*first); // the first timer, late
    CHECK(rules.state() == SwitchGame::State::Closing);
    rules.cancel();
    rules.timeUp(*second);
    CHECK(rules.state() == SwitchGame::State::Hidden);
    CHECK_FALSE(rules.ended("a").has_value()); // given up: nothing starts

    rules.ask("a", {folderGame("2", "B"), {}});
    CHECK_FALSE(rules.ended("a").has_value()); // quit by itself before the answer: nothing starts either
    CHECK(rules.state() == SwitchGame::State::Hidden);
}

TEST_CASE("Switch: closing the game alone starts nothing and keeps its recap") {
    SwitchGame rules;
    rules.ask("a", {folderGame("2", "B"), {}});
    rules.askToQuit("a"); // an earlier question leaves nothing to start
    CHECK_FALSE(rules.closedByPlayer("a")); // only asked so far
    const auto first = rules.confirm();
    REQUIRE(first.has_value());
    CHECK(rules.closedByPlayer("a"));
    CHECK_FALSE(rules.isClosing("a")); // no other game takes its place: its recap is shown
    rules.timeUp(*first);
    CHECK(rules.state() == SwitchGame::State::Stuck);
    REQUIRE(rules.confirm().has_value()); // forced
    CHECK_FALSE(rules.ended("a").has_value());
    CHECK(rules.state() == SwitchGame::State::Hidden);
}

TEST_CASE("Launch: a second game is held back while another one runs") {
    Fixture f;
    std::string heldBack;
    f.launch.setGate([&](const Game& game, const LaunchOptions&) {
        if (f.launch.runningGames().empty()) {
            return true;
        }
        heldBack = game.name;
        return false;
    });
    const auto a = folderGame("1", "A");
    const auto b = folderGame("2", "B");
    CHECK_FALSE(f.launch.play(a).heldBack);
    const auto second = f.launch.play(b);
    CHECK(second.heldBack);
    CHECK(second.ok); // not an error
    CHECK(heldBack == "B");
    CHECK_FALSE(f.launch.isRunning(b.id));
    f.launch.onGameExited(a.id);
    CHECK_FALSE(f.launch.play(b).heldBack);
    CHECK(f.launch.isRunning(b.id));
}

TEST_CASE("Launch: back to the running game, its window shown") {
    Fixture f;
    const auto a = folderGame("1", "A");
    std::vector<GameId> resumed;
    f.bus.subscribe<events::PartieReprise>([&](const events::PartieReprise& e) { resumed.push_back(e.game); });
    CHECK_FALSE(f.launch.resume(a.id)); // not running
    REQUIRE(f.launch.play(a).ok);
    CHECK_FALSE(f.launch.resume(a.id)); // no window yet: Hurbex stays
    f.system.processes = {process(7, "C:/Games/A/helper/overlay.exe"), process(8, "c:\\games\\a\\GAME.exe")};
    CHECK(f.launch.resume(a.id));
    CHECK(f.system.broughtToFront == std::vector<std::uint32_t>{8}); // the game itself first
    CHECK(resumed == std::vector<GameId>{a.id});
    const auto again = f.launch.play(a); // "Play" on it does the same
    CHECK(again.alreadyRunning);
    CHECK_FALSE(again.noWindow);
    CHECK(resumed.size() == 2);
}

TEST_CASE("Launch: closing a game, politely then by force") {
    Fixture f;
    const auto a = folderGame("1", "A");
    REQUIRE(f.launch.play(a).ok);
    f.system.processes = {process(8, "C:/Games/A/game.exe"), process(9, "C:/Games/AB/game.exe"),
                          process(10, "C:/Windows/explorer.exe")};
    CHECK(f.launch.hasProcess(a.id));
    CHECK(f.launch.askToClose(a.id));
    CHECK(f.system.closedPids == std::vector<std::uint32_t>{8}); // never the folder next to it
    CHECK(f.system.endedPids.empty());
    CHECK(f.launch.forceClose(a.id));
    CHECK(f.system.endedPids == std::vector<std::uint32_t>{8});
    f.system.processes.clear();
    CHECK_FALSE(f.launch.hasProcess(a.id));
    CHECK_FALSE(f.launch.forceClose("steam:unknown"));
}

TEST_CASE("Launch: a game never found is told") {
    Fixture f;
    const auto a = folderGame("1", "A");
    int told = 0;
    f.bus.subscribe<events::LancementAbandonne>([&](const events::LancementAbandonne&) { ++told; });
    f.launch.abandon(a.id); // not running: nothing to tell
    CHECK(told == 0);
    REQUIRE(f.launch.play(a).ok);
    f.launch.abandon(a.id);
    CHECK(told == 1);
}

TEST_CASE("Tracker: the processes of a game never cover a whole drive") {
    Game game = folderGame("1", "A");
    game.installDir = "C:/";
    const std::vector<ProcessInfo> all{process(1, "C:/Windows/explorer.exe"), process(2, "C:/Games/A/game.exe")};
    const auto found = GameProcessTracker::gameProcesses(all, game);
    REQUIRE(found.size() == 1);
    CHECK(found[0].pid == 2);
    game.installDir.clear();
    game.executable.clear();
    CHECK(GameProcessTracker::gameProcesses(all, game).empty());
}

TEST_CASE("Sleep: back to the game from Hurbex, asleep again; a launch given up is forgotten") {
    using Action = GameSleepPolicy::Action;
    GameSleepPolicy policy;
    CHECK(policy.gameResumed() == Action::None); // no game
    CHECK(policy.gameStarted() == Action::Sleep);
    policy.wokenByPlayer();
    CHECK(policy.gameResumed() == Action::Sleep);
    CHECK(policy.sleeping());
    CHECK(policy.gameResumed() == Action::None); // already asleep
    policy.gameAbandoned();
    CHECK(policy.runningGames() == 0);
    CHECK_FALSE(policy.sleeping());
    CHECK(policy.gameStarted() == Action::Sleep); // the next game is followed as usual

    GameSleepPolicy off(false);
    CHECK(off.gameStarted() == Action::None);
    CHECK(off.gameResumed() == Action::None);
}
