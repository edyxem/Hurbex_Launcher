#include "hurbex/ui/Screen.h"

namespace hurbex {

std::string_view screenKey(Screen screen) {
    switch (screen) {
    case Screen::Home: return "home";
    case Screen::Game: return "game";
    case Screen::Stats: return "stats";
    case Screen::Friends: return "friends";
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
    return screen == Screen::Home || screen == Screen::Stats || screen == Screen::Friends;
}

std::optional<Screen> nextTab(Screen screen, int step, bool friends) {
    constexpr std::array tabs = {Screen::Home, Screen::Stats, Screen::Friends}; // in the header's order
    const std::size_t shown = friends ? tabs.size() : tabs.size() - 1;
    for (std::size_t i = 0; i < shown; ++i) {
        if (tabs[i] == screen) {
            const auto count = static_cast<int>(shown);
            const int next = ((static_cast<int>(i) + step) % count + count) % count;
            return tabs[static_cast<std::size_t>(next)];
        }
    }
    return std::nullopt;
}

Screen parentScreen(Screen screen) {
    switch (screen) {
    case Screen::Platforms: return Screen::Settings; // opened from the Settings screen
    default: return Screen::Home;
    }
}

} // namespace hurbex
