// Tests of the cover tint (src/services/library/CoverTint.cpp), of the colours made from it
// (src/ui/logic/GameColor.cpp) and of its keeping by CoverService.
#include "MemoryStorage.h"
#include "TempDir.h"
#include "hurbex/library/CoverService.h"
#include "hurbex/library/CoverTint.h"
#include "hurbex/ui/GameColor.h"

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <fstream>
#include <vector>

using namespace hurbex;
using hurbex::test::TempDir;

namespace {

constexpr int kW = 40;
constexpr int kH = 56;

// A picture of kW x kH pixels, all of `base`; `paint` may change some of them.
struct Picture {
    std::vector<std::uint8_t> rgba;
    explicit Picture(Tint base, std::uint8_t alpha = 255) : rgba(static_cast<std::size_t>(kW) * kH * 4) {
        for (std::size_t i = 0; i < rgba.size(); i += 4) {
            rgba[i] = base.r;
            rgba[i + 1] = base.g;
            rgba[i + 2] = base.b;
            rgba[i + 3] = alpha;
        }
    }
    // Paints the first `rows` rows.
    void paintRows(int rows, Tint colour) {
        for (int y = 0; y < rows; ++y) {
            for (int x = 0; x < kW; ++x) {
                const auto i = (static_cast<std::size_t>(y) * kW + x) * 4;
                rgba[i] = colour.r;
                rgba[i + 1] = colour.g;
                rgba[i + 2] = colour.b;
            }
        }
    }
};

// The biggest of the three channels: 0 = red, 1 = green, 2 = blue.
int strongest(Tint t) { return t.r >= t.g && t.r >= t.b ? 0 : (t.g >= t.b ? 1 : 2); }

// Writes `picture` as a TGA like Hurbex's covers: uncompressed, 32-bit, blue-green-red-alpha.
void writeTga(const std::filesystem::path& file, const Picture& picture) {
    std::vector<std::uint8_t> bytes(18, 0);
    bytes[2] = 2;
    bytes[12] = kW & 0xFF;
    bytes[13] = kW >> 8;
    bytes[14] = kH & 0xFF;
    bytes[15] = kH >> 8;
    bytes[16] = 32;
    bytes[17] = 0x28; // rows from the top, 8 bits of alpha
    for (std::size_t i = 0; i < picture.rgba.size(); i += 4) {
        bytes.push_back(picture.rgba[i + 2]);
        bytes.push_back(picture.rgba[i + 1]);
        bytes.push_back(picture.rgba[i]);
        bytes.push_back(picture.rgba[i + 3]);
    }
    std::ofstream(file, std::ios::binary).write(reinterpret_cast<const char*>(bytes.data()),
                                                static_cast<std::streamsize>(bytes.size()));
}

// Makes a blue TGA cover when the picture's name says "blue", a red one otherwise.
class TwoColourCoverImages final : public ICoverImages {
public:
    bool makeCover(const std::filesystem::path& picture, const std::filesystem::path& target) override {
        const bool blue = picture.filename().string().find("blue") != std::string::npos;
        writeTga(target, Picture(blue ? Tint{40, 110, 230} : Tint{190, 40, 30}));
        return true;
    }
    bool makeBanner(const std::filesystem::path& picture, const std::filesystem::path& target) override {
        return makeCover(picture, target);
    }
};

// Makes a red TGA cover, whatever the picture (a real one would be decoded by WIC).
class RedCoverImages final : public ICoverImages {
public:
    bool makeCover(const std::filesystem::path&, const std::filesystem::path& target) override {
        writeTga(target, Picture(Tint{190, 40, 30}));
        return true;
    }
    bool makeBanner(const std::filesystem::path& picture, const std::filesystem::path& target) override {
        return makeCover(picture, target);
    }
    bool makeThumbnail(const std::filesystem::path& picture, const std::filesystem::path& target) override {
        return makeCover(picture, target);
    }
};

} // namespace

TEST_CASE("Cover tint: the colour that stands out wins") {
    // A red cover (Red Dead style): red.
    const auto red = dominantTint(Picture(Tint{170, 35, 25}).rgba, kW, kH);
    REQUIRE(red.has_value());
    CHECK(strongest(*red) == 0);

    // Mostly green with some brown earth (Minecraft style): green.
    Picture grass(Tint{70, 150, 50});
    grass.paintRows(15, Tint{110, 80, 50});
    const auto green = dominantTint(grass.rgba, kW, kH);
    REQUIRE(green.has_value());
    CHECK(strongest(*green) == 1);

    // A dark cover with a bright blue band (a logo): the blue wins over the dark pixels.
    Picture night(Tint{12, 12, 16});
    night.paintRows(8, Tint{40, 110, 230});
    const auto blue = dominantTint(night.rgba, kW, kH);
    REQUIRE(blue.has_value());
    CHECK(strongest(*blue) == 2);
    CHECK(blue->b > 150);
}

