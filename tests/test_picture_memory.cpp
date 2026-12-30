// Tests of the pictures given back by Home once it is still (src/ui/logic/PictureMemory.cpp).
#include "hurbex/ui/GameColor.h"
#include "hurbex/ui/PictureMemory.h"

#include <catch2/catch_test_macros.hpp>

using namespace hurbex;
using Files = std::vector<std::string>;

TEST_CASE("Picture memory: only the pictures of games that nothing shows are freed") {
    const Files loaded{"C:/Hurbex/covers/a.tga", "C:/Hurbex/covers/b.tga", "C:/Hurbex/covers/banner-a.tga", "assets/images/logo.tga"};
    const Files used{pictureDecorator("C:\\Hurbex\\covers\\a.tga"), "linear-gradient(160deg, #fff 0%, #000 100%)"};
    const Files expected{"C:/Hurbex/covers/b.tga", "C:/Hurbex/covers/banner-a.tga"};
    CHECK(picturesToFree(loaded, "C:\\Hurbex\\covers", used) == expected);
}

TEST_CASE("Picture memory: a longer name is not mistaken for the one used, nor a folder with a close name") {
    const Files loaded{"C:/covers/a.tga", "C:/covers/a.tga.tga", "C:/covers-old/a.tga"};
    CHECK(picturesToFree(loaded, "C:/covers", {pictureDecorator("C:/covers/a.tga")}) == Files{"C:/covers/a.tga.tga"});
}

TEST_CASE("Picture memory: folder not known, nothing is freed") {
    CHECK(picturesToFree({"C:/covers/a.tga"}, "", {}).empty());
}
