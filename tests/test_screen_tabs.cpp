#include "hurbex/ui/Screen.h"

#include <catch2/catch_test_macros.hpp>

using hurbex::nextTab;
using hurbex::Screen;

TEST_CASE("Screen tabs: RB goes through the four header tabs and comes back to Home") {
    Screen screen = Screen::Home;
    for (const Screen expected : {Screen::Stats, Screen::ActuGeek, Screen::Store, Screen::Home}) {
        const auto next = nextTab(screen, +1);
        REQUIRE(next.has_value());
        REQUIRE(*next == expected);
        screen = *next;
    }
}
