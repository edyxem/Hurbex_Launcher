#include "WelcomePart.h"

#include "OnlineServices.h"
#include "PhotosPart.h"
#include "ProfilePart.h"
#include "SettingsPart.h"

#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/Elements/ElementFormControlInput.h>

namespace hurbex {

WelcomePart::WelcomePart(const Shell& shell, OnlineServices& online, PhotosPart& photos, ProfilePart& profile,
                         SettingsPart& settings)
    : page(*shell.app.storage, shell.screens, shell.translator, settings.actions), shell_(shell),
      settings_(settings), account_(shell.translator, online.accountActions) {
    const AccountActions& actions = online.accountActions;
    // The demo shows the choice too, to look at it: no server answers there.
    if (actions.offered && (shell.options.mode == LibraryMode::Demo || !online.config.baseUrl.empty())) {
        page.offerAccount([&actions] { return actions.email && !actions.email().empty(); },
                          [this] { return account_.settled(); });
    }
    page.bind(shell.context);
    account_.bind(shell.context, "welcome");
    photos.mine.bind(shell.context, "welcome");
    // The keyboard leaves the box just used, now hidden: Enter continues, Esc goes back.
    const auto leaveBox = [&screens = shell.screens] { screens.focusCurrent(); };
    account_.setOnSignedIn(leaveBox);
    settings.account.setOnNamed(leaveBox);
    account_.setOnNameAsked([this] { focusName(Screen::Welcome); });
    page.setOnAccountShown([this] { focusName(Screen::Welcome); });
    settings.account.setOnNameAsked([this] { focusName(Screen::Settings); });
    account_.setOnNamed([this, leaveBox] {
        leaveBox();
        page.accountDone();
    });
#ifdef HURBEX_WITH_SOCIAL
    if (online.onlineFriends != nullptr) {
        online.onlineFriends->onChanged([this] { // the Hurbex name came, or the connection
            account_.refreshIdentity();
            settings_.account.refreshIdentity();
        });
    }
#endif
    shell.screens.add(Screen::Welcome, shell.load("welcome.rml"));
    page.setOnName([&profile] { profile.showInitials(profile.page.initials()); });
    shell.screens.onScreenChanged([this](Screen s) {
        if (s == Screen::Welcome) {
            account_.refresh();
            page.start();
        }
    });
}

// Only when the box is on screen: Enter in a box nobody sees would choose a name.
void WelcomePart::focusName(Screen screen) {
    shell_.homeView.later(0.05F, [this, screen] { // once it is filled
        const bool shown = shell_.screens.current() == screen &&
                           (screen == Screen::Welcome ? page.accountShown() && account_.nameAsked()
                                                      : settings_.account.nameAsked());
        Rml::ElementDocument* document = shown ? shell_.screens.document(screen) : nullptr;
        Rml::Element* box = document != nullptr ? document->GetElementById("wanted-name") : nullptr;
        if (auto* input = rmlui_dynamic_cast<Rml::ElementFormControlInput*>(box)) {
            input->Focus();
            const auto end = static_cast<int>(input->GetValue().size());
            input->SetSelectionRange(end, end);
        }
    });
}

} // namespace hurbex
