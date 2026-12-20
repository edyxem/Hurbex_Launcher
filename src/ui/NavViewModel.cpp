#include "hurbex/ui/NavViewModel.h"

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/DataModelHandle.h>

namespace hurbex {

NavViewModel::NavViewModel(INavigator& navigator, const Translator& tr) : navigator_(navigator), tr_(tr) {
    initials_ = tr_.tr("nav.profile_initials");
}

bool NavViewModel::bind(Rml::Context& context) {
    Rml::DataModelConstructor ctor = context.CreateDataModel("nav");
    if (!ctor) {
        return false;
    }
    if (auto pad = ctor.RegisterStruct<GamepadBadge>()) {
        pad.RegisterMember("level", &GamepadBadge::level);
        pad.RegisterMember("width", &GamepadBadge::width);
        pad.RegisterMember("charging", &GamepadBadge::charging);
        pad.RegisterMember("low", &GamepadBadge::low);
        pad.RegisterMember("active", &GamepadBadge::active);
        pad.RegisterMember("label", &GamepadBadge::label);
    }
    ctor.RegisterArray<std::vector<GamepadBadge>>();
    ctor.Bind("pads", &pads_);
    ctor.Bind("screen", &screen_);
    ctor.Bind("unread", &unread_);
    ctor.Bind("initials", &initials_);
    ctor.Bind("time", &time_);
    ctor.Bind("date", &date_);
    ctor.Bind("battery", &battery_);
    ctor.Bind("battery_available", &batteryAvailable_);
    ctor.Bind("charging", &charging_);
    ctor.BindEventCallback("go", &NavViewModel::onGo, this);
    ctor.Bind("spin", &spin_);
    ctor.BindEventCallback("logo", [this](Rml::DataModelHandle handle, Rml::Event&, const Rml::VariantList&) {
        spin_ = true; // the word spins once (header.rcss), then logo_done() stops it
        handle.DirtyVariable("spin");
        navigator_.show(Screen::Home);
    });
    ctor.BindEventCallback("logo_done", [this](Rml::DataModelHandle handle, Rml::Event&, const Rml::VariantList&) {
        spin_ = false;
        handle.DirtyVariable("spin");
    });
    ctor.BindEventCallback("search", &NavViewModel::onSearch, this);
    ctor.BindEventCallback("notifications", &NavViewModel::onNotifications, this);
    ctor.Bind("update_state", &updateState_);
    ctor.Bind("update_version", &updateVersion_);
    ctor.BindEventCallback("update_install", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
        if (installUpdate_) {
            installUpdate_();
        }
    });
    ctor.BindEventCallback("update_later", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
        setUpdateState("");
        if (laterUpdate_) {
            laterUpdate_();
        }
    });
    model_ = ctor.GetModelHandle();
    navigator_.onScreenChanged([this](Screen s) {
        screen_ = Rml::String(screenKey(s));
        model_.DirtyVariable("screen");
    });
    return true;
}

void NavViewModel::onGo(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    if (args.empty()) {
        return;
    }
    if (const auto screen = screenFromKey(args[0].Get<Rml::String>())) {
        navigator_.show(*screen);
    }
}

void NavViewModel::onSearch(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    if (openPalette_) {
        openPalette_();
    }
}

void NavViewModel::onNotifications(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    if (toggleNotifications_) {
        toggleNotifications_();
    }
}

void NavViewModel::setUnreadCount(int count) {
    unread_ = count;
    if (model_) {
        model_.DirtyVariable("unread");
    }
}

void NavViewModel::showUpdate(const Rml::String& version) {
    updateVersion_ = version;
    if (model_) {
        model_.DirtyVariable("update_version");
    }
    setUpdateState("available");
}

void NavViewModel::setUpdateState(const Rml::String& state) {
    updateState_ = state;
    if (model_) {
        model_.DirtyVariable("update_state");
    }
}

void NavViewModel::setProfileInitials(const Rml::String& initials) {
    initials_ = initials;
    if (model_) {
        model_.DirtyVariable("initials");
    }
}

void NavViewModel::setSystemStatus(const Rml::String& time, const Rml::String& date, const Rml::String& battery,
                                  bool batteryAvailable, bool charging) {
    time_ = time;
    date_ = date;
    battery_ = battery;
    batteryAvailable_ = batteryAvailable;
    charging_ = charging;
    if (model_) {
        model_.DirtyVariable("time");
        model_.DirtyVariable("date");
        model_.DirtyVariable("battery");
        model_.DirtyVariable("battery_available");
        model_.DirtyVariable("charging");
    }
}

void NavViewModel::setGamepads(std::vector<GamepadBadge> badges) {
    if (badges == pads_) {
        return;
    }
    pads_ = std::move(badges);
    if (model_) {
        model_.DirtyVariable("pads");
    }
}

GamepadBadgeTexts NavViewModel::gamepadTexts() const {
    return {tr_.tr("nav.pad_charging"), tr_.tr("nav.pad_wired")};
}

} // namespace hurbex
