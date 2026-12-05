#pragma once
// View-model of Hurbex's own title bar (ui/screens/windowbar.rml). The window is full screen,
// without the Windows title bar: this bar comes down when the mouse touches the top of the
// screen, with the buttons "minimise", "simple window" and "close". Data model name: "window".
// The actions themselves (Windows side) are given by src/app.

#include <RmlUi/Core/DataModelHandle.h>

#include <functional>

namespace Rml {
class Context;
}

namespace hurbex {

struct WindowBarActions {
    std::function<void()> minimize;
    std::function<void()> windowed; // leave full screen for a simple window
    std::function<void()> close;
};

class WindowBarViewModel {
public:
    explicit WindowBarViewModel(WindowBarActions actions) : actions_(std::move(actions)) {}

    bool bind(Rml::Context& context);

private:
    WindowBarActions actions_;
    Rml::DataModelHandle model_;
};

} // namespace hurbex
