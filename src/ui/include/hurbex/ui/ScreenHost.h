#pragma once
// The View part of navigation: every screen is its own RML document, loaded once at
// start-up; ScreenHost shows one, hides the others, and keeps the header document on top.
// It gives the keyboard focus to the visible screen (so its shortcuts work).

#include "hurbex/ui/Motion.h"
#include "hurbex/ui/Navigator.h"

#include <array>
#include <functional>
#include <vector>

namespace Rml {
class ElementDocument;
}

namespace hurbex {

class ScreenHost final : public INavigator {
public:
    explicit ScreenHost(Rml::ElementDocument* header);

    // The header document is loaded after its view-model is bound, hence this setter.
    void setHeader(Rml::ElementDocument* header) { header_ = header; }
    [[nodiscard]] Rml::ElementDocument* header() const { return header_; }
    // Registers the document of a screen (hidden until shown).
    void add(Screen screen, Rml::ElementDocument* document);
    // Called before the game page is shown, to load the game.
    void setGameOpener(std::function<void(const GameId&)> opener) { gameOpener_ = std::move(opener); }
    // Entrance of a screen that appears (fade and rise); optional.
    void setMotion(Motion* motion) { motion_ = motion; }

    void show(Screen screen) override;
    [[nodiscard]] Screen current() const override { return current_; }
    void openGame(const GameId& id) override;
    void onScreenChanged(std::function<void(Screen)> listener) override;

    [[nodiscard]] Rml::ElementDocument* document(Screen screen) const;
    // The keyboard goes back to the screen on display (a dialog or a panel over it was closed).
    void focusCurrent() const;

    enum class Over { Modal, Beside }; // Modal: nothing below can be used while it is open
    // Shows (true) or hides (false) a dialog or a panel above the screens. Hidden until then; a
    // document that could not be loaded (null) is never shown.
    [[nodiscard]] std::function<void(bool)> dialog(Rml::ElementDocument* document, Motion::Entrance entrance,
                                                   Over over = Over::Modal);

private:
    Rml::ElementDocument* header_;
    std::array<Rml::ElementDocument*, kAllScreens.size()> documents_{};
    Screen current_ = Screen::Home;
    std::function<void(const GameId&)> gameOpener_;
    std::vector<std::function<void(Screen)>> listeners_;
    Motion* motion_ = nullptr;
};

} // namespace hurbex
