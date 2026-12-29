#include "MemoryStorage.h"
#include "TempDir.h"
#include "hurbex/core/Events.h"
#include "hurbex/saves/AutoSaveCopy.h"
#include "hurbex/saves/SaveService.h"

#include <catch2/catch_test_macros.hpp>
#include <fstream>
#include <functional>
#include <utility>
#include <vector>

using namespace hurbex;

namespace {
std::string read(const std::filesystem::path& p) {
    std::ifstream in(p);
    return {std::istreambuf_iterator<char>(in), {}};
}

// Hurbex with the automatic copy, one game ("steam:1") and its saves folder. The "background
// thread" is a list of jobs that the test runs itself with work().
struct AutoCopyBench {
    test::TempDir game;
    test::TempDir backups;
    test::MemoryStorage storage;
    EventBus bus;
    SaveService saves;
    std::filesystem::path folder = game.path() / "save";
    std::vector<std::function<void()>> jobs;
    std::vector<SaveCopy> announced; // events SauvegardeCopiee
    AutoSaveCopy autoCopy;

    explicit AutoCopyBench(const std::filesystem::path& backupRoot = {})
        : saves(storage, bus, backupRoot.empty() ? backups.path() : backupRoot),
          autoCopy(storage, bus, saves, [this](const GameId&) { return folder; },
                   [this](std::function<void()> job) { jobs.push_back(std::move(job)); }) {
        bus.subscribe<events::SauvegardeCopiee>(
            [this](const events::SauvegardeCopiee& e) { announced.push_back(e.copy); });
        game.write("save/slot1.sav", "niveau 3");
    }
    void endSession(const GameId& id = "steam:1") { bus.publish(events::PartieTerminee{Session{.game = id}}); }
    void work() {
        for (const auto& job : std::exchange(jobs, {})) {
            job();
        }
    }
};
} // namespace

TEST_CASE("Saves: backup, then restore with safety copy") {
    test::TempDir game;
    test::TempDir backups;
    test::MemoryStorage storage;
    EventBus bus;
    SaveService saves(storage, bus, backups.path());

    game.write("slot1.sav", "niveau 3");
    const auto first = saves.backup("steam:1", game.path(), true);
    REQUIRE(first);

    game.write("slot1.sav", "niveau 9");
    REQUIRE(saves.restore(*first, game.path()));
    CHECK(read(game.path() / "slot1.sav") == "niveau 3");

    // La version « niveau 9 » existe toujours, en copie de sécurité (manuelle).
    REQUIRE(storage.saves.size() == 2);
    CHECK_FALSE(storage.saves[1].automatic);
    CHECK(read(storage.saves[1].location / "slot1.sav") == "niveau 9");
}

TEST_CASE("Saves: missing folder creates no copy") {
    test::TempDir backups;
    test::MemoryStorage storage;
    EventBus bus;
    SaveService saves(storage, bus, backups.path());
    CHECK_FALSE(saves.backup("steam:1", backups.path() / "absent", true));
}

TEST_CASE("Saves: a drive, a folder of the player or a folder that contains one is never a saves folder") {
    const std::vector<std::filesystem::path> kept = {R"(C:\Users\Me)", R"(C:\Users\Me\Documents)"};
    CHECK(checkSaveFolder("", kept) == SaveFolderProblem::Empty);
    CHECK(checkSaveFolder("saves", kept) == SaveFolderProblem::NotAbsolute);
    CHECK(checkSaveFolder(R"(C:\)", kept) == SaveFolderProblem::TooBroad);
    CHECK(checkSaveFolder("D:/", kept) == SaveFolderProblem::TooBroad);
    CHECK(checkSaveFolder(R"(C:\Users\Me\Documents)", kept) == SaveFolderProblem::TooBroad);
    CHECK(checkSaveFolder("c:/users/me/documents/", kept) == SaveFolderProblem::TooBroad); // case, slashes
    CHECK(checkSaveFolder(R"(C:\Users)", kept) == SaveFolderProblem::TooBroad);             // contains the profile
    CHECK(checkSaveFolder(R"(C:\Users\Me\Documents\My Games\Hades)", kept) == SaveFolderProblem::None);
    CHECK(checkSaveFolder(R"(C:\Users\Me\Documents2)", kept) == SaveFolderProblem::None); // a neighbour, not inside
    CHECK(checkSaveFolder(R"(D:\Games\Old Game\save)", kept) == SaveFolderProblem::None);
}

TEST_CASE("Saves: the game's folder and Hurbex's copies are refused, and nothing is touched") {
    test::TempDir game;
    test::TempDir backups;
    test::MemoryStorage storage;
    EventBus bus;
    SaveService saves(storage, bus, backups.path());
    game.write("game.exe", "the game");
    game.write("save/slot1.sav", "niveau 3");
    const auto copy = saves.backup("local:old", game.path() / "save", false);
    REQUIRE(copy);

    CHECK(saves.check(game.path(), game.path()) == SaveFolderProblem::TooBroad);
    CHECK(saves.check(game.path() / "save", game.path()) == SaveFolderProblem::None); // inside: fine
    CHECK(saves.check(backups.path() / "local_old", game.path()) == SaveFolderProblem::TooBroad);
    CHECK_FALSE(saves.restore(*copy, game.path(), game.path()));
    CHECK(read(game.path() / "game.exe") == "the game"); // the game is still there
}

