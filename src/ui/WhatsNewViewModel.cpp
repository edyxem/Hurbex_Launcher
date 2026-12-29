#include "hurbex/ui/WhatsNewViewModel.h"

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Event.h>
#include <RmlUi/Core/Input.h>

#include <utility>

namespace hurbex {
namespace {

const char* kindName(NoteLine::Kind kind) { return kind == NoteLine::Kind::Section ? "section" : "item"; }

} // namespace

bool WhatsNewViewModel::bind(Rml::Context& context) {
    Rml::DataModelConstructor ctor = context.CreateDataModel("whatsnew");
    if (!ctor) {
        return false;
    }
    if (auto line = ctor.RegisterStruct<WhatsNewLineVM>()) {
        line.RegisterMember("kind", &WhatsNewLineVM::kind);
        line.RegisterMember("text", &WhatsNewLineVM::text);
    }
    ctor.RegisterArray<std::vector<WhatsNewLineVM>>();
    ctor.Bind("version", &version_);
    ctor.Bind("lines", &lines_);
    ctor.Bind("page", &page_);
    ctor.Bind("discord", &discord_);
    ctor.BindEventCallback("next", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) { next(); });
    ctor.BindEventCallback("account", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
        const auto way = args.empty() ? Rml::String() : args[0].Get<Rml::String>();
        close(); // first: the screen that opens takes the keyboard
        const auto& action = way == "discord" ? offer_.discord : way == "signin" ? offer_.signIn : offer_.signUp;
        if (action) {
            action();
        }
    });
    ctor.BindEventCallback("close", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) { close(); });
    ctor.BindEventCallback("key", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
        const int key = args.empty() ? 0 : args[0].Get<int>(0);
        if (page_ == "account") {
            if (key == Rml::Input::KI_ESCAPE) { // Enter chooses nothing: an account is never opened by mistake
                close();
            }
        } else if (key == Rml::Input::KI_ESCAPE || key == Rml::Input::KI_RETURN || key == Rml::Input::KI_NUMPADENTER) {
            next();
        }
    });
    model_ = ctor.GetModelHandle();
    return true;
}

void WhatsNewViewModel::setAccountOffer(AccountOfferActions actions) {
    offer_ = std::move(actions);
    hasOffer_ = true;
    discord_ = static_cast<bool>(offer_.discord);
}

void WhatsNewViewModel::open(const Rml::String& version, const std::vector<NoteLine>& notes) {
    version_ = version;
    lines_.clear();
    for (const NoteLine& note : notes) {
        lines_.push_back({kindName(note.kind), note.text});
    }
    page_ = "notes";
    if (lines_.empty() && hasOffer_) {
        showAccountPage();
    }
    if (model_) {
        model_.DirtyAllVariables();
    }
    open_ = true;
    if (show_) {
        show_(true);
    }
}

void WhatsNewViewModel::next() {
    if (hasOffer_ && page_ == "notes") {
        showAccountPage();
    } else {
        close();
    }
}

void WhatsNewViewModel::showAccountPage() {
    page_ = "account";
    if (model_) {
        model_.DirtyVariable("page");
    }
    if (offer_.shown) {
        offer_.shown();
    }
}

void WhatsNewViewModel::close() {
    if (!open_) {
        return;
    }
    open_ = false;
    if (show_) {
        show_(false);
    }
}

} // namespace hurbex
