#include "hurbex/ui/HomeLayout.h"

#include <catch2/catch_test_macros.hpp>

using namespace hurbex;

TEST_CASE("Home layout: V goes carousel, grid, row, then back to the carousel") {
    REQUIRE(nextHomeLayout(HomeLayout::Carousel) == HomeLayout::Grid);
    REQUIRE(nextHomeLayout(HomeLayout::Grid) == HomeLayout::Row);
    REQUIRE(nextHomeLayout(HomeLayout::Row) == HomeLayout::Carousel);
}

TEST_CASE("Home layout: each layout has a key the screen uses, and back") {
    for (const auto layout : {HomeLayout::Carousel, HomeLayout::Grid, HomeLayout::Row}) {
        REQUIRE(homeLayoutFromKey(homeLayoutKey(layout)) == layout);
    }
    REQUIRE(homeLayoutKey(HomeLayout::Row) == "row");
    REQUIRE_FALSE(homeLayoutFromKey("list").has_value());
}

TEST_CASE("Home layout: the Row background is the banner, else the cover, else nothing") {
    REQUIRE(backdropPicture("C:/b/banner.png", "C:/c/cover.png") == "C:/b/banner.png");
    REQUIRE(backdropPicture("", "C:/c/cover.png") == "C:/c/cover.png");
    REQUIRE(backdropPicture("", "").empty());
}
