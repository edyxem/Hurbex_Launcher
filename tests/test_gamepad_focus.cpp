#include "hurbex/ui/logic/GamepadFocus.h"

#include <catch2/catch_test_macros.hpp>

#include <array>

using namespace hurbex;

TEST_CASE("controller focus starts at the top-left visible control") {
    const std::array items{FocusRect{80, 20, 20, 20}, FocusRect{10, 20, 20, 20}, FocusRect{10, 80, 20, 20}};

    REQUIRE(nextFocusTarget(items, std::nullopt, FocusDirection::Right) == 1);
}

TEST_CASE("controller focus chooses the nearest control in the requested direction") {
    const std::array items{FocusRect{10, 10, 20, 20}, FocusRect{60, 12, 20, 20},
                           FocusRect{35, 90, 20, 20}, FocusRect{120, 10, 20, 20}};

    REQUIRE(nextFocusTarget(items, 0, FocusDirection::Right) == 1);
    REQUIRE(nextFocusTarget(items, 0, FocusDirection::Down) == 2);
}

TEST_CASE("controller focus stays put when no control exists in that direction") {
    const std::array items{FocusRect{10, 10, 20, 20}, FocusRect{60, 10, 20, 20}};

    REQUIRE_FALSE(nextFocusTarget(items, 0, FocusDirection::Up).has_value());
}

TEST_CASE("Sony HID detection only accepts gamepad and joystick usages") {
    REQUIRE(isSonyGamepad(0x054C, 0x01, 0x05));
    REQUIRE(isSonyGamepad(0x054C, 0x01, 0x04));
    REQUIRE_FALSE(isSonyGamepad(0x045E, 0x01, 0x05));
    REQUIRE_FALSE(isSonyGamepad(0x054C, 0x0C, 0x05));
    REQUIRE_FALSE(isSonyGamepad(0x054C, 0x01, 0x06));
}
