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
        if (realTga) {
            writeGreyTga(target);
        } else {
            std::ofstream(target, std::ios::binary) << "TGA";
        }
        return true;
    }
    bool makeBanner(const std::filesystem::path& picture, const std::filesystem::path& target) override {
        return makeCover(picture, target);
    }
    int calls = 0;
    bool realTga = false; // a real 8 x 8 grey TGA (the soft background reads it), else 3 bytes

    static void writeGreyTga(const std::filesystem::path& target) {
        std::ofstream out(target, std::ios::binary);
        const unsigned char header[18] = {0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 8, 0, 8, 0, 32, 0x28};
        out.write(reinterpret_cast<const char*>(header), sizeof header);
        for (int i = 0; i < 64; ++i) {
            out.put(static_cast<char>(0x40)).put(static_cast<char>(0x40)).put(static_cast<char>(0x40)).put(static_cast<char>(0xff));
        }
    }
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

TEST_CASE("Home background: the banner by default, the choice kept per game") {
    TempDir dir;
    test::MemoryStorage storage;
    FakeCoverImages images;
    CoverService covers(storage, images, dir.path() / "covers");

    CHECK(covers.backdropSource("steam:1") == BackdropSource::Banner);
    CHECK_FALSE(covers.backdrop("steam:1").has_value()); // no banner yet
    REQUIRE(covers.importBanner("steam:1", dir.path() / "hero.png"));
    const auto shown = covers.backdrop("steam:1"); // the banner's sharp copy
    REQUIRE(shown.has_value());
    CHECK(shown->extension() == ".jpg");

    covers.setBackdropSource("steam:1", BackdropSource::None);
    CHECK_FALSE(covers.backdrop("steam:1").has_value());
    CHECK(storage.settings["game.steam:1.backdrop"] == "none");
    CoverService again(storage, images, dir.path() / "covers"); // Hurbex restarted
    CHECK(again.backdropSource("steam:1") == BackdropSource::None);
    CHECK(again.backdropSource("steam:2") == BackdropSource::Banner); // other games untouched
}

TEST_CASE("Home background: the cover, softened into its own small file, follows a new cover") {
    TempDir dir;
    test::MemoryStorage storage;
    FakeCoverImages images;
    images.realTga = true;
    CoverService covers(storage, images, dir.path() / "covers");

    CHECK_FALSE(covers.setBackdropSource("epic:a", BackdropSource::Cover)); // no cover yet
    CHECK(covers.backdropSource("epic:a") == BackdropSource::Cover);    // the choice is kept anyway
    CHECK_FALSE(covers.backdrop("epic:a").has_value());

    REQUIRE(covers.importCover("epic:a", dir.path() / "box.png")); // the soft picture is made now
    const auto first = covers.backdrop("epic:a");
    REQUIRE(first.has_value());
    CHECK(*first != *covers.cover("epic:a"));
    REQUIRE(covers.importCover("epic:a", dir.path() / "other.png"));
    const auto second = covers.backdrop("epic:a");
    REQUIRE(second.has_value());
    CHECK(*second != *first); // a new name: RmlUi keeps pictures by name
    CHECK_FALSE(std::filesystem::exists(*first));
}

TEST_CASE("Home background: the player's own picture, back to the banner when its file is gone") {
    TempDir dir;
    test::MemoryStorage storage;
    FakeCoverImages images;
    CoverService covers(storage, images, dir.path() / "covers");
    REQUIRE(covers.importBanner("gog:z", dir.path() / "hero.png"));

    CHECK_FALSE(covers.importBackdrop("gog:z", dir.path() / "broken.png"));
    CHECK(covers.backdropSource("gog:z") == BackdropSource::Banner); // unreadable: nothing changes
    REQUIRE(covers.importBackdrop("gog:z", dir.path() / "wallpaper.png"));
    CHECK(covers.backdropSource("gog:z") == BackdropSource::Picture);
    const auto own = covers.backdrop("gog:z");
    REQUIRE(own.has_value());
    CHECK(*own != *covers.banner("gog:z"));
    CHECK(covers.hasBackdropPicture("gog:z"));

    std::filesystem::remove(*own); // deleted by hand
    CHECK(covers.backdrop("gog:z") != own);
    CHECK(covers.backdrop("gog:z").has_value()); // the banner's sharp copy
}