TEST_CASE("Saves: a protected folder is never copied nor replaced") {
    test::TempDir documents;
    test::TempDir backups;
    test::MemoryStorage storage;
    EventBus bus;
    SaveService saves(storage, bus, backups.path());
    saves.setProtectedFolders({documents.path()});
    documents.write("letter.txt", "important");
    documents.write("My Games/Hades/slot.sav", "old");
    const auto copy = saves.backup("steam:1", documents.path() / "My Games" / "Hades", true);
    REQUIRE(copy);
    CHECK_FALSE(saves.backup("steam:1", documents.path(), false));
    CHECK_FALSE(saves.restore(*copy, documents.path()));
    CHECK(read(documents.path() / "letter.txt") == "important");
}

TEST_CASE("Saves: restore into a folder that does not exist yet") {
    test::TempDir game;
    test::TempDir backups;
    test::MemoryStorage storage;
    EventBus bus;
    SaveService saves(storage, bus, backups.path());
    game.write("save/slot1.sav", "niveau 3");
    const auto copy = saves.backup("steam:1", game.path() / "save", true);
    REQUIRE(copy);
    REQUIRE(saves.restore(*copy, game.path() / "new place"));
    CHECK(read(game.path() / "new place" / "slot1.sav") == "niveau 3");
    CHECK_FALSE(std::filesystem::exists(game.path() / "new place.hurbex-old"));
}

TEST_CASE("Saves: while the game keeps a save open, a restore changes nothing") {
    test::TempDir game;
    test::TempDir backups;
    test::MemoryStorage storage;
    EventBus bus;
    SaveService saves(storage, bus, backups.path());
    game.write("save/slot1.sav", "niveau 3");
    game.write("save/slot2.sav", "niveau 1");
    const auto copy = saves.backup("steam:1", game.path() / "save", true);
    REQUIRE(copy);
    game.write("save/slot1.sav", "niveau 9");
    {
        // Like a running game: a file of the folder is open, so Windows refuses to move the folder.
        std::ofstream open(game.path() / "save" / "slot2.sav", std::ios::app);
        CHECK_FALSE(saves.restore(*copy, game.path() / "save"));
    }
    CHECK(read(game.path() / "save" / "slot1.sav") == "niveau 9"); // untouched
    CHECK(read(game.path() / "save" / "slot2.sav") == "niveau 1");
}

TEST_CASE("Automatic copy: after a session the saves are copied, on the background thread only") {
    AutoCopyBench t; // the setting was never touched: on by default
    t.endSession();
    CHECK(t.storage.saves.empty()); // nothing done on the thread of the event (the UI)
    REQUIRE(t.jobs.size() == 1);
    t.work();
    REQUIRE(t.storage.saves.size() == 1);
    CHECK(t.storage.saves[0].automatic);
    CHECK(t.storage.saves[0].game == "steam:1");
    CHECK(read(t.storage.saves[0].location / "slot1.sav") == "niveau 3");
    REQUIRE(t.announced.size() == 1);
    CHECK(t.announced[0].automatic);
}

TEST_CASE("Automatic copy: the setting turns it off and on again") {
    AutoCopyBench t;
    t.storage.settings["saves.auto"] = "off";
    t.endSession();
    t.work();
    CHECK(t.storage.saves.empty());
    t.storage.settings["saves.auto"] = "on";
    t.endSession();
    t.work();
    CHECK(t.storage.saves.size() == 1);
}

TEST_CASE("Automatic copy: nothing without a saves folder, with a missing one or an empty one") {
    AutoCopyBench t;
    SECTION("unknown") { t.folder.clear(); }
    SECTION("missing") { t.folder = t.game.path() / "absent"; }
    SECTION("empty") {
        t.folder = t.game.path() / "empty";
        std::filesystem::create_directories(t.folder);
    }
    t.endSession();
    t.work();
    CHECK(t.storage.saves.empty());
    CHECK(t.announced.empty());
    CHECK(std::filesystem::is_empty(t.backups.path()));
}

TEST_CASE("Automatic copy: a failed copy is neither recorded nor announced") {
    test::TempDir other;
    other.write("not-a-folder", "a file where the copies should go");
    AutoCopyBench t(other.path() / "not-a-folder");
    t.endSession();
    t.work();
    CHECK(t.storage.saves.empty());
    CHECK(t.announced.empty());
    CHECK(read(t.folder / "slot1.sav") == "niveau 3"); // the game's saves are untouched
}

