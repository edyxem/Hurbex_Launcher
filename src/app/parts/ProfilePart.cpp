#include "ProfilePart.h"

#include "CoversPart.h"
#include "PhotosPart.h"
#include "hurbex/adapters/ShareCardRenderer.h"

#include <utility>

namespace hurbex {
namespace {

ShareCardRenderer& shareCards() {
    static ShareCardRenderer renderer;
    return renderer;
}

} // namespace

ProfilePart::ProfilePart(const Shell& shell, CoversPart& part, PhotosPart& photos)
    : page(*shell.app.storage, *shell.app.library, shell.screens, shell.translator), shell_(shell),
      photos_(photos) {
    CoverService& covers = part.covers;
    page.bind(shell.context);
    photos.mine.bind(shell.context, "profile");
    page.setPhotoLookup([&photos] { return photos.photos.mine(); });
    shell.screens.add(Screen::Profile, shell.load("profile.rml"));
    page.setOnInitials([this](const Rml::String& initials) { showInitials(initials); });
    page.setCoverLookup(part.coverOf);
    page.setTintLookup(part.tintOf);
    page.setBannerLookup([&covers](const GameId& id) { return pathText(covers.banner(id)); });
    page.setCoverFileLookup(
        [&covers](const GameId& id) { return covers.cover(id).value_or(std::filesystem::path()); });
    // Share card: drawn with Hurbex's fonts; saved on a worker thread, copied on this thread.
    page.setFontsFolder(shell.exeDir / "assets" / "fonts");
    page.setShare(
        [&shell](const ShareCard& card, std::function<void(bool, bool)> done) {
            shell.afterClick([&shell, card, done](FilePicker& picker) {
                const auto file =
                    picker.pickSaveFile(FileKind::Png, shell.translator.tr("profile.share_file"));
                if (!file) {
                    done(false, false);
                    return;
                }
                shell.background.ask<bool>([card, file] { return shareCards().savePng(card, *file); },
                                           [done](bool ok) { done(true, ok); });
            });
        },
        [](const ShareCard& card) { return shareCards().copyToClipboard(card); });
    showInitials(page.initials());
    shell.screens.onScreenChanged([this](Screen s) {
        if (s == Screen::Profile) {
            page.refresh();
        }
    });
}

void ProfilePart::showInitials(const Rml::String& initials) {
    shell_.nav.setProfileInitials(initials);
    photos_.mine.setInitials(initials);
}

} // namespace hurbex
