#pragma once
// View-model of the header (ui/screens/header.rml): which screen is shown, and the
// navigation actions (go to a screen, open the command palette, the notifications).
// Data model name: "nav".

#include "hurbex/ui/GamepadBadges.h"
#include "hurbex/ui/Navigator.h"
#include "hurbex/ui/Translator.h"

#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Types.h>

#include <functional>
#include <vector>

namespace Rml {
class Context;
}

namespace hurbex {

class NavViewModel {
public:
    NavViewModel(INavigator& navigator, const Translator& tr);

    bool bind(Rml::Context& context);

    // Actions provided by other parts of the screen (set by src/app once they exist).
    void setPaletteOpener(std::function<void()> open) { openPalette_ = std::move(open); }
    void setNotificationsToggle(std::function<void()> toggle) { toggleNotifications_ = std::move(toggle); }
    void setUnreadCount(int count);
    void setProfileInitials(const Rml::String& initials);
    void setSystemStatus(const Rml::String& time, const Rml::String& date, const Rml::String& battery,
                         bool batteryAvailable, bool charging);

    // Update of Hurbex (UpdateService, wired by src/app): a pill in the header.
    // States: "" (nothing), "available", "downloading", "failed", "in_game" (finish the game first).
    void setUpdateActions(std::function<void()> install, std::function<void()> later) {
        installUpdate_ = std::move(install);
        laterUpdate_ = std::move(later);
    }
    void showUpdate(const Rml::String& version); // "available", with this version
    void setUpdateState(const Rml::String& state);

    // Controller icons with their battery (GamepadBadges.h); empty: none shown.
    void setGamepads(std::vector<GamepadBadge> badges);
    [[nodiscard]] GamepadBadgeTexts gamepadTexts() const;

private:
    void onGo(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onSearch(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onNotifications(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);

    INavigator& navigator_;
    const Translator& tr_;
    Rml::DataModelHandle model_;
    Rml::String screen_ = "home";
    int unread_ = 0;
    Rml::String initials_;
    Rml::String time_;
    Rml::String date_;
    Rml::String battery_;
    bool batteryAvailable_ = false;
    bool charging_ = false;
    bool spin_ = false; // the logo word is spinning (easter egg)
    std::function<void()> openPalette_;
    std::function<void()> toggleNotifications_;
    Rml::String updateState_, updateVersion_;
    std::vector<GamepadBadge> pads_;
    std::function<void()> installUpdate_;
    std::function<void()> laterUpdate_;
};

} // namespace hurbex
