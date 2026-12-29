#pragma once
// View-model of the "What's new" window (ui/screens/whatsnew.rml, data model "whatsnew"): what
// this version changes, shown once at the first start after an update. Its second page offers to
// create an account, once, to the players who already used Hurbex (rule: ui/logic AccountOffer.h).
// Which notes, and when: services/update (WhatsNew.h); src/app opens the window.

#include "hurbex/update/WhatsNew.h"

#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Types.h>

#include <functional>
#include <vector>

namespace Rml {
class Context;
}

namespace hurbex {

// One line, as the screen reads it: "section" or "item".
struct WhatsNewLineVM {
    Rml::String kind, text;
};

// The buttons of the second page. "Later" has none: it only closes the window.
struct AccountOfferActions {
    std::function<void()> shown; // the page is on screen: it must not come back
    std::function<void()> email;   // the form "Create an account"
    std::function<void()> discord; // empty = no Discord button
};

class WhatsNewViewModel {
public:
    bool bind(Rml::Context& context);
    // Shows or hides the document (set by src/app).
    void setVisibility(std::function<void(bool)> show) { show_ = std::move(show); }

    // Adds the page that offers an account. Before open().
    void setAccountOffer(AccountOfferActions actions);

    // `version`: this Hurbex ("1.0.3"), the title of the window. Without notes, the window starts
    // on the account page.
    void open(const Rml::String& version, const std::vector<NoteLine>& notes);
    void next(); // from the notes: the account page if there is one, otherwise closes
    void close();

private:
    void showAccountPage();
    Rml::DataModelHandle model_;
    std::function<void(bool)> show_;
    AccountOfferActions offer_;
    bool hasOffer_ = false;
    bool discord_ = false;
    bool open_ = false;
    Rml::String page_ = "notes"; // or "account"
    Rml::String version_;
    std::vector<WhatsNewLineVM> lines_;
};

} // namespace hurbex
