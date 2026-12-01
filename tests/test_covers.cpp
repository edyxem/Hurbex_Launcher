// Tests of the covers chosen by the player (src/services/library/CoverService.cpp).
#include "MemoryStorage.h"
#include "TempDir.h"
#include "hurbex/core/Utf8Path.h"
#include "FakePlatform.h"
#include "hurbex/core/PlatformRegistry.h"
#include "hurbex/library/CoverService.h"
#include "hurbex/library/LibraryService.h"

#include <catch2/catch_test_macros.hpp>

#include <fstream>
#include <memory>

using namespace hurbex;
using hurbex::test::TempDir;

namespace {

// Writes a small file instead of a real image; "broken.png" cannot be read.
class FakeCoverImages final : public ICoverImages {
public:
    bool makeCover(const std::filesystem::path& picture, const std::filesystem::path& target) override {
        ++calls;
        if (picture.filename() == "broken.png") {
            return false;
        }
        std::ofstream(target, std::ios::binary) << "TGA";
        return true;
    }
    bool makeBanner(const std::filesystem::path& picture, const std::filesystem::path& target) override {
        return makeCover(picture, target);
    }
    int calls = 0;
};

} // namespace

TEST_CASE("Covers: none at first, then the imported one, kept in the database") {
    TempDir dir;
    test::MemoryStorage storage;
    FakeCoverImages images;
    CoverService covers(storage, images, dir.path() / "covers");

    CHECK_FALSE(covers.cover("steam:620").has_value());
    REQUIRE(covers.importCover("steam:620", dir.path() / "box.jpg"));
    const auto file = covers.cover("steam:620");
    REQUIRE(file.has_value());
    CHECK(std::filesystem::exists(*file));
    CHECK(file->parent_path() == dir.path() / "covers");
    CHECK(storage.settings["game.steam:620.cover"] == pathToUtf8(*file));

    // A new service (Hurbex restarted) finds it again.
    CoverService again(storage, images, dir.path() / "covers");
    CHECK(again.cover("steam:620") == file);
}

TEST_CASE("Covers: a new import gets a new file and removes the old one") {
    TempDir dir;
    test::MemoryStorage storage;
    FakeCoverImages images;
    CoverService covers(storage, images, dir.path() / "covers");

    REQUIRE(covers.importCover("epic:fn", dir.path() / "a.png"));
    const auto first = *covers.cover("epic:fn");
    REQUIRE(covers.importCover("epic:fn", dir.path() / "b.png"));
    const auto second = *covers.cover("epic:fn");
    CHECK(first != second);
    CHECK_FALSE(std::filesystem::exists(first));
    CHECK(std::filesystem::exists(second));
}

TEST_CASE("Covers: an unreadable picture keeps the old cover; reset brings the gradient back") {
    TempDir dir;
    test::MemoryStorage storage;
    FakeCoverImages images;
    CoverService covers(storage, images, dir.path() / "covers");

    REQUIRE(covers.importCover("local:game", dir.path() / "good.png"));
    const auto kept = *covers.cover("local:game");
    CHECK_FALSE(covers.importCover("local:game", dir.path() / "broken.png"));
    CHECK(covers.cover("local:game") == kept);

    covers.resetCover("local:game");
    CHECK_FALSE(covers.cover("local:game").has_value());
    CHECK_FALSE(std::filesystem::exists(kept));
}

TEST_CASE("Covers: the player's own picture is never removed, a file deleted by hand is forgotten") {
    TempDir dir;
    dir.write("pictures/mine.tga", "mine");
    test::MemoryStorage storage;
    storage.settings["game.gog:1.cover"] = pathToUtf8(dir.path() / "pictures" / "mine.tga");
    FakeCoverImages images;
    CoverService covers(storage, images, dir.path() / "covers");

    covers.resetCover("gog:1"); // the file is outside the covers folder: it stays
    CHECK(std::filesystem::exists(dir.path() / "pictures" / "mine.tga"));

    REQUIRE(covers.importCover("gog:2", dir.path() / "x.png"));
    std::filesystem::remove(*covers.cover("gog:2"));
    CHECK_FALSE(covers.cover("gog:2").has_value());
}

TEST_CASE("Covers: file names keep only letters and digits of the game id") {
    CHECK(CoverService::fileName("steam:620", 42) == "steam-620-42.tga");
    CHECK(CoverService::fileName("local:D:/Jeux/Été/x.exe", 1).find_first_of(":/\\") == std::string::npos);
}

