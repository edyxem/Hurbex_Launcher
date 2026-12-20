#pragma once
// The controller on the screens without arrow keys of their own: moves the focus from control to
// control (GamepadFocus.h), presses the focused one, scrolls the page. The controls are what can
// be clicked (data-event-click), and the text boxes. Only the controls of the window in front
// count: an open dialog, else the screen and the header.
// From the work of Lamine10x in his fork of Hurbex.

#include "hurbex/ui/GamepadFocus.h"

#include <RmlUi/Core/ObserverPtr.h>

namespace Rml {
class Context;
class Element;
class ElementDocument;
}

namespace hurbex {

class GamepadNavigation final {
public:
    // Focus on the nearest control in that direction, among the controls of `scope` when given
    // (the game menu, Home's toolbar). False when there is none in that direction.
    bool move(Rml::Context& context, FocusDirection direction, Rml::ElementDocument* header,
              Rml::ElementDocument* screen, Rml::Element* scope = nullptr);
    // Puts the focus on this control, shown as chosen.
    void choose(Rml::Element& element);
    // Presses the first control of `scope` (top-left): Cross in the game menu with nothing chosen.
    static bool pressFirst(Rml::Element& scope);
    // LB / RB on a screen with tabs (a container with the class "pad-tabs"; the shown tab has the
    // class "active"): the previous or next tab. False when the screen has none.
    static bool cycleTabs(Rml::ElementDocument* screen, int step);
    // Is `element` inside `container` (or the container itself)?
    [[nodiscard]] static bool inside(const Rml::Element* element, const Rml::Element* container);
    // Presses the focused control. False when none is focused (the caller sends Enter instead).
    [[nodiscard]] bool press(Rml::Context& context);
    // Scrolls the box around the focus, else the biggest one of the screen: `pixels` (smooth
    // scrolling, right stick) or `pages` (85 % of its height each, LT / RT). False if nothing scrolls.
    bool scroll(Rml::Context& context, Rml::ElementDocument* screen, float pixels, int pages);
    // Is a dialog open in front of the screen (it alone takes the controller then)?
    [[nodiscard]] static bool dialogOpen(Rml::Context& context);
    // Keyboard or controller hints on every screen (InputMode.h): the classes "pad" and "ps" on
    // the body of each document; base.rcss shows .key-only or .pad-only, and the PlayStation
    // symbols or the letters inside .pad-btn.
    static void showButtons(Rml::Context& context, bool gamepad, bool playstation);

private:
    Rml::ElementDocument* lastDocument_ = nullptr; // the document the focus was in (not the header)
    // The one control with the class "pad-focus" (the white ring, base.rcss). RmlUi's own
    // :focus-visible was left on the boxes around the focus too, drawing frames everywhere.
    // An observer pointer becomes empty when the element is destroyed (list redrawn).
    Rml::ObserverPtr<Rml::Element> ringed_;
};

} // namespace hurbex
