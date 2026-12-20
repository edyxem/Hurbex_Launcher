// Tests of the cover pictures (src/adapters/images): crop, TGA bytes, and a real picture read
// by WIC (a small BMP written by the test).
#include "TempDir.h"
#include "hurbex/adapters/WicImageDecoder.h"

#include <catch2/catch_test_macros.hpp>

#include <fstream>

using namespace hurbex;
using hurbex::test::TempDir;

TEST_CASE("Cover crop: a wide picture loses its sides, a tall one its top and bottom") {
    const auto wide = centreCrop(1000, 700, 5.0 / 7.0);
    CHECK(wide.height == 700);
    CHECK(wide.width == 500);
    CHECK(wide.x == 250);
    CHECK(wide.y == 0);
    const auto tall = centreCrop(500, 1400, 5.0 / 7.0);
    CHECK(tall.width == 500);
    CHECK(tall.height == 700);
    CHECK(tall.y == 350);
    CHECK(centreCrop(0, 10, 1.0).width == 0);
}

TEST_CASE("Cover TGA: 18-byte header, rows from the top, pixels in blue-green-red-alpha order") {
    const DecodedImage image{2, 1, {255, 0, 0, 255, 0, 0, 255, 128}};
    const auto bytes = encodeTga(image);
    REQUIRE(bytes.size() == 18 + 8);
    CHECK(bytes[2] == 2);
    CHECK(bytes[12] == 2);
    CHECK(bytes[14] == 1);
    CHECK(bytes[16] == 32);
    CHECK(bytes[17] == 0x28);
    CHECK(bytes[18] == 0);   // first pixel: red -> B 0, G 0, R 255
    CHECK(bytes[20] == 255);
    CHECK(bytes[22] == 255); // second pixel: blue
    CHECK(bytes[25] == 128); // its alpha
}

