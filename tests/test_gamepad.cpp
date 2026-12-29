// Tests of the controllers without any controller: the button roles (core) and the service that
// turns held buttons into actions, finds the copies (DS4Windows) and tells the low battery.
#include "hurbex/core/Events.h"
#include "hurbex/core/Gamepad.h"
#include "hurbex/gamepad/GamepadService.h"
#include "hurbex/ui/GamepadBadges.h"
#include "hurbex/ui/GamepadFocus.h"
#include "hurbex/ui/InputMode.h"
#include "hurbex/ui/Screen.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <vector>

using namespace hurbex;
using namespace std::chrono_literals;

namespace {

GamepadInfo pad(GamepadId id, GamepadFamily family, const char* name = "Pad") {
    GamepadInfo info;
    info.id = id;
    info.name = name;
    info.family = family;
    return info;
}

// A service with a clock and a "Hurbex in front" switch that the test moves by hand.
struct Fixture {
    EventBus bus;
    GamepadService::SteadyClock::time_point now{1000s};
    bool foreground = true;
    std::vector<GamepadAction> actions;
    int headerChanges = 0;
    std::vector<GamepadInfo> lowBattery;
    GamepadService service{bus, [this] { return foreground; }, [this] { return now; }};

    Fixture() {
        service.setOnAction([this](GamepadAction action) { actions.push_back(action); });
        bus.subscribe<events::ManettesChangees>([this](const auto&) { ++headerChanges; });
        bus.subscribe<events::ManetteBatterieFaible>([this](const auto& e) { lowBattery.push_back(e.gamepad); });
    }

    // One press: held for one reading, then let go 40 ms later.
    void press(GamepadId id, GamepadButton button) {
        service.buttons(id, maskOf(button));
        now += 40ms;
        service.buttons(id, 0);
    }
};

} // namespace

TEST_CASE("Gamepad roles: face buttons by place, Nintendo follows the letters") {
    CHECK(defaultAction(GamepadButton::South, GamepadFamily::Xbox) == GamepadAction::Confirm);
    CHECK(defaultAction(GamepadButton::East, GamepadFamily::PlayStation) == GamepadAction::Back);
    CHECK(defaultAction(GamepadButton::West, GamepadFamily::Generic) == GamepadAction::GameMenu);
    CHECK(defaultAction(GamepadButton::North, GamepadFamily::Xbox) == GamepadAction::Search);
    // Nintendo: A is on the right, B at the bottom, X at the top, Y on the left.
    CHECK(defaultAction(GamepadButton::East, GamepadFamily::Nintendo) == GamepadAction::Confirm);
    CHECK(defaultAction(GamepadButton::South, GamepadFamily::Nintendo) == GamepadAction::Back);
    CHECK(defaultAction(GamepadButton::North, GamepadFamily::Nintendo) == GamepadAction::GameMenu);
    CHECK(defaultAction(GamepadButton::West, GamepadFamily::Nintendo) == GamepadAction::Search);
    // Every other button keeps its role on every family.
    CHECK(defaultAction(GamepadButton::Guide, GamepadFamily::PlayStation) == GamepadAction::ShowHurbex);
    CHECK(defaultAction(GamepadButton::LeftStickUp, GamepadFamily::Nintendo) == GamepadAction::Up);
    CHECK(defaultAction(GamepadButton::DpadRight, GamepadFamily::Xbox) == GamepadAction::Right);
    CHECK(defaultAction(GamepadButton::RightStickDown, GamepadFamily::Xbox) == GamepadAction::ScrollDown);
    CHECK(defaultAction(GamepadButton::Menu, GamepadFamily::Xbox) == GamepadAction::Settings);

    const GamepadActionMask both = actionsOf(maskOf(GamepadButton::DpadUp) | maskOf(GamepadButton::LeftStickUp) |
                                                 maskOf(GamepadButton::South),
                                             GamepadFamily::Xbox);
    CHECK(both == (maskOf(GamepadAction::Up) | maskOf(GamepadAction::Confirm)));
}

