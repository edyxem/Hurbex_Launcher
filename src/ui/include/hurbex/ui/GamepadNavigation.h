#pragma once

#include "hurbex/ui/logic/GamepadFocus.h"

#include <chrono>
#include <functional>
#include <optional>
#include <utility>

namespace Rml {
class Context;
class ElementDocument;
}

namespace hurbex {

struct GamepadButtons {
    bool up = false;
    bool down = false;
    bool left = false;
    bool right = false;
    bool confirm = false;
    bool back = false;
    bool menu = false;
    bool share = false;
    bool options = false;
    bool prevScreen = false;
    bool nextScreen = false;
    bool pageUp = false;
    bool pageDown = false;
    bool scrollUp = false;
    bool scrollDown = false;
    bool search = false;
    bool home = false;
    bool profile = false;

    [[nodiscard]] bool any() const {
        return up || down || left || right || confirm || back || menu || share || options || prevScreen ||
               nextScreen || pageUp || pageDown || scrollUp || scrollDown || search || home || profile;
    }
};

// What the one-press buttons do; given by the app (each may be empty: the button then does nothing).
struct GamepadCommands {
    std::function<void()> menu;          // X: context menu of the selected game
    std::function<void()> notifications; // View / Share
    std::function<void()> settings;      // Menu / Options
    std::function<void()> search;        // Y: command palette
    std::function<void()> prevScreen;    // LB
    std::function<void()> nextScreen;    // RB
    std::function<void()> home;          // L3
    std::function<void()> profile;       // R3
};

class GamepadNavigation final {
public:
    void setCommands(GamepadCommands commands) { commands_ = std::move(commands); }

    [[nodiscard]] bool update(Rml::Context& context, const GamepadButtons& buttons,
                              std::chrono::steady_clock::time_point now, Rml::ElementDocument* header,
                              Rml::ElementDocument* currentScreen, const std::function<void()>& back);

private:
    void moveFocus(Rml::Context& context, FocusDirection direction, Rml::ElementDocument* header,
                   Rml::ElementDocument* currentScreen);
    void activate(Rml::Context& context, Rml::ElementDocument* header, Rml::ElementDocument* currentScreen);
    [[nodiscard]] std::optional<FocusDirection> direction(const GamepadButtons& buttons) const;
    [[nodiscard]] bool runCommands(const GamepadButtons& buttons);
    [[nodiscard]] bool scroll(Rml::Context& context, const GamepadButtons& buttons,
                              std::chrono::steady_clock::time_point now, Rml::ElementDocument* currentScreen);

    GamepadCommands commands_;
    Rml::ElementDocument* lastContentDocument_ = nullptr;
    std::optional<FocusDirection> heldDirection_;
    std::chrono::steady_clock::time_point nextRepeat_{};
    std::optional<int> heldPage_; // -1 page up, +1 page down
    std::chrono::steady_clock::time_point nextPageRepeat_{};
    std::optional<std::chrono::steady_clock::time_point> lastScroll_;
    GamepadButtons previous_;
};

} // namespace hurbex
