// Tests of the game being played, kept when Hurbex closes (src/services/sessions/OpenSessions.cpp).
#include "FakePlatform.h"
#include "FakeSystem.h"
#include "MemoryStorage.h"
#include "hurbex/core/Events.h"
#include "hurbex/launch/LaunchService.h"
#include "hurbex/sessions/OpenSessions.h"
#include "hurbex/sessions/SessionService.h"

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <optional>

using namespace hurbex;
using namespace std::chrono_literals;

namespace {

const GameId kCeleste = "local:D:/My Games/Celeste/Celeste.exe"; // a path with a space

// One run of Hurbex on a storage that outlives it: start() again = Hurbex opened again.
struct Runs {
    test::MemoryStorage storage;
    EventBus bus;
    SessionService sessions{storage, bus};
    Clock::time_point now = Clock::time_point{} + 480000h;
    std::optional<OpenSessions> open;

    Runs() { start(); }
    void start() {
        open.reset();
        open.emplace(storage, bus, [this] { return now; });
    }
    void recoverAll() {
        for (const auto& left : open->leftOpen()) {
            open->recover(left);
        }
    }
};

} // namespace

TEST_CASE("Open sessions: a game cut by a shutdown is counted at the next start, once", "[open]") {
    Runs hurbex;
    const auto start = hurbex.now;
    hurbex.open->add(kCeleste, start);
    for (int minute = 0; minute < 30; ++minute) {
        hurbex.now += 1min;
        hurbex.open->tick();
    }
    hurbex.now += 3h; // the PC is off
    hurbex.start();
    hurbex.recoverAll();
    REQUIRE(hurbex.storage.sessions.size() == 1);
    CHECK(hurbex.storage.sessions[0].game == kCeleste);
    CHECK(hurbex.storage.sessions[0].start == start);
    CHECK(hurbex.storage.sessions[0].duration() == 30min);

    hurbex.start();
    CHECK(hurbex.open->leftOpen().empty());
    hurbex.recoverAll();
    CHECK(hurbex.storage.sessions.size() == 1);
}

TEST_CASE("Open sessions: nothing stays after a normal end or a launch given up", "[open]") {
    Runs hurbex;
    hurbex.open->add(kCeleste, hurbex.now);
    hurbex.now += 1h;
    hurbex.bus.publish(events::PartieTerminee{{.game = kCeleste, .start = hurbex.now - 1h, .end = hurbex.now}});
    CHECK_FALSE(hurbex.open->any());
    hurbex.open->add("steam:570", hurbex.now);
    hurbex.open->forget("steam:570");
    hurbex.start();
    CHECK(hurbex.open->leftOpen().empty());
    CHECK(hurbex.storage.sessions.size() == 1);
}

TEST_CASE("Open sessions: never the same session twice", "[open]") {
    Runs hurbex;
    const auto start = hurbex.now;
    hurbex.open->add(kCeleste, start);
    hurbex.now += 1h;
    hurbex.open->tick();
    // Cut between the session recorded and the line erased.
    hurbex.storage.addSession({.game = kCeleste, .start = start, .end = hurbex.now});
    hurbex.start();
    hurbex.recoverAll();
    CHECK(hurbex.storage.sessions.size() == 1);
    CHECK_FALSE(hurbex.open->any());
}

TEST_CASE("Open sessions: nothing played, no session", "[open]") {
    Runs hurbex;
    hurbex.open->add(kCeleste, hurbex.now); // cut at once
    hurbex.start();
    hurbex.recoverAll();
    hurbex.open->add(kCeleste, hurbex.now);
    hurbex.now -= 2h; // the clock of the PC put back
    hurbex.open->tick();
    hurbex.start();
    hurbex.recoverAll();
    CHECK(hurbex.storage.sessions.empty());
    CHECK_FALSE(hurbex.open->any());

    hurbex.storage.setSetting(std::string(OpenSessions::kSettingKey), "???\n12 \n1 2\n"); // damaged
    hurbex.start();
    CHECK(hurbex.open->leftOpen().empty());
}

TEST_CASE("Open sessions: two games at once, each with its real start", "[open]") {
    Runs hurbex;
    const auto start = hurbex.now;
    hurbex.open->add("steam:570", start);
    hurbex.open->add(kCeleste, start);
    hurbex.now += 10min;
    hurbex.open->add("steam:570", start + 5min); // the store updated the game first
    hurbex.now += 10min;
    hurbex.open->saveNow(); // Hurbex closed by the player
    hurbex.start();
    hurbex.recoverAll();
    CHECK(hurbex.sessions.totalPlaytime("steam:570") == 15min);
    CHECK(hurbex.sessions.totalPlaytime(kCeleste) == 20min);
}

TEST_CASE("Open sessions: a database that refuses never stops Hurbex, and is tried again", "[open]") {
    test::MemoryStorage storage;
    EventBus bus;
    Clock::time_point now = Clock::time_point{} + 480000h;
    const auto start = now;
    OpenSessions open(storage, bus, [&] { return now; });
    open.add(kCeleste, start);
    storage.refuses = true;
    now += 1min;
    CHECK_NOTHROW(open.tick());
    CHECK_NOTHROW(open.saveNow());
    storage.refuses = false;
    now += 1min;
    open.tick();
    CHECK(OpenSessions(storage, bus, [&] { return now; }).leftOpen().front().lastSeen == start + 2min);

    storage.refuses = true;
    CHECK_NOTHROW(open.forget(kCeleste));
    CHECK(open.any()); // the line is still in the database: erased as soon as it accepts
    storage.refuses = false;
    now += 1min;
    open.tick();
    CHECK_FALSE(open.any());
    CHECK(OpenSessions(storage, bus, [&] { return now; }).leftOpen().empty());
}

TEST_CASE("Open sessions: written at most once a minute", "[open]") {
    Runs hurbex;
    hurbex.open->add(kCeleste, hurbex.now);
    const auto key = std::string(OpenSessions::kSettingKey);
    const auto before = hurbex.storage.settings[key];
    hurbex.now += 30s;
    hurbex.open->tick();
    CHECK(hurbex.storage.settings[key] == before);
    hurbex.now += 30s;
    hurbex.open->tick();
    CHECK(hurbex.storage.settings[key] != before);
}

TEST_CASE("Open sessions: a game still running is followed again with its real start", "[open]") {
    Runs hurbex;
    PlatformRegistry reg;
    auto p = std::make_unique<test::FakePlatform>(PlatformId::Steam);
    auto* steam = p.get();
    steam->launcher = "steam.exe";
    reg.add(std::move(p));
    test::FakeSystem sys;
    const auto game = test::FakePlatform::game(PlatformId::Steam, "570", "Dota 2");
    const auto start = hurbex.now;
    hurbex.open->add(game.id, start);
    hurbex.now += 1h;
    hurbex.start();

    LaunchService launch(reg, sys, hurbex.bus, [&] { return hurbex.now; });
    int started = 0;
    hurbex.bus.subscribe<events::PartieCommencee>([&](const events::PartieCommencee& e) { started += e.outside ? 0 : 1; });
    CHECK(launch.adopt(game, start));
    CHECK_FALSE(launch.adopt(game, start)); // already followed
    CHECK(launch.isRunning(game.id));
    CHECK(started == 0); // no launch screen, no sound: nothing starts
    hurbex.now += 1h;
    launch.onGameExited(game.id);
    REQUIRE(hurbex.storage.sessions.size() == 1);
    CHECK(hurbex.storage.sessions[0].duration() == 2h);
    CHECK_FALSE(hurbex.open->any());
    CHECK(steam->closes == 0); // who opened the launcher is no longer known: it stays
}
