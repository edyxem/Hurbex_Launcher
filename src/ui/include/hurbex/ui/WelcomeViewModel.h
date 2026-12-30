#pragma once
// View-model of the welcome screen (ui/screens/welcome.rml, data model "welcome"): the first
// launch.
// Steps: intro -> account, or later (a name when there are no accounts) -> platforms and games folder -> animations and sounds -> library.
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
    // Step 2 offers an account (the form itself is AccountViewModel) instead of asking for a name.
    // `signedIn`: is the player signed in now?
    void offerAccount(std::function<bool()> signedIn) { signedIn_ = std::move(signedIn); accountOffered_ = true; }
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
    void finish();
    void goBack();

    IStorage& storage_;
    INavigator& navigator_;
    const Translator& tr_;
    SettingsActions actions_;
    std::function<void()> onName_;
    std::function<bool()> signedIn_;
    Rml::DataModelHandle model_;

    int step_ = 1;
    bool accountOffered_ = false;
    bool accountForm_ = false; // step 2: the form is open, not the choice
    Rml::String name_, platforms_, animations_ = "full";
    std::vector<std::string> folders_; // games folders chosen on step 3, added on "Next"
    std::vector<WelcomeFolderVM> folderRows_; // the same, for the screen

    bool sounds_ = true;
};

} // namespace hurbex