TEST_CASE("Automatic copy: a session that changed nothing makes no new copy") {
    AutoCopyBench t;
    t.endSession();
    t.work();
    t.endSession(); // the game crashed at start
    t.work();
    CHECK(t.storage.saves.size() == 1);

    SECTION("a save written") { t.game.write("save/slot1.sav", "niveau 4"); }
    SECTION("a save added") { t.game.write("save/deep/slot2.sav", "niveau 1"); }
    SECTION("a save deleted, another left") {
        t.game.write("save/slot2.sav", "niveau 1");
        std::filesystem::remove(t.folder / "slot1.sav");
    }
    t.endSession();
    t.work();
    CHECK(t.storage.saves.size() == 2);
}

TEST_CASE("Automatic copy: two sessions that end together") {
    AutoCopyBench t;
    SECTION("two games: each has its copy") {
        t.endSession("steam:1");
        t.endSession("steam:2");
        t.work();
        REQUIRE(t.storage.saves.size() == 2);
        CHECK(t.storage.saves[0].game == "steam:1");
        CHECK(t.storage.saves[1].game == "steam:2");
    }
    SECTION("the same game twice: one copy, the second would be identical") {
        t.endSession();
        t.endSession();
        t.work();
        CHECK(t.storage.saves.size() == 1);
    }
}

TEST_CASE("Automatic copy: a job still waiting is safe after the service is gone") {
    test::TempDir game;
    test::TempDir backups;
    test::MemoryStorage storage;
    EventBus bus;
    SaveService saves(storage, bus, backups.path());
    game.write("save/slot1.sav", "niveau 3");
    std::vector<std::function<void()>> jobs;
    {
        AutoSaveCopy autoCopy(storage, bus, saves, [folder = game.path() / "save"](const GameId&) { return folder; },
                              [&jobs](std::function<void()> job) { jobs.push_back(std::move(job)); });
        bus.publish(events::PartieTerminee{Session{.game = "steam:1"}});
    }
    bus.publish(events::PartieTerminee{Session{.game = "steam:1"}}); // no longer listening
    REQUIRE(jobs.size() == 1);
    jobs[0]();
    CHECK(storage.saves.size() == 1);
}

TEST_CASE("Saves: old automatic copies leave the disk and the list, manual ones stay") {
    AutoCopyBench t;
    t.saves.setKeepCount(2);
    REQUIRE(t.saves.backup("steam:1", t.folder, false));
    for (const char* level : {"niveau 10", "niveau 200", "niveau 3000"}) {
        t.game.write("save/slot1.sav", level);
        t.endSession();
        t.work();
    }
    REQUIRE(t.storage.saves.size() == 3); // the manual one and the last two automatic ones
    CHECK_FALSE(t.storage.saves[0].automatic);
    CHECK(read(t.storage.saves[1].location / "slot1.sav") == "niveau 200");
    CHECK(read(t.storage.saves[2].location / "slot1.sav") == "niveau 3000");
    for (const auto& copy : t.storage.saves) {
        CHECK(std::filesystem::is_directory(copy.location));
    }
}

TEST_CASE("Saves: a copy that lost a file is refused, and the saves are not touched") {
    test::TempDir game;
    test::TempDir backups;
    test::MemoryStorage storage;
    EventBus bus;
    SaveService saves(storage, bus, backups.path());
    game.write("save/slot1.sav", "niveau 3");
    game.write("save/slot2.sav", "niveau 1");
    const auto copy = saves.backup("steam:1", game.path() / "save", true);
    REQUIRE(copy);
    game.write("save/slot1.sav", "niveau 9");
    std::filesystem::remove(copy->location / "slot2.sav");
    CHECK_FALSE(saves.restore(*copy, game.path() / "save"));
    CHECK(read(game.path() / "save" / "slot1.sav") == "niveau 9");
    CHECK(read(game.path() / "save" / "slot2.sav") == "niveau 1");
}

TEST_CASE("Saves: a restore leaves no folder behind once everything is in the safety copy") {
    test::TempDir game;
    test::TempDir backups;
    test::MemoryStorage storage;
    EventBus bus;
    SaveService saves(storage, bus, backups.path());
    game.write("save/deep/slot1.sav", "niveau 3");
    const auto copy = saves.backup("steam:1", game.path() / "save", true);
    REQUIRE(copy);
    game.write("save/deep/slot1.sav", "niveau 9");
    REQUIRE(saves.restore(*copy, game.path() / "save"));
    CHECK(read(game.path() / "save" / "deep" / "slot1.sav") == "niveau 3");
    CHECK_FALSE(std::filesystem::exists(game.path() / "save.hurbex-old"));
}

TEST_CASE("Saves: a copy that cannot be made is announced") {
    test::TempDir game;
    test::TempDir backups;
    test::MemoryStorage storage;
    EventBus bus;
    game.write("save/slot1.sav", "niveau 3");
    backups.write("root", "a file where the folder of the copies should be");
    SaveService saves(storage, bus, backups.path() / "root");
    int failed = 0;
    bus.subscribe<events::SauvegardeRatee>([&failed](const events::SauvegardeRatee&) { ++failed; });
    CHECK_FALSE(saves.backup("steam:1", game.path() / "save", true));
    CHECK(failed == 1);
}
