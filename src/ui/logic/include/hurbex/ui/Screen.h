#pragma once
// The screens of Hurbex and their short names (used by the header's data bindings,
// e.g. data-class-active="screen == 'stats'"). Pure logic: tested without RmlUi.

#include <array>
#include <optional>
#include <string_view>

namespace hurbex {

enum class Screen { Home, Game, Stats, Store, ActuGeek, Profile, Settings, Platforms, Welcome };

inline constexpr std::array kAllScreens = {Screen::Home, Screen::Game, Screen::Stats, Screen::Store,
                                           Screen::ActuGeek, Screen::Profile, Screen::Settings, Screen::Platforms,
                                           Screen::Welcome};

[[nodiscard]] std::string_view screenKey(Screen screen);
[[nodiscard]] std::optional<Screen> screenFromKey(std::string_view key);

// The screen the "Back" action and Esc go to (the game page goes back home, etc.).
[[nodiscard]] Screen parentScreen(Screen screen);

// Does this screen show the header (logo, tabs, search)? Home, Stats, Store and Actu Geek use it;
// the other pages are full screen with a "Back" pill at the top left.
[[nodiscard]] bool showsHeader(Screen screen);

// The header tabs, in the order they are shown (header.rml).
inline constexpr std::array kHeaderTabs = {Screen::Home, Screen::Stats, Screen::ActuGeek, Screen::Store};

// The tab `step` places away from `current` (LB = -1, RB = +1), wrapping around. A page outside
// the tabs counts as its parent's tab (the game page is Home's); a parent outside the tabs as Home.
[[nodiscard]] Screen adjacentTab(Screen current, int step);

} // namespace hurbex
