// Tests of GameProcessTracker: games started by their platform, followed with fake processes.
#include "FakePlatform.h"
#include "FakeSystem.h"
#include "MemoryStorage.h"
#include "hurbex/core/Events.h"
#include "hurbex/launch/GameProcessTracker.h"
#include "hurbex/launch/LaunchService.h"
#include "hurbex/sessions/SessionService.h"

#include <catch2/catch_test_macros.hpp>

using namespace hurbex;
using namespace std::chrono_literals;
using Kind = GameProcessTracker::Update::Kind;

namespace {

Game witcher() {
    Game g = test::FakePlatform::game(PlatformId::Steam, "292030", "The Witcher 3");
    g.installDir = "C:/Steam/steamapps/common/The Witcher 3";
    return g;
}

ProcessInfo process(std::uint32_t pid, const std::string& exe, Clock::time_point started) {
    return ProcessInfo{pid, std::filesystem::path(exe), started};
}

} // namespace

TEST_CASE("Tracker: finds the game's process in its install folder") {
    const Clock::time_point t0(1000h);
    const std::vector<ProcessInfo> running = {
        process(1, "C:/Windows/explorer.exe", t0 - 5h),
        process(2, "C:/Steam/steam.exe", t0 - 1h),
        process(3, "C:/STEAM/steamapps/common/the witcher 3/bin/x64/witcher3.exe", t0 + 30s), // other case
        process(4, "C:/Steam/steamapps/common/The Witcher 3/bin/x64/CrashReporter.exe", t0 + 31s),
        process(5, "C:/Steam/steamapps/common/The Witcher 3 GOTY/w3.exe", t0), // similar name, other folder
    };
    const auto found = GameProcessTracker::findGameProcess(running, witcher());
    REQUIRE(found);
    CHECK(found->pid == 3U);
    CHECK_FALSE(GameProcessTracker::findGameProcess(running, witcher(), {3}));
    Game noFolder = witcher();
    noFolder.installDir.clear();
    CHECK_FALSE(GameProcessTracker::findGameProcess(running, noFolder));
}

TEST_CASE("Tracker: a game already running keeps its start, and is never given up") {
    GameProcessTracker tracker;
    const Clock::time_point seen(1000h);
    const auto exe = witcher().installDir.string() + "/bin/x64/witcher3.exe";
    SECTION("its program restarted after the real start: same session") {
        REQUIRE(tracker.follow(witcher(), seen));
        const auto updates = tracker.tick({process(10, exe, seen - 30min)}, seen + 2s);
        REQUIRE(updates.size() == 1);
        CHECK(updates[0].kind == Kind::Relaunched); // not Started: the start is known already
        CHECK(updates[0].pid == 10U);
        CHECK_FALSE(tracker.needsPolling());
    }
    SECTION("gone before the first look: it ended when it was last seen") {
        REQUIRE(tracker.follow(witcher(), seen));
        CHECK(tracker.tick({}, seen + 2s).empty());
        const auto updates = tracker.tick({}, seen + 20s);
        REQUIRE(updates.size() == 1);
        CHECK(updates[0].kind == Kind::Ended);
        CHECK(updates[0].at == seen);
    }
    Game noFolder = witcher();
    noFolder.installDir.clear();
    CHECK_FALSE(tracker.follow(noFolder, seen));
}

TEST_CASE("Tracker: session from the real start to the real end, through a relaunch") {
    GameProcessTracker tracker;
    const Clock::time_point click(1000h);
    REQUIRE(tracker.track(witcher(), click));
    CHECK(tracker.needsPolling());

    // Steam updates the game for 2 minutes: nothing yet.
    CHECK(tracker.tick({}, click + 2min).empty());

    // The small launcher starts…
    const auto launcherStart = click + 2min + 5s;
    auto updates = tracker.tick({process(10, witcher().installDir.string() + "/launcher.exe", launcherStart)},
                                click + 2min + 6s);
    REQUIRE(updates.size() == 1);
    CHECK(updates[0].kind == Kind::Started);
    CHECK(updates[0].pid == 10U);
    CHECK(updates[0].at == launcherStart); // playtime counts from here, not from the click
    CHECK_FALSE(tracker.needsPolling());   // running: watched, not polled

    // …starts the real game and quits.
    tracker.processExited(witcher().id, 10, click + 2min + 20s);
    CHECK(tracker.needsPolling());
    updates = tracker.tick({process(11, witcher().installDir.string() + "/bin/x64/witcher3.exe", click + 2min + 19s)},
                           click + 2min + 22s);
    REQUIRE(updates.size() == 1);
    CHECK(updates[0].kind == Kind::Relaunched);
    CHECK(updates[0].pid == 11U);

    // The player quits after 47 minutes; 15 s later nothing came back: the session ends at the exit.
    const auto exit = click + 2min + 47min;
    tracker.processExited(witcher().id, 11, exit);
    CHECK(tracker.tick({}, exit + 5s).empty()); // still waiting for a possible relaunch
    updates = tracker.tick({}, exit + 16s);
    REQUIRE(updates.size() == 1);
    CHECK(updates[0].kind == Kind::Ended);
    CHECK(updates[0].at == exit);
    CHECK_FALSE(tracker.isTracking(witcher().id));
}

