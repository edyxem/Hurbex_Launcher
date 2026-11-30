#include "hurbex/ui/Screen.h"

namespace hurbex {

std::string_view screenKey(Screen screen) {
    switch (screen) {
    case Screen::Home: return "home";
    case Screen::Game: return "game";
    case Screen::Stats: return "stats";
    case Screen::Store: return "store";
    case Screen::ActuGeek: return "actu-geek";
    case Screen::Profile: return "profile";
    case Screen::Settings: return "settings";
    case Screen::Platforms: return "platforms";
    case Screen::Welcome: return "welcome";
    }
    return "home";
}

std::optional<Screen> screenFromKey(std::string_view key) {
    for (const Screen s : kAllScreens) {
        if (screenKey(s) == key) {
            return s;
        }
    }
    return std::nullopt;
}

bool showsHeader(Screen screen) {
    return screen == Screen::Home || screen == Screen::Stats || screen == Screen::Store ||
           screen == Screen::ActuGeek;
}

Screen parentScreen(Screen screen) {
    switch (screen) {
    case Screen::Platforms: return Screen::Settings; // opened from the Settings screen
    default: return Screen::Home;
    }
}

Screen adjacentTab(Screen current, int step) {
    const auto positionOf = [](Screen screen) -> std::optional<int> {
        for (std::size_t i = 0; i < kHeaderTabs.size(); ++i) {
            if (kHeaderTabs[i] == screen) {
                return static_cast<int>(i);
            }
        }
        return std::nullopt;
    };
    const int count = static_cast<int>(kHeaderTabs.size());
    const int from = positionOf(current).value_or(positionOf(parentScreen(current)).value_or(0));
    const int to = ((from + step) % count + count) % count;
    return kHeaderTabs[static_cast<std::size_t>(to)];
}

} // namespace hurbex
