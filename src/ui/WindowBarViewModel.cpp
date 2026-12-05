#include "hurbex/ui/WindowBarViewModel.h"

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/DataModelHandle.h>

namespace hurbex {

bool WindowBarViewModel::bind(Rml::Context& context) {
    Rml::DataModelConstructor ctor = context.CreateDataModel("window");
    if (!ctor) {
        return false;
    }
    ctor.BindEventCallback("minimize", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
        if (actions_.minimize) {
            actions_.minimize();
        }
    });
    ctor.BindEventCallback("windowed", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
        if (actions_.windowed) {
            actions_.windowed();
        }
    });
    ctor.BindEventCallback("close", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
        if (actions_.close) {
            actions_.close();
        }
    });
    model_ = ctor.GetModelHandle();
    return true;
}

} // namespace hurbex
