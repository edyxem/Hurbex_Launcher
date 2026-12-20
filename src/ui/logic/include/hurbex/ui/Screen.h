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

// LB / RB on a controller: the header tab before (step -1) or after (+1) this screen, going
// round. None on the pages without the header.
[[nodiscard]] std::optional<Screen> nextTab(Screen screen, int step);

} // namespace hurbex
