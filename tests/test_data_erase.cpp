// Tests of "Delete all my data" (src/services/export/DataErase.cpp).
#include "TempDir.h"
#include "hurbex/export/DataErase.h"

#include <catch2/catch_test_macros.hpp>

using namespace hurbex;
namespace fs = std::filesystem;

namespace {

void fill(const test::TempDir& dir) {
    dir.write("hurbex.db", "library");
    dir.write("hurbex.db-wal", "wal");
    dir.write("covers/steam_1.jpg", "picture");
    dir.write("saves/steam_1/2026-12-04/save.dat", "copy");
}

} // namespace

TEST_CASE("Erase: nothing happens when it was not asked") {
    test::TempDir dir;
    fill(dir);
    CHECK_FALSE(eraseIfAsked(dir.path()));
    CHECK(fs::exists(dir.path() / "hurbex.db"));
}

TEST_CASE("Erase: everything goes, the copies of saves stay by default") {
    test::TempDir dir;
    fill(dir);
    REQUIRE(askErase(dir.path(), false));
    CHECK(fs::exists(dir.path() / "hurbex.db")); // nothing is deleted before the next start
    CHECK(eraseIfAsked(dir.path()));
    CHECK_FALSE(fs::exists(dir.path() / "hurbex.db"));
    CHECK_FALSE(fs::exists(dir.path() / "hurbex.db-wal"));
    CHECK_FALSE(fs::exists(dir.path() / "covers"));
    CHECK(fs::exists(dir.path() / "saves/steam_1/2026-12-04/save.dat"));
    CHECK_FALSE(fs::exists(dir.path() / kEraseRequestFile)); // done once
    CHECK_FALSE(eraseIfAsked(dir.path()));
}

TEST_CASE("Erase: the copies of saves go too when the player asked for it") {
    test::TempDir dir;
    fill(dir);
    REQUIRE(askErase(dir.path(), true));
    CHECK(eraseIfAsked(dir.path()));
    CHECK(fs::is_empty(dir.path()));
}

TEST_CASE("Erase: an unreadable request keeps the copies of saves") {
    test::TempDir dir;
    fill(dir);
    dir.write(kEraseRequestFile, "???");
    CHECK(eraseIfAsked(dir.path()));
    CHECK_FALSE(fs::exists(dir.path() / "hurbex.db"));
    CHECK(fs::exists(dir.path() / "saves"));
}

TEST_CASE("Erase: from the demo, only the demo goes") {
    test::TempDir dir;
    fill(dir);
    for (const auto* file : {"demo.db", "demo.db-wal", "demo.db-shm", "showcase.db"}) {
        dir.write(file, "demo");
    }
    REQUIRE(askDemoErase(dir.path(), "demo.db"));
    CHECK_FALSE(eraseIfAsked(dir.path())); // not the request that deletes everything
    CHECK(eraseDemoIfAsked(dir.path()));
    CHECK_FALSE(fs::exists(dir.path() / "demo.db"));
    CHECK_FALSE(fs::exists(dir.path() / "demo.db-wal"));
    CHECK_FALSE(fs::exists(dir.path() / "demo.db-shm"));
    for (const auto* file : {"hurbex.db", "hurbex.db-wal", "covers/steam_1.jpg", "saves/steam_1", "showcase.db"}) {
        CHECK(fs::exists(dir.path() / file));
    }
    CHECK_FALSE(eraseDemoIfAsked(dir.path())); // done once
}

TEST_CASE("Erase: a demo request that names another file deletes nothing") {
    test::TempDir dir;
    fill(dir);
    for (const auto* name : {"hurbex.db", "../demo.db", "", "covers"}) {
        dir.write(kDemoEraseRequestFile, name);
        CHECK_FALSE(eraseDemoIfAsked(dir.path()));
        CHECK(fs::exists(dir.path() / "hurbex.db"));
        CHECK(fs::exists(dir.path() / "covers/steam_1.jpg"));
    }
}
