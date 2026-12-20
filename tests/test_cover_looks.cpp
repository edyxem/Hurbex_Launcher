// Tests of the looks: a cover and the Home background kept with it (CoverLooks.h, CoverService.cpp).
#include "MemoryStorage.h"
#include "TempDir.h"
#include "hurbex/library/CoverLooks.h"
#include "hurbex/library/CoverService.h"

#include <catch2/catch_test_macros.hpp>

#include <fstream>
#include <iterator>
#include <string>

using namespace hurbex;
using hurbex::test::TempDir;

namespace {

// The "picture" made is the name of the picture given: each one has its own content.
class NamedImages final : public ICoverImages {
public:
    bool makeCover(const std::filesystem::path& picture, const std::filesystem::path& target) override {
        if (picture.filename() == "broken.png") {
            return false;
        }
        std::ofstream(target, std::ios::binary) << picture.filename().string();
        return true;
    }
    bool makeBanner(const std::filesystem::path& picture, const std::filesystem::path& target) override {
        return makeCover(picture, target);
    }
};

std::string content(const std::optional<std::filesystem::path>& file) {
    if (!file) {
        return "(none)";
    }
    std::ifstream in(*file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

std::size_t filesIn(const std::filesystem::path& folder) {
    return static_cast<std::size_t>(
        std::distance(std::filesystem::directory_iterator(folder), std::filesystem::directory_iterator{}));
}

} // namespace

TEST_CASE("Looks: kept as text, damaged lines skipped") {
    const std::vector<CoverLook> looks{{"aa", "picture", "c1.tga", "b1.jpg"}, {"bb", "none", "c2.tga", ""}};
    CHECK(looksFromText(looksToText(looks)) == looks);
    CHECK(looksFromText("").empty());
    CHECK(looksFromText("nonsense\n|picture|c.tga|\naa|none\naa|none|c.tga|x|y\n").empty());
    CHECK(looksFromText("aa|picture|..\\c.tga|b.jpg\naa|picture|c.tga|C:/b.jpg\n").empty()); // out of the folder
}

TEST_CASE("Looks: one per cover, the newest first, the oldest goes") {
    std::vector<CoverLook> looks;
    for (std::size_t i = 0; i < kMaxLooks; ++i) {
        CHECK(putLookFirst(looks, {std::to_string(i), "none", "c.tga", ""}).empty());
    }
    const auto replaced = putLookFirst(looks, {"3", "picture", "d.tga", "b.jpg"});
    REQUIRE(replaced.size() == 1);
    CHECK(replaced[0].coverFile == "c.tga");
    CHECK(looks.size() == kMaxLooks);
    CHECK(looks.front().source == "picture");
    CHECK(putLookFirst(looks, CoverLook(looks.front())).empty()); // the same again: its files stay
    const auto oldest = putLookFirst(looks, {"new", "none", "e.tga", ""});
    REQUIRE(oldest.size() == 1);
    CHECK(oldest[0].key == "0");
}

TEST_CASE("Looks: a cover chosen again brings its background back") {
    TempDir dir;
    test::MemoryStorage storage;
    NamedImages images;
    CoverService covers(storage, images, dir.path() / "covers");
    REQUIRE(covers.importOnlineCover("steam:1", dir.path() / "online.png"));
    REQUIRE(covers.importBanner("steam:1", dir.path() / "hero.png"));
    CHECK(covers.otherLooks("steam:1").empty());

    REQUIRE(covers.importCover("steam:1", dir.path() / "red.png"));
    CHECK(covers.backdropSource("steam:1") == BackdropSource::Banner); // a new cover: nothing else changes
    REQUIRE(covers.importBackdrop("steam:1", dir.path() / "red-wide.png"));
    REQUIRE(covers.importCover("steam:1", dir.path() / "blue.png"));
    CHECK(content(covers.backdrop("steam:1")) == "red-wide.png");
    REQUIRE(covers.importBackdrop("steam:1", dir.path() / "blue-wide.png"));

    REQUIRE(covers.importCover("steam:1", dir.path() / "red.png"));
    CHECK(content(covers.backdrop("steam:1")) == "red-wide.png");

    covers.resetCover("steam:1"); // the original cover: with the banner again
    CHECK(content(covers.cover("steam:1")) == "online.png");
    CHECK(covers.backdropSource("steam:1") == BackdropSource::Banner);
    CHECK(content(covers.backdrop("steam:1")) == "hero.png");
    CHECK(covers.otherLooks("steam:1").size() == 2); // red and blue; the one shown is not listed
    CHECK(covers.otherLooks("steam:2").empty());

    CHECK_FALSE(covers.importCover("steam:1", dir.path() / "broken.png")); // unreadable: nothing changes
    CHECK(content(covers.backdrop("steam:1")) == "hero.png");
}

TEST_CASE("Looks: a banner the game no longer has comes back as a picture of its own") {
    TempDir dir;
    test::MemoryStorage storage;
    NamedImages images;
    CoverService covers(storage, images, dir.path() / "covers");
    REQUIRE(covers.importCover("steam:1", dir.path() / "red.png"));
    REQUIRE(covers.importChosenBanner("steam:1", dir.path() / "red-banner.png"));
    REQUIRE(covers.importCover("steam:1", dir.path() / "blue.png"));
    REQUIRE(covers.importChosenBanner("steam:1", dir.path() / "blue-banner.png"));

    REQUIRE(covers.importCover("steam:1", dir.path() / "red.png"));
    CHECK(content(covers.backdrop("steam:1")) == "red-banner.png");
    CHECK(content(covers.banner("steam:1")) == "blue-banner.png"); // the game page's banner is untouched
    CHECK(covers.backdropSource("steam:1") == BackdropSource::Picture);
}

TEST_CASE("Looks: applied in one go, after a restart too, then forgotten with their files") {
    TempDir dir;
    test::MemoryStorage storage;
    NamedImages images;
    const auto folder = dir.path() / "covers";
    {
        CoverService covers(storage, images, folder);
        REQUIRE(covers.importOnlineCover("gog:a", dir.path() / "online.png"));
        REQUIRE(covers.importCover("gog:a", dir.path() / "red.png"));
        REQUIRE(covers.importBackdrop("gog:a", dir.path() / "red-wide.png"));
        REQUIRE(covers.importCover("gog:a", dir.path() / "blue.png"));
        REQUIRE(covers.setBackdropSource("gog:a", BackdropSource::None));
    }
    CoverService covers(storage, images, folder);
    const auto keyOf = [&covers](const std::string& cover) {
        for (const auto& look : covers.otherLooks("gog:a")) {
            if (content(look.cover) == cover) {
                return look.key;
            }
        }
        return std::string();
    };
    REQUIRE(covers.applyLook("gog:a", keyOf("red.png")));
    CHECK(content(covers.cover("gog:a")) == "red.png");
    CHECK(content(covers.backdrop("gog:a")) == "red-wide.png");
    REQUIRE(covers.applyLook("gog:a", keyOf("blue.png"))); // kept when it was left
    CHECK(content(covers.cover("gog:a")) == "blue.png");
    CHECK(covers.backdropSource("gog:a") == BackdropSource::None);
    REQUIRE(covers.applyLook("gog:a", keyOf("online.png")));
    CHECK_FALSE(covers.hasChosenCover("gog:a")); // the original cover, not a copy of it
    CHECK_FALSE(covers.applyLook("gog:a", "unknown"));

    const auto before = filesIn(folder);
    covers.forgetLook("gog:a", keyOf("red.png"));
    CHECK(filesIn(folder) == before - 2); // its cover and its background
    CHECK(keyOf("red.png").empty());
    CHECK(content(covers.cover("gog:a")) == "online.png");
}

TEST_CASE("Looks: switching back and forth leaves no file behind") {
    TempDir dir;
    test::MemoryStorage storage;
    NamedImages images;
    const auto folder = dir.path() / "covers";
    CoverService covers(storage, images, folder);
    REQUIRE(covers.importCover("epic:b", dir.path() / "red.png"));
    REQUIRE(covers.importBackdrop("epic:b", dir.path() / "red-wide.png"));
    REQUIRE(covers.importCover("epic:b", dir.path() / "blue.png"));
    REQUIRE(covers.importBackdrop("epic:b", dir.path() / "blue-wide.png"));
    REQUIRE(covers.importCover("epic:b", dir.path() / "red.png"));
    const auto files = filesIn(folder);
    for (int i = 0; i < 3; ++i) {
        REQUIRE(covers.importCover("epic:b", dir.path() / "blue.png"));
        REQUIRE(covers.importCover("epic:b", dir.path() / "red.png"));
    }
    CHECK(filesIn(folder) == files);
    CHECK(content(covers.backdrop("epic:b")) == "red-wide.png");
}
