#include "hurbex/ui/SettingValues.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using namespace hurbex::settings;
using namespace hurbex::core;

TEST_CASE("gamepad bindings: empty text falls back to the default Xbox mapping") {
    const auto bindings = readGamepadBindings(std::nullopt);
    REQUIRE(bindings == defaultGamepadBindings());

    const auto bindingsEmpty = readGamepadBindings(std::string{});
    REQUIRE(bindingsEmpty == defaultGamepadBindings());
}

TEST_CASE("gamepad bindings: invalid text falls back to the default mapping") {
    const auto bindings = readGamepadBindings(std::string{"garbage"});
    REQUIRE(bindings == defaultGamepadBindings());

    const auto bindingsBad = readGamepadBindings(std::string{"up:button,0"});
    REQUIRE(bindingsBad == defaultGamepadBindings());
}

TEST_CASE("gamepad bindings: parse a valid custom mapping") {
    const std::string serialized{
        "up:dpad,0,1,0;"
        "down:dpad,1,1,0;"
        "confirm:button,1,1,0;"   // B instead of A
        "back:button,0,1,0;"      // A instead of B
        "menu:axis,2,1,8000;"     // right stick X as menu
    };
    const auto bindings = readGamepadBindings(serialized);
    REQUIRE(bindings.size() == 5);

    REQUIRE(bindings[0].action == GamepadAction::Up);
    REQUIRE(bindings[0].code.type == GamepadInputCode::Type::Dpad);
    REQUIRE(bindings[0].code.index == 0);

    REQUIRE(bindings[1].action == GamepadAction::Down);
    REQUIRE(bindings[1].code.type == GamepadInputCode::Type::Dpad);
    REQUIRE(bindings[1].code.index == 1);

    REQUIRE(bindings[2].action == GamepadAction::Confirm);
    REQUIRE(bindings[2].code.type == GamepadInputCode::Type::Button);
    REQUIRE(bindings[2].code.index == 1);

    REQUIRE(bindings[3].action == GamepadAction::Back);
    REQUIRE(bindings[3].code.type == GamepadInputCode::Type::Button);
    REQUIRE(bindings[3].code.index == 0);

    REQUIRE(bindings[4].action == GamepadAction::Menu);
    REQUIRE(bindings[4].code.type == GamepadInputCode::Type::Axis);
    REQUIRE(bindings[4].code.index == 2);
    REQUIRE(bindings[4].code.direction == 1);
    REQUIRE(bindings[4].code.threshold == 8000);
}

TEST_CASE("gamepad bindings: write then read round-trip") {
    const auto original = defaultGamepadBindings();
    const std::string serialized = writeGamepadBindings(original);
    REQUIRE_FALSE(serialized.empty());

    const auto roundTrip = readGamepadBindings(serialized);
    REQUIRE(roundTrip == original);
}

TEST_CASE("gamepad bindings: every action survives a write then read") {
    std::vector<GamepadBinding> all;
    for (int i = 0; i < static_cast<int>(GamepadAction::Count); ++i) {
        all.push_back({static_cast<GamepadAction>(i), {GamepadInputCode::Type::Button, static_cast<std::uint16_t>(i), 1, 0}});
    }
    REQUIRE(readGamepadBindings(writeGamepadBindings(all)) == all);
}

TEST_CASE("gamepad bindings: the default mapping gives a role to every Xbox button and the left stick") {
    const auto bindings = defaultGamepadBindings();
    const auto has = [&](GamepadAction action, GamepadInputCode::Type type, std::uint16_t index, int direction) {
        for (const auto& b : bindings) {
            if (b.action == action && b.code.type == type && b.code.index == index &&
                (type != GamepadInputCode::Type::Axis || b.code.direction == direction)) {
                return true;
            }
        }
        return false;
    };
    using T = GamepadInputCode::Type;
    for (const int button : {0, 1, 2, 3, 4, 5, 6, 7, 9, 10}) {
        bool bound = false;
        for (const auto& b : bindings) {
            bound = bound || (b.code.type == T::Button && b.code.index == button);
        }
        INFO("button " << button);
        REQUIRE(bound);
    }
    REQUIRE(has(GamepadAction::Up, T::Axis, 1, 1));
    REQUIRE(has(GamepadAction::Down, T::Axis, 1, -1));
    REQUIRE(has(GamepadAction::Left, T::Axis, 0, -1));
    REQUIRE(has(GamepadAction::Right, T::Axis, 0, 1));
    REQUIRE(has(GamepadAction::Menu, T::Button, 2, 1));   // X
    REQUIRE(has(GamepadAction::Search, T::Button, 3, 1)); // Y
    REQUIRE(has(GamepadAction::PageUp, T::Axis, 4, 1));   // LT
    REQUIRE(has(GamepadAction::PageDown, T::Axis, 5, 1)); // RT
}

TEST_CASE("gamepad bindings: write custom mapping round-trip") {
    std::vector<GamepadBinding> custom{
        {GamepadAction::Up, {GamepadInputCode::Type::Axis, 1, -1, 6000}},
        {GamepadAction::Confirm, {GamepadInputCode::Type::Button, 2, 1, 0}},
    };
    const std::string serialized = writeGamepadBindings(custom);
    const auto roundTrip = readGamepadBindings(serialized);
    REQUIRE(roundTrip == custom);
}