TEST_CASE("Covers: a banner is kept apart from the cover, a new one replaces the old file") {
    TempDir dir;
    test::MemoryStorage storage;
    FakeCoverImages images;
    CoverService covers(storage, images, dir.path() / "covers");

    CHECK_FALSE(covers.banner("steam:620").has_value());
    REQUIRE(covers.importBanner("steam:620", dir.path() / "hero.png"));
    const auto first = covers.banner("steam:620");
    REQUIRE(first.has_value());
    CHECK(first->filename().string().starts_with("banner-"));
    CHECK_FALSE(covers.cover("steam:620").has_value()); // the banner is not a cover
    CHECK(storage.settings["game.steam:620.banner"] == pathToUtf8(*first));

    REQUIRE(covers.importBanner("steam:620", dir.path() / "hero2.png"));
    const auto second = covers.banner("steam:620");
    REQUIRE(second.has_value());
    CHECK(*second != *first);
    CHECK_FALSE(std::filesystem::exists(*first)); // the old banner file is gone

    CHECK_FALSE(covers.importBanner("steam:620", dir.path() / "broken.png")); // unreadable: kept
    CHECK(covers.banner("steam:620") == second);
}

TEST_CASE("Covers: the downloaded cover and the chosen one are kept apart") {
    TempDir dir;
    test::MemoryStorage storage;
    FakeCoverImages images;
    CoverService covers(storage, images, dir.path() / "covers");

    REQUIRE(covers.importOnlineCover("steam:620", dir.path() / "grid.png"));
    const auto online = covers.cover("steam:620");
    REQUIRE(online.has_value());
    CHECK(covers.hasOnlineCover("steam:620"));
    CHECK_FALSE(covers.hasChosenCover("steam:620")); // nothing to undo: no "Original cover"

    REQUIRE(covers.importCover("steam:620", dir.path() / "mine.png"));
    const auto chosen = covers.cover("steam:620");
    REQUIRE(chosen.has_value());
    CHECK(*chosen != *online); // the player's choice is shown
    CHECK(covers.hasChosenCover("steam:620"));
    CHECK(std::filesystem::exists(*online)); // the downloaded one is still there

    // A new download never replaces the player's choice on screen.
    REQUIRE(covers.importOnlineCover("steam:620", dir.path() / "grid2.png"));
    CHECK(covers.cover("steam:620") == chosen);

    // "Original cover": the player's file goes, the downloaded cover comes back.
    covers.resetCover("steam:620");
    CHECK_FALSE(covers.hasChosenCover("steam:620"));
    CHECK_FALSE(std::filesystem::exists(*chosen));
    const auto back = covers.cover("steam:620");
    REQUIRE(back.has_value());
    CHECK(back->filename().string().starts_with("steam-620-"));
    CHECK(storage.settings["game.steam:620.cover"].empty());
    CHECK_FALSE(storage.settings["game.steam:620.cover_online"].empty());
}

// ---- Behaviour fixed before the "Edit the visuals" window (F-FI-05): must stay the same. ----

TEST_CASE("Covers today: the player's choice is kept when the game is uninstalled and installed again") {
    TempDir dir;
    test::MemoryStorage storage;
    FakeCoverImages images;
    EventBus bus;
    PlatformRegistry platforms;
    auto store = std::make_unique<test::FakePlatform>(PlatformId::Steam);
    auto* steam = store.get();
    platforms.add(std::move(store));
    LibraryService library(platforms, storage, bus);
    CoverService covers(storage, images, dir.path() / "covers");

    steam->games = {test::FakePlatform::game(PlatformId::Steam, "620", "Portal 2")};
    library.refresh();
    REQUIRE(covers.importOnlineCover("steam:620", dir.path() / "grid.png"));
    REQUIRE(covers.importBanner("steam:620", dir.path() / "hero.png"));
    REQUIRE(covers.importCover("steam:620", dir.path() / "mine.png"));
    const auto chosen = covers.cover("steam:620");
    const auto banner = covers.banner("steam:620");

    steam->games.clear(); // uninstalled
    library.refresh();
    REQUIRE_FALSE(library.find("steam:620").has_value());
    steam->games = {test::FakePlatform::game(PlatformId::Steam, "620", "Portal 2")}; // installed again
    library.refresh();
    REQUIRE(library.find("steam:620").has_value());

    CoverService restarted(storage, images, dir.path() / "covers");
    CHECK(restarted.cover("steam:620") == chosen);
    CHECK(restarted.hasChosenCover("steam:620"));
    CHECK(restarted.hasOnlineCover("steam:620"));
    CHECK(restarted.banner("steam:620") == banner);
}