TEST_CASE("Cover tint: black and white gives grey, transparent gives nothing") {
    Picture greys(Tint{200, 200, 200});
    greys.paintRows(28, Tint{30, 30, 30});
    const auto grey = dominantTint(greys.rgba, kW, kH);
    REQUIRE(grey.has_value());
    CHECK(grey->r == grey->g);
    CHECK(grey->g == grey->b);

    CHECK_FALSE(dominantTint(Picture(Tint{255, 0, 0}, 0).rgba, kW, kH).has_value());
    CHECK_FALSE(dominantTint({}, kW, kH).has_value());
}

TEST_CASE("Cover tint: read from a TGA cover file, kept as #rrggbb") {
    TempDir dir;
    const auto file = dir.path() / "cover.tga";
    writeTga(file, Picture(Tint{40, 110, 230}));
    const auto tint = tintOfTgaFile(file);
    REQUIRE(tint.has_value());
    CHECK(*tint == Tint{40, 110, 230});
    CHECK_FALSE(tintOfTgaFile(dir.path() / "missing.tga").has_value());

    CHECK(tintToText(Tint{40, 110, 230}) == "#286ee6");
    CHECK(tintFromText("#286ee6") == Tint{40, 110, 230});
    CHECK_FALSE(tintFromText("").has_value());
    CHECK_FALSE(tintFromText("#12345").has_value());
    CHECK_FALSE(tintFromText("#zz0000").has_value());
}

TEST_CASE("Tint colours: the cover's hue, light accent and dark deep") {
    const GameColors red = tintColors(Rgb{190, 40, 30});
    CHECK(red.accent.r > red.accent.g);
    CHECK(red.accent.r > red.accent.b);
    CHECK(luminance(red.deep) < luminance(red.accent));
    // Without a tint, the game's own colour (from its id) as before.
    CHECK(colorsFor("steam:570", std::nullopt) == gameColors("steam:570"));
    CHECK(colorsFor("steam:570", Rgb{190, 40, 30}) == red);
}

TEST_CASE("Covers: the tint is computed with the cover and forgotten with it") {
    TempDir dir;
    test::MemoryStorage storage;
    RedCoverImages images;
    CoverService covers(storage, images, dir.path() / "covers");

    CHECK_FALSE(covers.tint("steam:1174180").has_value());
    REQUIRE(covers.importCover("steam:1174180", dir.path() / "box.jpg"));
    const auto tint = covers.tint("steam:1174180");
    REQUIRE(tint.has_value());
    CHECK(strongest(*tint) == 0);
    CHECK(storage.settings["game.steam:1174180.tint"] == tintToText(*tint));

    covers.resetCover("steam:1174180");
    CHECK_FALSE(covers.tint("steam:1174180").has_value());
}

TEST_CASE("Covers: a cover made before tints existed gets its tint once") {
    TempDir dir;
    test::MemoryStorage storage;
    RedCoverImages images;
    std::filesystem::create_directories(dir.path() / "covers");
    const auto old = dir.path() / "covers" / "steam-570-1.tga";
    writeTga(old, Picture(Tint{40, 110, 230}));
    storage.settings["game.steam:570.cover"] = old.string();

    CoverService covers(storage, images, dir.path() / "covers");
    CHECK_FALSE(covers.tint("steam:570").has_value()); // not computed yet
    CHECK(covers.computeMissingTint("steam:570"));
    CHECK_FALSE(covers.computeMissingTint("steam:570")); // only once
    const auto tint = covers.tint("steam:570");
    REQUIRE(tint.has_value());
    CHECK(strongest(*tint) == 2);
    CHECK_FALSE(covers.computeMissingTint("steam:999")); // no cover: nothing to do
}

TEST_CASE("Covers today: the tint follows the cover on screen: the chosen one, then the downloaded one again") {
    TempDir dir;
    test::MemoryStorage storage;
    TwoColourCoverImages images;
    CoverService covers(storage, images, dir.path() / "covers");

    REQUIRE(covers.importOnlineCover("steam:620", dir.path() / "red-grid.png"));
    REQUIRE(covers.tint("steam:620").has_value());
    CHECK(strongest(*covers.tint("steam:620")) == 0); // red, from the downloaded cover

    REQUIRE(covers.importCover("steam:620", dir.path() / "blue-mine.png"));
    CHECK(strongest(*covers.tint("steam:620")) == 2); // blue, from the player's cover

    REQUIRE(covers.importOnlineCover("steam:620", dir.path() / "red-grid2.png"));
    CHECK(strongest(*covers.tint("steam:620")) == 2); // a new download never changes the tint shown

    covers.resetCover("steam:620");
    CHECK(strongest(*covers.tint("steam:620")) == 0); // back to the downloaded cover's red

    CoverService restarted(storage, images, dir.path() / "covers");
    CHECK(strongest(*restarted.tint("steam:620")) == 0); // kept in the database
}