TEST_CASE("Gamepad sticks and triggers: thresholds, up is negative, no flicker") {
    GamepadAxes axes;
    CHECK(axisButtons(axes, 0) == 0);

    axes.leftY = -20000; // pushed up
    GamepadButtonMask held = axisButtons(axes, 0);
    CHECK(held == maskOf(GamepadButton::LeftStickUp));

    axes.leftY = -14000; // between the two thresholds: stays pressed...
    held = axisButtons(axes, held);
    CHECK(held == maskOf(GamepadButton::LeftStickUp));
    CHECK(axisButtons(axes, 0) == 0); // ...but is not enough to press it

    axes.leftY = -11000; // under the release threshold
    CHECK(axisButtons(axes, held) == 0);

    axes = {};
    axes.rightY = 30000;
    axes.leftX = 30000;
    axes.rightTrigger = 20000;
    CHECK(axisButtons(axes, 0) == (maskOf(GamepadButton::RightStickDown) | maskOf(GamepadButton::LeftStickRight) |
                                   maskOf(GamepadButton::RightTrigger)));
}

TEST_CASE("Gamepad service: one action per press, held directions repeat") {
    Fixture f;
    f.service.connected(pad(1, GamepadFamily::Xbox));

    f.service.buttons(1, maskOf(GamepadButton::South));
    f.now += 1s;
    f.service.buttons(1, maskOf(GamepadButton::South)); // still held: no second Confirm
    REQUIRE(f.actions == std::vector{GamepadAction::Confirm});
    f.service.buttons(1, 0);

    f.actions.clear();
    f.service.buttons(1, maskOf(GamepadButton::DpadDown));
    f.now += 300ms;
    f.service.buttons(1, maskOf(GamepadButton::DpadDown)); // before the first repeat
    CHECK(f.actions.size() == 1);
    f.now += 30ms; // 330 ms: first repeat
    f.service.buttons(1, maskOf(GamepadButton::DpadDown));
    CHECK(f.actions.size() == 2);
    f.now += 100ms; // not yet the next one (125 ms)
    f.service.buttons(1, maskOf(GamepadButton::DpadDown));
    CHECK(f.actions.size() == 2);
    f.now += 30ms;
    f.service.buttons(1, maskOf(GamepadButton::DpadDown));
    CHECK(f.actions == std::vector(3, GamepadAction::Down));
}

TEST_CASE("Gamepad service: a press on two controllers at once is one action") {
    Fixture f;
    f.service.connected(pad(1, GamepadFamily::PlayStation));
    f.service.connected(pad(2, GamepadFamily::Xbox));
    f.service.buttons(1, maskOf(GamepadButton::South));
    f.now += 10ms;
    f.service.buttons(2, maskOf(GamepadButton::South)); // the same press seen a moment later
    CHECK(f.actions == std::vector{GamepadAction::Confirm});
}

TEST_CASE("Gamepad service: Nintendo confirms with A (right button)") {
    Fixture f;
    f.service.connected(pad(1, GamepadFamily::Nintendo, "Pro Controller"));
    f.press(1, GamepadButton::East);
    f.press(1, GamepadButton::South);
    CHECK(f.actions == std::vector{GamepadAction::Confirm, GamepadAction::Back});
}

TEST_CASE("Gamepad service: another program in front, only the Guide button acts") {
    Fixture f;
    f.service.connected(pad(1, GamepadFamily::PlayStation));
    f.foreground = false;
    f.press(1, GamepadButton::South);
    f.press(1, GamepadButton::DpadUp);
    CHECK(f.actions.empty());
    f.press(1, GamepadButton::Guide);
    CHECK(f.actions == std::vector{GamepadAction::ShowHurbex});

    // A button held while Hurbex comes back in front does not act by itself.
    f.actions.clear();
    f.service.buttons(1, maskOf(GamepadButton::South));
    f.foreground = true;
    f.now += 40ms;
    f.service.buttons(1, maskOf(GamepadButton::South));
    CHECK(f.actions.empty());
}

