#include "hurbex/ui/GameKeys.h"

namespace hurbex {

GameKeyAction gameKeyAction(std::string_view targetTag, PageKey key) {
    if (targetTag == "input" || targetTag == "textarea" || targetTag == "select") {
        return GameKeyAction::None; // the key belongs to the box
    }
    if (key == PageKey::Escape) {
        return GameKeyAction::Back;
    }
    // Enter on a button presses that button: it must not start the game as well.
    return key == PageKey::Enter && targetTag == "body" ? GameKeyAction::Play : GameKeyAction::None;
}

} // namespace hurbex
