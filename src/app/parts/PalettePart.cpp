#include "PalettePart.h"

#include "CoversPart.h"

#include <RmlUi/Core/ElementDocument.h>

namespace hurbex {

PalettePart::PalettePart(const Shell& shell, const CoversPart& covers, bool friendsOffered)
    : model(*shell.app.library, *shell.app.launch, *shell.app.sessions, shell.gameSettings, shell.screens,
            shell.translator) {
    model.setCoverLookup(covers.coverOf);
    model.setFriendsOffered(friendsOffered);
    model.bind(shell.context);
    if (Rml::ElementDocument* document = shell.load("palette.rml")) {
        const auto show = shell.screens.dialog(document, Motion::Entrance::Pop);
        model.setVisibility([&sounds = shell.sounds, show, document](bool visible) {
            sounds.play(visible ? "ui/open.ogg" : "ui/close.ogg");
            show(visible);
            if (Rml::Element* input = visible ? document->GetElementById("palette-input") : nullptr) {
                input->Focus();
            }
        });
    }
    shell.nav.setPaletteOpener([this] { model.open(); });
}

} // namespace hurbex