TEST_CASE("Gamepad service: the Xbox copy made by DS4Windows is hidden") {
    Fixture f;
    f.service.connected(pad(4, GamepadFamily::PlayStation, "PS4 Controller"));
    f.service.connected(pad(5, GamepadFamily::Xbox, "Xbox 360 Controller"));
    REQUIRE(f.service.controllers().size() == 2);

    // Every press shows on both, the copy a few milliseconds later.
    for (const GamepadButton button : {GamepadButton::DpadDown, GamepadButton::South, GamepadButton::East}) {
        f.service.buttons(4, maskOf(button));
        f.now += 5ms;
        f.service.buttons(5, maskOf(button));
        f.now += 40ms;
        f.service.buttons(4, 0);
        f.service.buttons(5, 0);
        f.now += 500ms;
    }
    const auto controllers = f.service.controllers();
    REQUIRE(controllers.size() == 1);
    CHECK(controllers[0].id == 4);
    CHECK(f.service.active() == 4u);
    // Each press acted once only.
    CHECK(f.actions == std::vector{GamepadAction::Down, GamepadAction::Confirm, GamepadAction::Back});
}

TEST_CASE("Gamepad service: two players pressing different buttons are not copies") {
    Fixture f;
    f.service.connected(pad(1, GamepadFamily::PlayStation));
    f.service.connected(pad(2, GamepadFamily::Xbox));
    for (int i = 0; i < 5; ++i) {
        f.press(1, GamepadButton::South);
        f.press(2, GamepadButton::DpadUp);
        f.now += 200ms;
    }
    CHECK(f.service.controllers().size() == 2);
    CHECK(f.service.active() == 2u); // the one used last
}

TEST_CASE("Gamepad service: low battery told once per charge") {
    Fixture f;
    GamepadInfo ps4 = pad(1, GamepadFamily::PlayStation, "PS4 Controller");
    f.service.connected(ps4); // battery not known yet (as a PS4 controller just connected)
    CHECK(f.lowBattery.empty());

    f.service.powerChanged(1, GamepadPower::OnBattery, 25);
    f.service.powerChanged(1, GamepadPower::OnBattery, 12);
    f.service.powerChanged(1, GamepadPower::OnBattery, 8);
    REQUIRE(f.lowBattery.size() == 1);
    CHECK(f.lowBattery[0].batteryPercent == 12);
    CHECK(f.service.controllers()[0].batteryPercent == 8);

    f.service.powerChanged(1, GamepadPower::Charging, 10); // plugged in: told again next time
    f.service.powerChanged(1, GamepadPower::OnBattery, 10);
    CHECK(f.lowBattery.size() == 2);
}

TEST_CASE("Gamepad service: unplugged while held, list and header follow") {
    Fixture f;
    f.service.connected(pad(1, GamepadFamily::Xbox));
    f.service.connected(pad(2, GamepadFamily::Generic));
    const int before = f.headerChanges;
    f.service.buttons(2, maskOf(GamepadButton::DpadLeft));
    f.service.disconnected(2);
    CHECK(f.headerChanges > before);
    REQUIRE(f.service.controllers().size() == 1);
    CHECK_FALSE(f.service.active().has_value());

    f.now += 1s; // the held direction is gone with its controller: no repeat
    f.service.buttons(1, 0);
    CHECK(f.actions == std::vector{GamepadAction::Left});

    f.service.reset(); // Hurbex asleep during a game
    CHECK(f.service.controllers().empty());
}

TEST_CASE("Gamepad LB / RB: header tabs go round, none on full screen pages") {
    CHECK(nextTab(Screen::Home, 1, false) == Screen::Stats);
    CHECK(nextTab(Screen::Stats, 1, false) == Screen::Home);
    CHECK(nextTab(Screen::Home, -1, false) == Screen::Stats);
    CHECK(nextTab(Screen::Stats, -1, false) == Screen::Home);
    CHECK(nextTab(Screen::Stats, 1, true) == Screen::Friends);
    CHECK(nextTab(Screen::Friends, 1, true) == Screen::Home);
    CHECK(nextTab(Screen::Home, -1, true) == Screen::Friends);
    CHECK_FALSE(nextTab(Screen::Settings, 1, false).has_value());
    CHECK_FALSE(nextTab(Screen::Game, -1, false).has_value());
    CHECK_FALSE(nextTab(Screen::Welcome, 1, false).has_value());
}

