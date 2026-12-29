// The technical journal: its lines, its size, and nothing personal in it.
#include "TempDir.h"
#include "hurbex/core/Events.h"
#include "hurbex/journal/Journal.h"
#include "hurbex/journal/JournalEvents.h"

#include <catch2/catch_test_macros.hpp>
#include <fstream>
#include <iterator>
#include <string>

using namespace hurbex;

namespace {
std::string read(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}
} // namespace

TEST_CASE("Journal: one line per thing, all written when it closes") {
    test::TempDir dir;
    const auto file = dir.path() / "hurbex.log";
    {
        Journal journal(file);
        journal.write("hurbex.started", "version=1.1.0");
        journal.write("odd", "two\nlines");
        journal.write("hurbex.stopped");
    }
    const auto text = read(file);
    CHECK(text.find("  hurbex.started  version=1.1.0\n") != std::string::npos);
    CHECK(text.find("  odd  two lines\n") != std::string::npos);
    CHECK(Journal::lastThing(file) == "hurbex.stopped");
    {
        Journal journal(file); // added to the same file
        journal.write("hurbex.started", "version=1.1.0");
    }
    CHECK(read(file).starts_with(text));
    CHECK(Journal::lastThing(file) == "hurbex.started"); // the next start sees that this one did not end well
}

TEST_CASE("Journal: no file yet, or a folder that does not exist") {
    test::TempDir dir;
    CHECK(Journal::lastThing(dir.path() / "none.log").empty());
    Journal journal(dir.path() / "missing" / "hurbex.log");
    journal.write("hurbex.started"); // lost, and that is all
}

TEST_CASE("Journal: at its largest size it starts again, with one older file kept") {
    test::TempDir dir;
    const auto file = dir.path() / "hurbex.log";
    for (int i = 0; i < 10; ++i) {
        Journal journal(file, 60);
        journal.write("thing", std::to_string(i) + " 0123456789012345678901234567890123456789");
    }
    CHECK(std::filesystem::file_size(file) < 200);
    CHECK(read(file).find("thing  9") != std::string::npos);
    CHECK(read(dir.path() / "hurbex.log.old").find("thing  8") != std::string::npos);
}

TEST_CASE("Journal: the events are written with their store, never with the game") {
    test::TempDir dir;
    const auto file = dir.path() / "hurbex.log";
    EventBus bus;
    {
        Journal journal(file);
        const JournalEvents events(journal, bus);
        const GameId id = "local:C:/Users/Somebody/Games/Secret/Secret.exe";
        bus.publish(events::PartieCommencee{id, Clock::now(), 0, true});
        bus.publish(events::PartieTerminee{Session{id, Clock::now() - std::chrono::minutes(12), Clock::now()}});
        bus.publish(events::PartieAbandonnee{id});
        bus.publish(events::SauvegardeRatee{id});
        bus.publish(events::SauvegardeCopiee{SaveCopy{id, Clock::now(), "C:/Users/Somebody/copy", 42, true}});
    }
    bus.publish(events::PartieAbandonnee{"steam:570"}); // nobody listens any more
    const auto text = read(file);
    CHECK(text.find("game.started  platform=local outside=yes") != std::string::npos);
    CHECK(text.find("game.ended  platform=local minutes=12") != std::string::npos);
    CHECK(text.find("game.never_came  platform=local") != std::string::npos);
    CHECK(text.find("saves.copy_failed  platform=local") != std::string::npos);
    CHECK(text.find("saves.copied  bytes=42 automatic=yes") != std::string::npos);
    CHECK(text.find("Somebody") == std::string::npos);
    CHECK(text.find("Secret") == std::string::npos);
    CHECK(text.find("steam") == std::string::npos);
}
