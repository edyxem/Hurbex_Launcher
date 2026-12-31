#include "WindowBarPart.h"

#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi_Backend.h>

namespace hurbex {

WindowBarPart::WindowBarPart(const Shell& shell) : model_(windowActions(shell)) {
    model_.bind(shell.context);
    Rml::ElementDocument* windowBarDoc = shell.load("windowbar.rml");
    const auto showWindowBar = [windowBarDoc](bool fullScreen) {
        if (windowBarDoc == nullptr) {
            return;
        }
        if (fullScreen) {
            windowBarDoc->Show(Rml::ModalFlag::None, Rml::FocusFlag::None);
        } else {
            windowBarDoc->Hide(); // the Windows title bar is back
        }
    };
    showWindowBar(Backend::IsFullScreen());
    // Each change of mode (the bar's button, or "maximize" of the simple window): the bar,
    // and the choice kept for the next start. Applied after the Windows message is handled.
    Backend::SetOnFullScreenChanged(
        [&dispatcher = shell.dispatcher, &app = shell.app, showWindowBar](bool fullScreen) {
            dispatcher.post([&app, showWindowBar, fullScreen] {
                showWindowBar(fullScreen);
                app.storage->setSetting(std::string(kFullScreenKey), fullScreen ? "1" : "0");
            });
        });
}

void WindowBarPart::detach() {
    Backend::SetOnFullScreenChanged({});
}

// They run after the click is handled (dispatcher), never while RmlUi is still busy with it; the
// mouse "leaves" first, so the bar is not still down when the window comes back.
WindowBarActions WindowBarPart::windowActions(const Shell& shell) {
    UiDispatcher& dispatcher = shell.dispatcher;
    Rml::Context* context = &shell.context;
    return {
        .minimize =
            [&dispatcher, context] {
                dispatcher.post([context] {
                    context->ProcessMouseLeave();
                    Backend::Minimize();
                });
            },
        .windowed =
            [&dispatcher, context] {
                dispatcher.post([context] {
                    context->ProcessMouseLeave();
                    Backend::SetFullScreen(false);
                });
            },
        .close = [&dispatcher] { dispatcher.post([] { Backend::Close(); }); },
    };
}

} // namespace hurbex