// Focus moves of GamepadNavigation (from the tests of Lamine10x's fork).
TEST_CASE("Gamepad focus: starts top-left, nearest control in the direction, stays at the edge") {
    const std::array start{FocusRect{80, 20, 20, 20}, FocusRect{10, 20, 20, 20}, FocusRect{10, 80, 20, 20}};
    CHECK(nextFocusTarget(start, std::nullopt, FocusDirection::Right) == 1u);

    const std::array items{FocusRect{10, 10, 20, 20}, FocusRect{60, 12, 20, 20}, FocusRect{35, 90, 20, 20},
                           FocusRect{120, 10, 20, 20}};
    CHECK(nextFocusTarget(items, 0, FocusDirection::Right) == 1u);
    CHECK(nextFocusTarget(items, 0, FocusDirection::Down) == 2u);
    CHECK(nextFocusTarget(items, 1, FocusDirection::Left) == 0u);
    CHECK_FALSE(nextFocusTarget(items, 0, FocusDirection::Up).has_value());
    CHECK_FALSE(nextFocusTarget(std::span<const FocusRect>{}, std::nullopt, FocusDirection::Down).has_value());
}

TEST_CASE("Gamepad badges: battery bar, charging, low, active, at most four") {
    const GamepadBadgeTexts texts{"Charging", "Wired"};
    std::vector<GamepadInfo> pads{
        {.id = 1, .name = "PS4 Controller", .family = GamepadFamily::PlayStation, .power = GamepadPower::OnBattery,
         .batteryPercent = 64, .wireless = true},
        {.id = 2, .name = "Xbox Controller", .family = GamepadFamily::Xbox, .power = GamepadPower::Charging,
         .batteryPercent = 10},
        {.id = 3, .name = "Pro Controller", .family = GamepadFamily::Nintendo, .power = GamepadPower::OnBattery,
         .batteryPercent = 12},
        {.id = 4, .name = "Arcade Stick", .power = GamepadPower::Wired},
        {.id = 5, .name = "Fifth", .power = GamepadPower::Unknown},
    };
    const auto badges = gamepadBadges(pads, GamepadId{2}, texts);
    REQUIRE(badges.size() == kMaxGamepadBadges);
    CHECK(badges[0].level == 64);
    CHECK(badges[0].width == "64%");
    CHECK(badges[0].label == "PS4 Controller \u00b7 64 %");
    CHECK_FALSE(badges[0].active);
    CHECK(badges[1].charging);
    CHECK_FALSE(badges[1].low); // charging: not orange
    CHECK(badges[1].active);
    CHECK(badges[1].label == "Xbox Controller \u00b7 10 % \u00b7 Charging");
    CHECK(badges[2].low);
    CHECK(badges[3].level == -1); // wired: no bar
    CHECK(badges[3].label == "Arcade Stick \u00b7 Wired");
    CHECK(gamepadBadges({}, std::nullopt, texts).empty());
}

TEST_CASE("Input mode: a controller plugged in (at start too) or used shows its buttons; a key brings the keys back") {
    InputMode mode;
    CHECK_FALSE(mode.gamepad());
    CHECK(mode.controllersChanged(1)); // already plugged in when Hurbex starts
    CHECK(mode.gamepad());
    CHECK(mode.keyTyped());
    CHECK_FALSE(mode.gamepad());
    CHECK_FALSE(mode.controllersChanged(1)); // battery news: no change
    CHECK(mode.padUsed());
    CHECK_FALSE(mode.padUsed());
    mode.keyTyped();
    CHECK(mode.controllersChanged(2)); // a second one plugged in
    CHECK(mode.controllersChanged(0)); // all gone
    CHECK_FALSE(mode.gamepad());

    const std::vector<GamepadInfo> pads{{.id = 1, .family = GamepadFamily::Xbox},
                                        {.id = 2, .family = GamepadFamily::PlayStation}};
    CHECK_FALSE(showsPlayStationSymbols(pads, std::nullopt)); // the first one
    CHECK(showsPlayStationSymbols(pads, GamepadId{2}));       // the one used last
    CHECK_FALSE(showsPlayStationSymbols({}, std::nullopt));
}