TEST_CASE("Home background: the source names, and anything unknown means the banner") {
    CHECK(backdropSourceText(BackdropSource::Banner) == "banner");
    CHECK(backdropSourceText(BackdropSource::Cover) == "cover");
    CHECK(backdropSourceText(BackdropSource::Picture) == "picture");
    CHECK(backdropSourceText(BackdropSource::None) == "none");
    CHECK(backdropSourceFrom("cover") == BackdropSource::Cover);
    CHECK(backdropSourceFrom("none") == BackdropSource::None);
    CHECK(backdropSourceFrom("") == BackdropSource::Banner);
    CHECK(backdropSourceFrom("wallpaper?") == BackdropSource::Banner);
}

TEST_CASE("Home background: a banner comes with a sharp copy, shown behind Home instead of it") {
    TempDir dir;
    test::MemoryStorage storage;
    FakeCoverImages images;
    CoverService covers(storage, images, dir.path() / "covers");

    REQUIRE(covers.importBanner("steam:9", dir.path() / "hero.png"));
    CHECK(covers.hasOnlineBannerBackdrop("steam:9"));
    const auto sharp = covers.backdrop("steam:9");
    REQUIRE(sharp.has_value());
    CHECK(*sharp != *covers.banner("steam:9"));
    CHECK(sharp->extension() == ".jpg");

    // A chosen banner: its own sharp copy; back to the original one with it.
    REQUIRE(covers.importChosenBanner("steam:9", dir.path() / "mine.png"));
    const auto chosen = covers.backdrop("steam:9");
    REQUIRE(chosen.has_value());
    CHECK(*chosen != *sharp);
    covers.resetBanner("steam:9");
    CHECK(covers.backdrop("steam:9") == sharp);
    CHECK_FALSE(std::filesystem::exists(*chosen));

    // A banner from before the sharp copies (deleted by hand here): the banner itself.
    std::filesystem::remove(*sharp);
    CHECK_FALSE(covers.hasOnlineBannerBackdrop("steam:9"));
    CHECK(covers.backdrop("steam:9") == covers.banner("steam:9"));
}

TEST_CASE("Soft cover: made when wanted, then again with each new cover") {
    TempDir dir;
    test::MemoryStorage storage;
    FakeCoverImages images;
    images.realTga = true;
    CoverService covers(storage, images, dir.path() / "covers");

    CHECK_FALSE(covers.computeMissingSoft("epic:s")); // no cover: nothing to soften
    REQUIRE(covers.importCover("epic:s", dir.path() / "box.png"));
    CHECK_FALSE(covers.soft("epic:s").has_value()); // nobody wanted it yet
    REQUIRE(covers.computeMissingSoft("epic:s"));
    const auto first = covers.soft("epic:s");
    REQUIRE(first.has_value());
    CHECK_FALSE(covers.computeMissingSoft("epic:s")); // nothing more to do
    CHECK(covers.backdropSource("epic:s") == BackdropSource::Banner); // Home's background is untouched

    REQUIRE(covers.importCover("epic:s", dir.path() / "other.png"));
    const auto second = covers.soft("epic:s");
    REQUIRE(second.has_value());
    CHECK(*second != *first);

    // Left behind by an older version: made again.
    std::filesystem::last_write_time(*second, std::filesystem::last_write_time(*covers.cover("epic:s")) - std::chrono::hours(1));
    CHECK(covers.computeMissingSoft("epic:s"));

    covers.resetCover("epic:s"); // no cover any more
    CHECK_FALSE(covers.soft("epic:s").has_value());
}

TEST_CASE("Cover reflection: made with each cover shown, and for an older cover on demand") {
    TempDir dir;
    test::MemoryStorage storage;
    FakeCoverImages images;
    images.realTga = true;
    CoverService covers(storage, images, dir.path() / "covers");

    CHECK_FALSE(covers.reflection("epic:r").has_value());
    REQUIRE(covers.importOnlineCover("epic:r", dir.path() / "box.png"));
    const auto first = covers.reflection("epic:r");
    REQUIRE(first.has_value());
    REQUIRE(covers.importCover("epic:r", dir.path() / "mine.png")); // the chosen one is shown now
    const auto second = covers.reflection("epic:r");
    REQUIRE(second.has_value());
    CHECK(*second != *first);
    CHECK_FALSE(std::filesystem::exists(*first));

    std::filesystem::remove(*second); // as for a cover made before reflections existed
    CHECK_FALSE(covers.reflection("epic:r").has_value());
    CHECK(covers.computeMissingReflection("epic:r"));
    CHECK(covers.reflection("epic:r").has_value());
    CHECK_FALSE(covers.computeMissingReflection("epic:r")); // nothing more to do

    covers.resetCover("epic:r"); // the online cover again: its own reflection
    CHECK(covers.reflection("epic:r").has_value());
}
