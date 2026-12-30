// Tests of the profile photos made with WIC (src/adapters/images/WicPhotoImages.cpp).
#include "TempDir.h"
#include "TestImages.h"
#include "hurbex/adapters/WicImageDecoder.h"
#include "hurbex/adapters/WicPhotoImages.h"

#include <catch2/catch_test_macros.hpp>

#include <fstream>
#include <iterator>

using namespace hurbex;
using hurbex::test::TempDir;

namespace {

std::string read(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

} // namespace

TEST_CASE("Photo pictures: a small JPEG, then a disc with transparent corners") {
    TempDir dir;
    test::writeRedBmp(dir.path() / "wide.bmp", 640, 400);
    dir.write("notes.txt", "not a picture");
    WicPhotoImages images;
    REQUIRE(images.makePhoto(dir.path() / "wide.bmp", dir.path() / "me.jpg"));
    const std::string jpeg = read(dir.path() / "me.jpg");
    CHECK(jpeg.starts_with("\xFF\xD8\xFF"));
    CHECK(jpeg.size() <= 40960);
    REQUIRE(images.makeRound(dir.path() / "me.jpg", dir.path() / "me.tga", 96));
    const std::string tga = read(dir.path() / "me.tga");
    REQUIRE(tga.size() == 18 + 96 * 96 * 4);
    const auto alphaAt = [&](int x, int y) { return static_cast<unsigned char>(tga[18 + (static_cast<std::size_t>(y) * 96 + x) * 4 + 3]); };
    CHECK(alphaAt(0, 0) == 0);
    CHECK(alphaAt(95, 95) == 0);
    CHECK(alphaAt(48, 48) == 255);
    CHECK(alphaAt(48, 1) == 255);
    CHECK_FALSE(images.makePhoto(dir.path() / "notes.txt", dir.path() / "no.jpg"));
    CHECK_FALSE(images.makeRound(dir.path() / "notes.txt", dir.path() / "no.tga", 96));
}

TEST_CASE("Photo pictures: a gigantic picture sent by a friend is refused") {
    TempDir dir;
    test::writeRedBmp(dir.path() / "big.bmp", 1025, 40);
    WicPhotoImages images;
    CHECK_FALSE(images.makeRound(dir.path() / "big.bmp", dir.path() / "big.tga", 96));
    CHECK(images.makePhoto(dir.path() / "big.bmp", dir.path() / "mine.jpg")); // the player's own may be any size
}

TEST_CASE("Photo pictures: turned the way the phone was held, and nothing of the first file is kept") {
    TempDir dir;
    // Left half black, right half white; the phone says "turn it by 90 degrees": black at the top.
    DecodedImage image{64, 64, std::vector<std::uint8_t>(64 * 64 * 4, 255)};
    for (std::size_t y = 0; y < 64; ++y) {
        for (std::size_t x = 0; x < 32; ++x) {
            for (std::size_t c = 0; c < 3; ++c) {
                image.rgba[(y * 64 + x) * 4 + c] = 0;
            }
        }
    }
    REQUIRE(writeJpeg(dir.path() / "plain.jpg", image, 0.9F));
    std::string bytes = read(dir.path() / "plain.jpg");
    using namespace std::string_literals;
    const std::string exif = "\xFF\xE1\x00\x22"s "Exif\0\0"s "MM\x00\x2A\x00\x00\x00\x08"s "\x00\x01"s
                             "\x01\x12\x00\x03\x00\x00\x00\x01\x00\x06\x00\x00"s "\x00\x00\x00\x00"s;
    bytes.insert(2, exif);
    std::ofstream(dir.path() / "phone.jpg", std::ios::binary) << bytes;
    WicPhotoImages images;
    REQUIRE(images.makePhoto(dir.path() / "phone.jpg", dir.path() / "me.jpg"));
    CHECK(read(dir.path() / "me.jpg").find("Exif") == std::string::npos);
    WicImageDecoder decoder;
    const auto made = decoder.decodeCropped(dir.path() / "me.jpg", 64, 64);
    REQUIRE(made);
    const auto greyAt = [&](std::size_t x, std::size_t y) { return static_cast<int>(made->rgba[(y * 64 + x) * 4]); };
    CHECK(greyAt(8, 8) < 40);
    CHECK(greyAt(56, 8) < 40);
    CHECK(greyAt(8, 56) > 215);
    CHECK(greyAt(56, 56) > 215);
}
