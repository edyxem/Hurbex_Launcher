#include "hurbex/ui/WelcomeViewModel.h"

#include "hurbex/ui/GameFolders.h"
#include "hurbex/ui/ProfileViewModel.h"
#include "hurbex/ui/SettingValues.h"

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/Event.h>
#include <RmlUi/Core/Input.h>

#include <format>

namespace hurbex {
namespace {

constexpr int kLastStep = 4;
constexpr const char* kFoldersKey = "local.folders"; // same setting as LocalPlatform

} // namespace

WelcomeViewModel::WelcomeViewModel(IStorage& storage, INavigator& navigator, const Translator& tr,
                                   SettingsActions actions)
    : storage_(storage), navigator_(navigator), tr_(tr), actions_(std::move(actions)) {}

bool WelcomeViewModel::shouldShow(IStorage& storage) {
    return !settings::readSwitch(storage.setting(std::string(settings::kWelcomeDone)), false);
}

bool WelcomeViewModel::bind(Rml::Context& context) {
    Rml::DataModelConstructor ctor = context.CreateDataModel("welcome");
    if (!ctor) {
        return false;
    }
    ctor.Bind("step", &step_);
    ctor.Bind("name", &name_);
    nameHint_ = tr_.tr("profile.default_name"); // the name kept when none is typed
    ctor.Bind("name_hint", &nameHint_);
    ctor.Bind("account_offered", &accountOffered_);
    ctor.Bind("account_form", &accountForm_);
    ctor.Bind("account_later", &accountLater_);
    ctor.BindEventCallback("show_form", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) { showPart(true, false); });
    ctor.BindEventCallback("later", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) { showPart(false, true); });
    if (auto row = ctor.RegisterStruct<WelcomeFolderVM>()) {
        row.RegisterMember("path", &WelcomeFolderVM::path);
    }
    ctor.RegisterArray<std::vector<WelcomeFolderVM>>();
    ctor.Bind("folders", &folderRows_);
    ctor.Bind("platforms", &platforms_);
    ctor.Bind("animations", &animations_);
    ctor.Bind("sounds", &sounds_);
    ctor.BindEventCallback("next", &WelcomeViewModel::onNext, this);
    ctor.BindEventCallback("back", &WelcomeViewModel::onBack, this);
    ctor.BindEventCallback("name_changed", &WelcomeViewModel::onName, this);
    ctor.BindEventCallback("choose_folders", &WelcomeViewModel::onChooseFolders, this);
    ctor.BindEventCallback("set_animations", &WelcomeViewModel::onAnimations, this);
    ctor.BindEventCallback("toggle_sounds", &WelcomeViewModel::onSounds, this);
    ctor.BindEventCallback("key", &WelcomeViewModel::onKey, this);
    model_ = ctor.GetModelHandle();
    return true;
}

void WelcomeViewModel::start() {
    step_ = 1;
    accountForm_ = accountLater_ = false;
    name_ = storage_.setting(ProfileViewModel::kNameSetting).value_or("");
    folders_.clear();
    folderRows_.clear();
    animations_ = toString(parseAnimationLevel(storage_.setting(std::string(settings::kAnimations)).value_or("full")));
    sounds_ = settings::readSwitch(storage_.setting(std::string(settings::kSounds)), true);
    platforms_ = tr_.tr("settings.platforms_searching");
    if (actions_.detectPlatforms) {
        actions_.detectPlatforms([this](std::vector<std::string> names, int games) {
            std::string list;
            for (const auto& n : names) {
                list += (list.empty() ? "" : ", ") + tr_.tr("platform." + n);
            }
            platforms_ = names.empty() ? tr_.tr("welcome.no_platform")
                                       : std::format("{} ({} {})", list, games, tr_.tr("settings.games"));
            model_.DirtyVariable("platforms");
        });
    }
    if (model_) {
        model_.DirtyAllVariables();
    }
}

void WelcomeViewModel::onNext(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) { next(); }

void WelcomeViewModel::accountDone() {
    if (step_ == 2) {
        next();
    }
}