TEST_CASE("Tracker: gives up when the game never starts, demo games are not followed") {
    GameProcessTracker tracker({.searchFor = 180s, .relaunchGrace = 15s});
    const Clock::time_point click(1000h);
    REQUIRE(tracker.track(witcher(), click));
    CHECK(tracker.tick({}, click + 179s).empty());
    const auto updates = tracker.tick({}, click + 181s);
    REQUIRE(updates.size() == 1);
    CHECK(updates[0].kind == Kind::GaveUp);
    CHECK_FALSE(tracker.needsPolling());

    Game demo = test::FakePlatform::game(PlatformId::Demo, "001", "Lumen Drift"); // no install folder
    CHECK_FALSE(tracker.track(demo, click));
}

TEST_CASE("Launch service: playtime exact to the minute with the tracker's times") {
    PlatformRegistry reg;
    reg.add(std::make_unique<test::FakePlatform>(PlatformId::Steam));
    test::FakeSystem sys;
    test::MemoryStorage storage;
    EventBus bus;
    Clock::time_point now(1000h);
    LaunchService launch(reg, sys, bus, [&] { return now; });
    SessionService sessions(storage, bus);

    const Game game = witcher();
    REQUIRE(launch.play(game).ok);
    launch.setActualStart(game.id, now + 2min + 5s); // the game really started 2 min after the click
    now += 3h;                                        // Hurbex learns about the end late…
    launch.onGameExited(game.id, Clock::time_point(1000h) + 2min + 5s + 47min); // …but with the real end
    CHECK(sessions.totalPlaytime(game.id) == 47min);

    REQUIRE(launch.play(game).ok);
    launch.abandon(game.id); // never started: no session
    CHECK_FALSE(launch.isRunning(game.id));
    CHECK(storage.sessions.size() == 1);
}

TEST_CASE("Outside games: a program belongs to the game whose folder holds it") {
    const Clock::time_point t0(1000h);
    Game inner = test::FakePlatform::game(PlatformId::Local, "x", "Inner");
    inner.installDir = "C:/Steam/steamapps/common/The Witcher 3/Mods/Inner";
    Game drive = test::FakePlatform::game(PlatformId::Local, "y", "Drive");
    drive.installDir = "C:/";
    Game noFolder = test::FakePlatform::game(PlatformId::Local, "z", "None");
    const std::vector<Game> games = {drive, noFolder, witcher(), inner};
    const auto gameOf = [&](const char* exe) {
        const Game* g = GameProcessTracker::gameOf(process(1, exe, t0), games);
        return g != nullptr ? g->name : std::string();
    };
    CHECK(gameOf("c:/steam/steamapps/common/the witcher 3/bin/witcher3.exe") == "The Witcher 3");
    CHECK(gameOf("C:/Steam/steamapps/common/The Witcher 3/Mods/Inner/inner.exe") == "Inner");
    CHECK(gameOf("C:/Steam/steamapps/common/The Witcher 3/CrashReporter.exe").empty());
    CHECK(gameOf("C:/Steam/steam.exe").empty());
    CHECK(gameOf("C:/Windows/explorer.exe").empty());
}

TEST_CASE("Outside games: the time counts, the player's launcher is left alone") {
    PlatformRegistry reg;
    reg.add(std::make_unique<test::FakePlatform>(PlatformId::Steam));
    test::FakeSystem sys;
    test::MemoryStorage storage;
    EventBus bus;
    LaunchService launch(reg, sys, bus);
    SessionService sessions(storage, bus);
    int started = 0;
    int ended = 0;
    int launchersClosed = 0;
    bus.subscribe<events::PartieCommencee>([&](const auto& e) { started += e.outside ? 1 : 0; });
    bus.subscribe<events::PartieTerminee>([&](const auto& e) { ended += e.outside ? 1 : 0; });
    bus.subscribe<events::LauncherFerme>([&](const auto&) { ++launchersClosed; });

    const Game game = witcher();
    const Clock::time_point start(1000h);
    CHECK(launch.adopt(game, start));
    CHECK_FALSE(launch.adopt(game, start + 1min)); // its window came to the front again
    CHECK(launch.isRunning(game.id));
    launch.onGameExited(game.id, start + 90min);
    CHECK(started == 1);
    CHECK(ended == 1);
    CHECK(launchersClosed == 0);
    CHECK(sessions.totalPlaytime(game.id) == 90min);
    CHECK_FALSE(launch.isRunning(game.id));
}

TEST_CASE("Launch service: a game that never came is told, once; not one started outside") {
    PlatformRegistry reg;
    reg.add(std::make_unique<test::FakePlatform>(PlatformId::Steam));
    test::FakeSystem sys;
    EventBus bus;
    LaunchService launch(reg, sys, bus);
    int abandoned = 0;
    bus.subscribe<events::PartieAbandonnee>([&](const auto&) { ++abandoned; });
    const Game game = witcher();
    REQUIRE(launch.play(game).ok);
    launch.abandon(game.id);
    launch.abandon(game.id);
    CHECK(abandoned == 1);
    launch.adopt(game, Clock::time_point(1000h));
    launch.abandon(game.id);
    CHECK(abandoned == 1);
}
