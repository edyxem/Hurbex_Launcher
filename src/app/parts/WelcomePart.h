#pragma once
// The welcome screen: first launch (an account, or later), or "See the welcome screen again".

#include "Shell.h"
#include "hurbex/ui/AccountViewModel.h"
#include "hurbex/ui/WelcomeViewModel.h"

namespace hurbex {

class OnlineServices;
class PhotosPart;
class ProfilePart;
class SettingsPart;

class WelcomePart {
  public:
    WelcomePart(const Shell& shell, OnlineServices& online, PhotosPart& photos, ProfilePart& profile,
                SettingsPart& settings);
    WelcomePart(const WelcomePart&) = delete;
    WelcomePart& operator=(const WelcomePart&) = delete;

    WelcomeViewModel page;

  private:
    // The keyboard goes to the box of the Hurbex name on this screen (Welcome, or Settings).
    void focusName(Screen screen);

    const Shell& shell_;
    SettingsPart& settings_;
    AccountViewModel account_; // the same form as in Settings
};

} // namespace hurbex