TEST_CASE("Cover and wallpaper pictures: WIC creates TGA images, a text file is refused") {
    TempDir dir;
    // 4 x 2 BMP, 24 bits, rows from the bottom: the smallest picture WIC reads for sure.
    std::vector<unsigned char> bmp = {'B', 'M', 0, 0, 0, 0, 0, 0, 0, 0, 54, 0, 0, 0, 40, 0, 0, 0, 4, 0, 0, 0, 2, 0, 0, 0,
                                      1, 0, 24, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    for (int i = 0; i < 8; ++i) {
        bmp.insert(bmp.end(), {0, 0, 200}); // red pixels (BMP is blue, green, red)
    }
    const auto size = static_cast<unsigned>(bmp.size());
    bmp[2] = static_cast<unsigned char>(size & 0xFF);
    bmp[3] = static_cast<unsigned char>(size >> 8);
    std::ofstream(dir.path() / "red.bmp", std::ios::binary).write(reinterpret_cast<const char*>(bmp.data()), bmp.size());
    dir.write("notes.txt", "not a picture");

    WicCoverImages covers;
    REQUIRE(covers.makeCover(dir.path() / "red.bmp", dir.path() / "cover.tga"));
    CHECK(std::filesystem::file_size(dir.path() / "cover.tga") == 18 + 400 * 560 * 4);
    WicImageDecoder decoder;
    REQUIRE(decoder.makeWallpaper(dir.path() / "red.bmp", dir.path() / "wallpaper.tga"));
    CHECK(std::filesystem::file_size(dir.path() / "wallpaper.tga") == 18 + 1920 * 1080 * 4);
    std::ifstream wallpaper(dir.path() / "wallpaper.tga", std::ios::binary);
    std::vector<unsigned char> wallpaperHeader(18);
    wallpaper.read(reinterpret_cast<char*>(wallpaperHeader.data()), static_cast<std::streamsize>(wallpaperHeader.size()));
    CHECK(wallpaperHeader[12] == (1920 & 0xFF));
    CHECK(wallpaperHeader[13] == (1920 >> 8));
    CHECK(wallpaperHeader[14] == (1080 & 0xFF));
    CHECK(wallpaperHeader[15] == (1080 >> 8));
    std::ifstream in(dir.path() / "cover.tga", std::ios::binary);
    std::vector<char> head(22);
    in.read(head.data(), 22);
    CHECK(static_cast<unsigned char>(head[20]) > 150); // red channel of the first pixel
    CHECK_FALSE(covers.makeCover(dir.path() / "notes.txt", dir.path() / "bad.tga"));
    CHECK_FALSE(decoder.makeWallpaper(dir.path() / "notes.txt", dir.path() / "bad-wallpaper.tga"));

    // The small pictures of the gallery (Edit the visuals): any size, square corners.
    REQUIRE(WicCoverImages::makeThumbnail(dir.path() / "red.bmp", dir.path() / "thumb.tga", 150, 210));
    CHECK(std::filesystem::file_size(dir.path() / "thumb.tga") == 18 + 150 * 210 * 4);
    CHECK_FALSE(WicCoverImages::makeThumbnail(dir.path() / "notes.txt", dir.path() / "bad-thumb.tga", 150, 210));
    CHECK_FALSE(WicCoverImages::makeThumbnail(dir.path() / "red.bmp", dir.path() / "zero.tga", 0, 210));
    CHECK_FALSE(std::filesystem::exists(dir.path() / "bad-thumb.tga")); // nothing half-written

    // The background behind Home: a JPEG file (WIC reads it back at 1920 x 960).
    REQUIRE(covers.makeBackdrop(dir.path() / "red.bmp", dir.path() / "back.jpg"));
    const auto back = decoder.decodeCropped(dir.path() / "back.jpg", 1920, 960);
    REQUIRE(back.has_value());
    CHECK(back->rgba[0] > 150); // red at the top
    CHECK(back->rgba[(static_cast<std::size_t>(959) * 1920) * 4] < 20); // black at the bottom
    CHECK_FALSE(covers.makeBackdrop(dir.path() / "notes.txt", dir.path() / "bad.jpg"));
    CHECK_FALSE(std::filesystem::exists(dir.path() / "bad.jpg"));
}

TEST_CASE("Home background: the bottom fades smoothly to black, the rest is untouched") {
    DecodedImage image{1, 10, std::vector<std::uint8_t>(10 * 4, 200)};
    fadeBottomToBlack(image, 0.4); // the last 4 rows
    CHECK(image.rgba[5 * 4] == 200);   // above the fade
    CHECK(image.rgba[6 * 4] < 200);    // the fade starts
    CHECK(image.rgba[7 * 4] < image.rgba[6 * 4]);
    CHECK(image.rgba[9 * 4] == 0);     // black at the bottom edge
    CHECK(image.rgba[9 * 4 + 3] == 200); // alpha untouched
}

TEST_CASE("Cover corners: transparent outside the rounded corners, untouched inside") {
    DecodedImage image{100, 140, std::vector<std::uint8_t>(100 * 140 * 4, 255)};
    roundCorners(image, 20.0F);
    const auto alpha = [&](int x, int y) { return image.rgba[(static_cast<std::size_t>(y) * 100 + x) * 4 + 3]; };
    CHECK(alpha(0, 0) == 0);      // the very corner
    CHECK(alpha(99, 139) == 0);
    CHECK(alpha(50, 70) == 255);  // the middle
    CHECK(alpha(20, 0) == 255);   // the top edge after the corner
    CHECK(alpha(10, 10) == 255);  // inside the curve

    TempDir dir;
    DecodedImage square{4, 4, std::vector<std::uint8_t>(64, 255)};
    const auto bytes = encodeTga(square);
    std::ofstream(dir.path() / "c.tga", std::ios::binary).write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    REQUIRE(roundTgaCorners(dir.path() / "c.tga", 3.0F));
    std::ifstream in(dir.path() / "c.tga", std::ios::binary);
    std::vector<char> data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    CHECK(static_cast<unsigned char>(data[18 + 3]) == 0); // first pixel's alpha
    CHECK_FALSE(roundTgaCorners(dir.path() / "missing.tga", 2.0F));
}
