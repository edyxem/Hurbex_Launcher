// Tests of the "interface size" setting (src/ui/logic/InterfaceSize.cpp).
#include "hurbex/ui/InterfaceSize.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace hurbex;
using Catch::Approx;

TEST_CASE("Interface size: stored as text, Auto when unknown") {
    CHECK(parseInterfaceSize("normal") == InterfaceSize::Normal);
    CHECK(parseInterfaceSize("large") == InterfaceSize::Large);
    CHECK(parseInterfaceSize("larger") == InterfaceSize::Larger);
    CHECK(parseInterfaceSize("") == InterfaceSize::Auto);
    CHECK(parseInterfaceSize("huge") == InterfaceSize::Auto);
    for (const auto size : {InterfaceSize::Auto, InterfaceSize::Normal, InterfaceSize::Large, InterfaceSize::Larger}) {
        CHECK(parseInterfaceSize(toString(size)) == size);
    }
}

TEST_CASE("Interface size: Auto grows with the window, up to 125 %") {
    CHECK(interfaceScale(InterfaceSize::Auto, 1280, 800) == Approx(1.0F));
    // 2560 x 1440 at 150 % (QHD laptop), maximized: about 1707 x 930 dp.
    CHECK(interfaceScale(InterfaceSize::Auto, 1707, 930) == Approx(930.0F / 800.0F));
    // A very big window: never more than 125 %.
    CHECK(interfaceScale(InterfaceSize::Auto, 2560, 1400) == Approx(1.25F));
    // Smaller than the mockup: never smaller than Windows' own scale.
    CHECK(interfaceScale(InterfaceSize::Auto, 1180, 700) == Approx(1.0F));
}

TEST_CASE("Interface size: a fixed choice, reduced when the screens would not fit") {
    CHECK(interfaceScale(InterfaceSize::Normal, 2560, 1400) == Approx(1.0F));
    CHECK(interfaceScale(InterfaceSize::Large, 2560, 1400) == Approx(1.15F));
    CHECK(interfaceScale(InterfaceSize::Larger, 2560, 1400) == Approx(1.30F));
    // 1920 x 1080 at 125 % (FHD laptop), maximized: about 1536 x 820 dp. 130 % would leave
    // 1182 x 631 dp, less than the 700 dp the screens need: reduced to what fits.
    CHECK(interfaceScale(InterfaceSize::Larger, 1536, 820) == Approx(820.0F / 700.0F));
    CHECK(interfaceScale(InterfaceSize::Large, 1536, 820) == Approx(1.15F));
    CHECK(interfaceScale(InterfaceSize::Large, 0, 0) == Approx(1.0F));
}

TEST_CASE("Interface size: a small screen with a big Windows scale shows the whole interface") {
    // 1920 x 1080 at 200 %: 960 x 540 dp.
    CHECK(interfaceScale(InterfaceSize::Auto, 960, 540) == Approx(540.0F / 700.0F));
    CHECK(interfaceScale(InterfaceSize::Normal, 960, 540) == Approx(540.0F / 700.0F));
    CHECK(interfaceScale(InterfaceSize::Normal, 1180, 700) == Approx(1.0F));
}

TEST_CASE("Interface size: minimised, nothing is drawn smaller") {
    // Windows gives 0 x 0, the backend 1 x 1.
    CHECK(interfaceScale(InterfaceSize::Auto, 1, 1) == Approx(1.0F));
    CHECK(interfaceScale(InterfaceSize::Larger, 0.5F, 0.5F) == Approx(1.0F));
    // The smallest real case: 1366 x 768 at 300 %.
    CHECK(interfaceScale(InterfaceSize::Auto, 455, 240) == Approx(240.0F / 700.0F));
}
