// The two file readers shared by all the modules: a whole file (ReadFile.h) and the TGA pictures
// Hurbex makes for itself (TgaPicture.h).
#include "TempDir.h"
#include "hurbex/core/ReadFile.h"
#include "hurbex/core/TgaPicture.h"

#include <catch2/catch_test_macros.hpp>

using namespace hurbex;

TEST_CASE("Read file: every byte as it is, nothing for a missing file") {
    const test::TempDir dir;
    const std::string bytes("a\r\nb\0c\x1a z", 9);
    dir.write("file.bin", bytes);
    dir.write("empty.txt", "");
    CHECK(readFile(dir.path() / "file.bin") == bytes);
    CHECK(readFile(dir.path() / "empty.txt") == std::string());
    CHECK_FALSE(readFile(dir.path() / "missing.txt").has_value());
    CHECK_FALSE(readFile(dir.path()).has_value()); // a folder is not a file
}

TEST_CASE("TGA: what is written is read back the same") {
    const test::TempDir dir;
    const TgaPicture picture{.width = 1, .height = 2, .bgra = {1, 2, 3, 4, 5, 6, 7, 8}};
    REQUIRE(writeTga(dir.path() / "a.tga", picture));
    const auto back = readTga(dir.path() / "a.tga");
    REQUIRE(back.has_value());
    CHECK(back->width == 1);
    CHECK(back->height == 2);
    CHECK(back->fromTop());
    CHECK(back->bgra == picture.bgra);
    CHECK(rowsFromTop(*back).bgra == picture.bgra); // already from the top: untouched
}

TEST_CASE("TGA: a picture stored from the bottom is turned the right way up") {
    const test::TempDir dir;
    const TgaPicture picture{.width = 1, .height = 3, .layout = 0x08, .bgra = {1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3}};
    REQUIRE(writeTga(dir.path() / "a.tga", picture));
    const auto back = readTga(dir.path() / "a.tga");
    REQUIRE(back.has_value());
    CHECK_FALSE(back->fromTop());
    const auto turned = rowsFromTop(*back);
    CHECK(turned.fromTop());
    CHECK(turned.bgra == std::vector<std::uint8_t>{3, 3, 3, 3, 2, 2, 2, 2, 1, 1, 1, 1});
}

TEST_CASE("TGA: a missing, cut or foreign file gives nothing") {
    const test::TempDir dir;
    CHECK_FALSE(readTga(dir.path() / "missing.tga").has_value());
    const auto header = tgaHeader(100, 100);
    const std::string start(reinterpret_cast<const char*>(header.data()), header.size());
    dir.write("cut.tga", start + "only a few pixels");
    CHECK_FALSE(readTga(dir.path() / "cut.tga").has_value());
    dir.write("tiny.tga", "TGA");
    CHECK_FALSE(readTga(dir.path() / "tiny.tga").has_value());
    std::string compressed = start;
    compressed[2] = 10;
    dir.write("compressed.tga", compressed + std::string(40000, 'x'));
    CHECK_FALSE(readTga(dir.path() / "compressed.tga").has_value());
}
