// Tests of the part of a picture seen in a box it fills (src/ui/logic/PictureFit.cpp).
#include "hurbex/ui/PictureFit.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace hurbex;
using Catch::Approx;

TEST_CASE("Picture fit: a wide row shows the whole width and the middle of the height") {
    const PictureFit fit = coverFit(160, 90, 800, 80); // enlarged 5 times: 800 x 450, 80 are seen
    CHECK(fit.left == Approx(0));
    CHECK(fit.left + 800 * fit.perPixelX == Approx(1));
    CHECK(fit.top == Approx(185.0 / 450));
    CHECK(fit.top + 80 * fit.perPixelY == Approx(265.0 / 450));
}

TEST_CASE("Picture fit: a narrow box shows the whole height and the middle of the width") {
    const PictureFit fit = coverFit(200, 100, 50, 100);
    CHECK(fit.top == Approx(0));
    CHECK(fit.left == Approx(75.0 / 200));
    CHECK(fit.left + 50 * fit.perPixelX == Approx(125.0 / 200));
}

TEST_CASE("Picture fit: no picture or no room gives nothing, never a division by zero") {
    CHECK(coverFit(0, 0, 100, 100).perPixelX == 0);
    CHECK(coverFit(10, 10, 0, 100).perPixelY == 0);
}
