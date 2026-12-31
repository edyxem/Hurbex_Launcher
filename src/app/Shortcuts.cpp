#include "Shortcuts.h"

#include "hurbex/core/ports/IStorage.h"
#include "hurbex/launch/LaunchService.h"
#include "hurbex/ui/Navigator.h"
#include "hurbex/ui/PaletteViewModel.h"

#include <RmlUi/Core.h>
#include <string>

namespace hurbex {

ShortcutTargets& shortcuts() {
    static ShortcutTargets targets;
    return targets;
}

bool onKeyDown(Rml::Context* context, Rml::Input::KeyIdentifier key, int modifiers, float /*dpRatio*/,
               bool priority) {
    if (!priority) {
        return true;
    }
    ShortcutTargets& targets = shortcuts();
    // A key typed on the keyboard: the hints show the keys again.
    if (!targets.fromGamepad && targets.keyTyped) {
        targets.keyTyped();
    }
    // Ctrl K, from any screen: command palette (opens, or closes if already open).
    if (key == Rml::Input::KI_K && (modifiers & Rml::Input::KM_CTRL) != 0 && targets.palette != nullptr) {
        if (targets.palette->isOpen()) {
            targets.palette->close();
        } else {
            targets.palette->open();
        }
        return false;
    }
    // Esc on Statistics, Profile and Settings: back to the previous screen, like the game page
    // (which handles its keys itself). Not while the palette is open (Esc closes it) or while
    // the player types in a text box (Esc belongs to the box).
    const Rml::Element* escFrom = context->GetFocusElement();
    const Rml::String document = escFrom != nullptr && escFrom->GetOwnerDocument() != nullptr
                                     ? escFrom->GetOwnerDocument()->GetId()
                                     : Rml::String();
    // Not left to the panel: a text box keeps the key for itself, and the chat has one.
    if (key == Rml::Input::KI_ESCAPE && (document == "friend-doc" || document == "group-doc") &&
        targets.closeFriendsPanel && targets.closeFriendsPanel()) {
        return false;
    }
    // A panel open over the screen closes itself with Esc: the screen stays.
    const bool inPanel = document == "notes-doc" || document == "friend-doc" || document == "group-doc";
    if (key == Rml::Input::KI_ESCAPE && targets.navigator != nullptr && !inPanel &&
        (targets.palette == nullptr || !targets.palette->isOpen())) {
        const Screen screen = targets.navigator->current();
        const Rml::Element* focus = context->GetFocusElement();
        const bool typing =
            focus != nullptr && (focus->GetTagName() == "input" || focus->GetTagName() == "textarea");
        if (!typing && (screen == Screen::Stats || screen == Screen::Friends || screen == Screen::Profile ||
                        screen == Screen::Settings)) {
            targets.navigator->show(parentScreen(screen));
            return false;
        }
    }
#ifndef NDEBUG
    // Development keys only: never in the version given to players.
    if (key == Rml::Input::KI_F8) { // F8 : recharger les styles pendant le développement
        for (int i = 0; i < context->GetNumDocuments(); ++i) {
            context->GetDocument(i)->ReloadStyleSheet();
        }
        return false;
    }
    if (key == Rml::Input::KI_F7 && targets.launch != nullptr) {
        // F7 (debug): pretend the running games ended (demo games never end on their own).
        for (const auto& id : targets.launch->runningGames()) {
            targets.launch->onGameExited(id);
        }
        return false;
    }
    if (key == Rml::Input::KI_F9) { // F9: shows / hides the number of frames drawn (render on demand check)
        targets.showFrameCounter = !targets.showFrameCounter;
        return false;
    }
    // F11 (debug builds only; F10 is a system key on Windows): cycles the "animations" setting Full ->
    // Reduced -> None, saved in the database, until the Settings screen exists (week 7).
    if (key == Rml::Input::KI_F11 && targets.home != nullptr && targets.storage != nullptr) {
        const auto level = nextAnimationLevel(targets.home->animationLevel());
        if (targets.applyAnimations) {
            targets.applyAnimations(level);
        }
        targets.storage->setSetting(std::string(kAnimationSettingKey), toString(level));
        return false;
    }
#endif
    return true;
}

void pressKey(Rml::Context& context, Rml::Input::KeyIdentifier key, int modifiers) {
    // Same order as a key of the keyboard (RmlUi_Backend_Win32_DX11.cpp): global shortcuts first.
    shortcuts().fromGamepad = true;
    if (onKeyDown(&context, key, modifiers, 1.0f, true)) {
        context.ProcessKeyDown(key, modifiers);
        onKeyDown(&context, key, modifiers, 1.0f, false);
    }
    context.ProcessKeyUp(key, modifiers);
    shortcuts().fromGamepad = false;
}

} // namespace hurbex
