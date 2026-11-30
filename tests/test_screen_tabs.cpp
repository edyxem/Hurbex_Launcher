#include "hurbex/ui/Screen.h"

#include <catch2/catch_test_macros.hpp>

using hurbex::adjacentTab;
using hurbex::Screen;

TEST_CASE("Screen tabs: RB and LB go to the next and previous header tab, wrapping around") {
    REQUIRE(adjacentTab(Screen::Home, +1) == Screen::Stats);
    REQUIRE(adjacentTab(Screen::Stats, +1) == Screen::ActuGeek);
    REQUIRE(adjacentTab(Screen::Store, +1) == Screen::Home);
    REQUIRE(adjacentTab(Screen::Home, -1) == Screen::Store);
    REQUIRE(adjacentTab(Screen::ActuGeek, -1) == Screen::Stats);
}

TEST_CASE("Screen tabs: a page outside the tabs counts as Home") {
    REQUIRE(adjacentTab(Screen::Game, +1) == Screen::Stats);
    REQUIRE(adjacentTab(Screen::Settings, -1) == Screen::Store);
    REQUIRE(adjacentTab(Screen::Platforms, +1) == Screen::Stats); // its parent, Settings, is not a tab
    REQUIRE(adjacentTab(Screen::Profile, +1) == Screen::Stats);
}
