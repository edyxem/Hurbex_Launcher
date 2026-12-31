#pragma once
// The keys that work on every screen: Ctrl K, Esc, and the development keys of the debug builds.
// Each screen keeps its own keys in its view-model.

#include "hurbex/ui/HomeViewModel.h"

#include <RmlUi/Core/Input.h>
#include <functional>

namespace Rml {
class Context;
}

namespace hurbex {

class INavigator;
class IStorage;
class LaunchService;
class PaletteViewModel;

// What the shortcuts act on (onKeyDown is a plain function given to the backend: it cannot carry
// anything itself). Filled by WinMain and the parts, emptied before the window closes.
struct ShortcutTargets {
    HomeViewModel* home = nullptr;
    IStorage* storage = nullptr;
    bool showFrameCounter = false;                       // F9 (debug builds)
    PaletteViewModel* palette = nullptr;                 // Ctrl K
    LaunchService* launch = nullptr;                     // F7 (debug): end the running games
    INavigator* navigator = nullptr;                     // Esc on the pages without their own keys
    std::function<void(AnimationLevel)> applyAnimations; // F11 (debug)
    std::function<bool()> closeFriendsPanel; // Esc in the panel of a friend or a group: true if one was open
    bool fromGamepad = false;                // the key is made by a controller's button, not typed
    std::function<void()> keyTyped;          // a key of the keyboard: the hints show the keys again
};
[[nodiscard]] ShortcutTargets& shortcuts();

// Given to the backend. False when the key was used here and must go no further.
bool onKeyDown(Rml::Context* context, Rml::Input::KeyIdentifier key, int modifiers, float dpRatio,
               bool priority);

// A button of a controller, as if its key was pressed and released on the keyboard.
void pressKey(Rml::Context& context, Rml::Input::KeyIdentifier key, int modifiers = 0);

} // namespace hurbex
