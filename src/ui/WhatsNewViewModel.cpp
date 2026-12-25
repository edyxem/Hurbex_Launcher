#include "hurbex/ui/WhatsNewViewModel.h"

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Event.h>
#include <RmlUi/Core/Input.h>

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
    ctor.BindEventCallback("close", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) { close(); });
    ctor.BindEventCallback("key", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
        const int key = args.empty() ? 0 : args[0].Get<int>(0);
        if (key == Rml::Input::KI_ESCAPE || key == Rml::Input::KI_RETURN || key == Rml::Input::KI_NUMPADENTER) {
            close();
        }
    });
    model_ = ctor.GetModelHandle();
    return true;
}

void WhatsNewViewModel::open(const Rml::String& version, const std::vector<NoteLine>& notes) {
    version_ = version;
    lines_.clear();
    for (const NoteLine& note : notes) {
        lines_.push_back({kindName(note.kind), note.text});
    }
    if (model_) {
        model_.DirtyAllVariables();
    }
    open_ = true;
    if (show_) {
        show_(true);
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
