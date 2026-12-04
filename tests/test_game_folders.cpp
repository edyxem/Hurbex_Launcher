// Tests of the games folders list (src/ui/logic/GameFolders.cpp).
#include "hurbex/ui/GameFolders.h"

#include <catch2/catch_test_macros.hpp>

using namespace hurbex;

TEST_CASE("GameFolders: spaces and final slashes are removed, a drive keeps its slash") {
    CHECK(tidyFolder("  D:\\Jeux\\  ") == "D:\\Jeux");
    CHECK(tidyFolder("D:/Jeux//") == "D:/Jeux");
    CHECK(tidyFolder("D:\\") == "D:\\");
    CHECK(tidyFolder("D:") == "D:\\");
    CHECK(tidyFolder("   ").empty());
}

TEST_CASE("GameFolders: the same folder whatever the case and the slashes") {
    CHECK(sameFolder("D:\\Jeux", "d:/jeux/"));
    CHECK(sameFolder("E:\\Jeux libres", "e:\\JEUX LIBRES"));
    CHECK_FALSE(sameFolder("D:\\Jeux", "D:\\Jeux2"));
    CHECK(sameFolder("D:\\Été", "d:\\Été")); // accents are compared as they are
}

TEST_CASE("GameFolders: several folders are added at once, without the ones already there") {
    std::vector<std::string> list{"D:\\Jeux"};
    const int added = addFolders(list, {"d:\\jeux\\", "E:\\Itch", "", "E:\\Itch", "F:\\"});
    CHECK(added == 2);
    REQUIRE(list.size() == 3);
    CHECK(list[0] == "D:\\Jeux");
    CHECK(list[1] == "E:\\Itch");
    CHECK(list[2] == "F:\\");
}

TEST_CASE("GameFolders: one folder per line in the settings") {
    CHECK(readFolders("").empty());
    const auto list = readFolders("D:\\Jeux\r\n\nE:\\Itch\n");
    REQUIRE(list.size() == 2);
    CHECK(list[0] == "D:\\Jeux");
    CHECK(list[1] == "E:\\Itch");
    CHECK(writeFolders(list) == "D:\\Jeux\nE:\\Itch");
    CHECK(writeFolders({}).empty());
}
