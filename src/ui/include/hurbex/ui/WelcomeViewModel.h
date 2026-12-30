#pragma once
// View-model of the welcome screen (ui/screens/welcome.rml, data model "welcome"): the first
// launch.
// Steps: intro -> account, or later and then only a name -> platforms and games folder ->
// animations and sounds -> library.
// Shown at start-up until "welcome.done" is set; Settings can show it again.

#include "hurbex/core/ports/IStorage.h"
#include "hurbex/ui/Navigator.h"
#include "hurbex/ui/SettingsViewModel.h"
#include "hurbex/ui/Translator.h"

#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Types.h>

#include <functional>
#include <vector>

namespace Rml {
class Context;
}

namespace hurbex {

// A games folder chosen on step 3 (its own type: RmlUi registers each type once per window).
struct WelcomeFolderVM {
    Rml::String path;
};

class WelcomeViewModel {
public:
    WelcomeViewModel(IStorage& storage, INavigator& navigator, const Translator& tr, SettingsActions actions);

    bool bind(Rml::Context& context);
    void start(); // step 1, reads the current values
    // Step 2 offers an account (its form and its Hurbex name are AccountViewModel); "Later" asks for
    // the name of the local profile, as without accounts.
    // `signedIn`: is the player signed in now? `settled`: and nothing more is asked about the account?
    void offerAccount(std::function<bool()> signedIn, std::function<bool()> settled) {
        signedIn_ = std::move(signedIn);
        settled_ = std::move(settled);
        accountOffered_ = true;
    }
    // Is the account on screen now (step 2, "Later" not chosen)? And called when it comes there.
    [[nodiscard]] bool accountShown() const { return step_ == 2 && accountOffered_ && !accountLater_; }
    void setOnAccountShown(std::function<void()> shown) { onAccountShown_ = std::move(shown); }
    // From step 2 to step 3: the Hurbex name was just chosen.
    void accountDone();
    // Called when the name is saved (the header's initials).
    void setOnName(std::function<void()> onName) { onName_ = std::move(onName); }

    [[nodiscard]] static bool shouldShow(IStorage& storage);

private:
    void onNext(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&);
    void onBack(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&);
    void onName(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onChooseFolders(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&);
    void onAnimations(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onSounds(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&);
    void onKey(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void next();
    void finish();
    void goBack();
    void showPart(bool form, bool later);

    IStorage& storage_;
    INavigator& navigator_;
    const Translator& tr_;
    SettingsActions actions_;
    std::function<void()> onName_, onAccountShown_;
    std::function<bool()> signedIn_, settled_;
    Rml::DataModelHandle model_;

    int step_ = 1;
    bool accountOffered_ = false;
    // Step 2: the choice of an account, its form, or "Later" (only a name for the profile).
    bool accountForm_ = false, accountLater_ = false;
    Rml::String name_, nameHint_, platforms_, animations_ = "full";
    std::vector<std::string> folders_; // games folders chosen on step 3, added on "Next"
    std::vector<WelcomeFolderVM> folderRows_; // the same, for the screen

    bool sounds_ = true;
};

} // namespace hurbex