TEST_CASE("Covers today: reset with no chosen cover changes nothing") {
    TempDir dir;
    test::MemoryStorage storage;
    FakeCoverImages images;
    CoverService covers(storage, images, dir.path() / "covers");
    REQUIRE(covers.importOnlineCover("steam:620", dir.path() / "grid.png"));
    const auto online = covers.cover("steam:620");
    covers.resetCover("steam:620");
    CHECK(covers.cover("steam:620") == online);
    CHECK(std::filesystem::exists(*online));
    covers.resetCover("steam:999"); // a game without any picture: nothing happens
    CHECK_FALSE(covers.cover("steam:999").has_value());
}

TEST_CASE("Covers today: an unreadable download keeps the previous downloaded cover") {
    TempDir dir;
    test::MemoryStorage storage;
    FakeCoverImages images;
    CoverService covers(storage, images, dir.path() / "covers");
    REQUIRE(covers.importOnlineCover("steam:620", dir.path() / "grid.png"));
    const auto online = covers.cover("steam:620");
    CHECK_FALSE(covers.importOnlineCover("steam:620", dir.path() / "broken.png"));
    CHECK(covers.cover("steam:620") == online);
    CHECK(std::filesystem::exists(*online));
}

TEST_CASE("Covers: a banner chosen by the player is shown, the downloaded one is kept behind it") {
    TempDir dir;
    test::MemoryStorage storage;
    FakeCoverImages images;
    CoverService covers(storage, images, dir.path() / "covers");

    REQUIRE(covers.importBanner("steam:620", dir.path() / "hero.png"));
    const auto online = covers.banner("steam:620");
    REQUIRE(online.has_value());
    CHECK(covers.hasOnlineBanner("steam:620"));
    CHECK_FALSE(covers.hasChosenBanner("steam:620"));

    REQUIRE(covers.importChosenBanner("steam:620", dir.path() / "mine.png"));
    const auto chosen = covers.banner("steam:620");
    REQUIRE(chosen.has_value());
    CHECK(*chosen != *online);
    CHECK(covers.hasChosenBanner("steam:620"));
    CHECK(std::filesystem::exists(*online)); // the downloaded banner is still there
    CHECK(storage.settings["game.steam:620.banner_chosen"] == pathToUtf8(*chosen));

    REQUIRE(covers.importBanner("steam:620", dir.path() / "hero2.png")); // a new download
    CHECK(covers.banner("steam:620") == chosen);                        // never replaces the choice on screen

    CHECK_FALSE(covers.importChosenBanner("steam:620", dir.path() / "broken.png")); // unreadable: kept
    CHECK(covers.banner("steam:620") == chosen);

    // A new service (Hurbex restarted) finds the choice again.
    CoverService restarted(storage, images, dir.path() / "covers");
    CHECK(restarted.banner("steam:620") == chosen);

    // "Original banner": the player's file goes, the downloaded banner comes back.
    covers.resetBanner("steam:620");
    CHECK_FALSE(covers.hasChosenBanner("steam:620"));
    CHECK_FALSE(std::filesystem::exists(*chosen));
    REQUIRE(covers.banner("steam:620").has_value());
    CHECK(covers.banner("steam:620") != chosen);
    CHECK(covers.hasOnlineBanner("steam:620"));
}

TEST_CASE("Covers: the cover and the banner are reset one at a time") {
    TempDir dir;
    test::MemoryStorage storage;
    FakeCoverImages images;
    CoverService covers(storage, images, dir.path() / "covers");
    REQUIRE(covers.importCover("local:x", dir.path() / "box.png"));
    REQUIRE(covers.importChosenBanner("local:x", dir.path() / "wide.png"));

    covers.resetBanner("local:x");
    CHECK(covers.hasChosenCover("local:x")); // the cover is untouched
    CHECK_FALSE(covers.banner("local:x").has_value()); // no banner downloaded: none

    REQUIRE(covers.importChosenBanner("local:x", dir.path() / "wide.png"));
    covers.resetCover("local:x");
    CHECK(covers.hasChosenBanner("local:x")); // the banner is untouched
    CHECK_FALSE(covers.cover("local:x").has_value());
}