void WelcomeViewModel::showPart(bool form, bool later) {
    accountForm_ = form;
    accountLater_ = later;
    model_.DirtyVariable("account_form");
    model_.DirtyVariable("account_later");
}

void WelcomeViewModel::next() {
    if (step_ == 2 && !name_.empty() && (accountLater_ || !accountOffered_)) {
        storage_.setSetting(ProfileViewModel::kNameSetting, name_);
        if (onName_) {
            onName_();
        }
    }
    if (step_ == 3 && !folders_.empty()) {
        // Added to the existing folders (the player may come back to this screen later).
        auto list = readFolders(storage_.setting(kFoldersKey).value_or(""));
        if (addFolders(list, folders_) > 0) {
            storage_.setSetting(kFoldersKey, writeFolders(list));
            if (actions_.applyFolders) {
                actions_.applyFolders(list);
            }
        }
    }
    if (step_ >= kLastStep) {
        finish();
        return;
    }
    ++step_;
    model_.DirtyVariable("step");
    if (accountShown() && onAccountShown_) {
        onAccountShown_();
    }
}

void WelcomeViewModel::onBack(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    goBack();
}

// From the account form, or from the name asked after "Later", to the choice; otherwise to the
// step before.
void WelcomeViewModel::goBack() {
    if (step_ == 2 && (accountForm_ || accountLater_) && !signedIn_()) {
        showPart(false, false);
    } else if (step_ > 1) {
        if (--step_ == 1) {
            showPart(false, false);
        }
        model_.DirtyVariable("step");
        if (accountShown() && onAccountShown_) {
            onAccountShown_();
        }
    }
}

void WelcomeViewModel::finish() {
    storage_.setSetting(std::string(settings::kWelcomeDone), settings::writeSwitch(true));
    navigator_.show(Screen::Home);
}

void WelcomeViewModel::onName(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    name_ = args.empty() ? Rml::String() : args[0].Get<Rml::String>();
}

// "Choose a folder": the Windows "Choose a folder" window (several folders with Ctrl+click).
void WelcomeViewModel::onChooseFolders(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    if (!actions_.pickFolders) {
        return;
    }
    actions_.pickFolders(true, [this](std::vector<std::string> chosen) {
        if (addFolders(folders_, chosen) > 0) {
            folderRows_.clear();
            for (const auto& f : folders_) {
                folderRows_.push_back({f});
            }
            model_.DirtyVariable("folders");
        }
    });
}

void WelcomeViewModel::onAnimations(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    const auto level = parseAnimationLevel(args.empty() ? "full" : args[0].Get<Rml::String>());
    animations_ = toString(level);
    storage_.setSetting(std::string(settings::kAnimations), animations_);
    if (actions_.applyAnimations) {
        actions_.applyAnimations(level);
    }
    model_.DirtyVariable("animations");
}

void WelcomeViewModel::onSounds(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    sounds_ = !sounds_;
    storage_.setSetting(std::string(settings::kSounds), settings::writeSwitch(sounds_));
    if (actions_.applySounds) {
        actions_.applySounds(sounds_, settings::readVolume(storage_.setting(std::string(settings::kVolume))));
    }
    model_.DirtyVariable("sounds");
}

void WelcomeViewModel::onKey(Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList& args) {
    const int key = args.empty() ? 0 : args[0].Get<int>(0);
    if (key == Rml::Input::KI_RETURN || key == Rml::Input::KI_NUMPADENTER) {
        if (step_ == 2 && accountOffered_ && !accountLater_ && !settled_()) {
            return; // Enter sends the form, or presses the chosen button: it never means "Later"
        }
        // Enter validates the text box too (the name): the value comes with the change event first.
        if (event.GetTargetElement() != nullptr && event.GetTargetElement()->GetTagName() == "input") {
            event.GetTargetElement()->Blur();
        }
        next();
    } else if (key == Rml::Input::KI_ESCAPE) {
        // Esc: one step back; on the first step it leaves the welcome (opened again from the
        // Settings by mistake, or skipped on the first start: the defaults stay).
        if (step_ > 1) {
            goBack();
        } else {
            finish();
        }
    }
}

} // namespace hurbex
