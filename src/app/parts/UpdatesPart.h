#pragma once
// Updates of Hurbex (UpdateService.h), and the "What's new" window shown once after one.

#include "Shell.h"
#include "hurbex/adapters/EcdsaSignatureCheck.h"
#include "hurbex/core/ports/INetwork.h"
#include "hurbex/ui/AccountOffer.h"
#include "hurbex/ui/WhatsNewViewModel.h"
#include "hurbex/update/UpdateService.h"
#include "hurbex/update/WhatsNew.h"

#include <optional>

namespace hurbex {

class OnlineServices;
class SettingsPart;

class UpdatesPart {
  public:
    // `language`: the one of the screens, for the notes. `quit` closes Hurbex, to be replaced.
    UpdatesPart(const Shell& shell, INetwork& network, OnlineServices& online, SettingsPart& settings,
                const std::string& language, std::function<void()> quit);
    UpdatesPart(const UpdatesPart&) = delete;
    UpdatesPart& operator=(const UpdatesPart&) = delete;

  private:
    void showState(const char* state);
    void offer(const std::optional<Release>& release);
    void install();
    void installerReady(const std::optional<std::filesystem::path>& installer);
    void showWhatsNew(const std::string& language);
    bool offersAccount(bool knownPlayer);
    [[nodiscard]] AccountOfferActions accountOfferActions();

    const Shell& shell_;
    OnlineServices& online_;
    SettingsPart& settings_;
    std::function<void()> quit_;
    EcdsaSignatureCheck signatures_;
    UpdateService updates_;
    std::optional<Release> offered_;
    WhatsNewViewModel whatsNew_;
};

} // namespace hurbex
