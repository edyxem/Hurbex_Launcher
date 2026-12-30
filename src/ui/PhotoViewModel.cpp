#include "hurbex/ui/PhotoViewModel.h"

#include "hurbex/core/Utf8Path.h"
#include "hurbex/ui/GameColor.h"

#include <RmlUi/Core/Context.h>

#include <utility>

namespace hurbex {

PhotoViewModel::PhotoViewModel(const Translator& tr, PhotoActions actions) : tr_(tr), actions_(std::move(actions)) { refresh(); }

bool PhotoViewModel::bind(Rml::Context& context, const std::string& model) {
    Rml::DataModelConstructor ctor = context.GetDataModel(model);
    if (!ctor) {
        return false;
    }
    ctor.Bind("my_photo", &photo_);
    ctor.Bind("has_photo", &has_);
    ctor.Bind("my_initials", &initials_);
    ctor.Bind("photo_error", &error_);
    ctor.BindEventCallback("photo_choose", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
        if (choosing_ || !actions_.choose) {
            return; // the window to choose a file is already open
        }
        choosing_ = true;
        actions_.choose([this](bool chosen, bool ok) {
            choosing_ = false;
            if (chosen) {
                error_ = ok ? std::string() : tr_.tr("photo.unreadable");
                changed();
            }
        });
    });
    ctor.BindEventCallback("photo_remove", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
        error_.clear();
        if (actions_.remove) {
            actions_.remove();
        }
        changed();
    });
    models_.push_back(ctor.GetModelHandle());
    return true;
}

void PhotoViewModel::setInitials(const Rml::String& initials) {
    initials_ = initials;
    changed();
}

void PhotoViewModel::refresh() {
    const auto file = actions_.current ? actions_.current() : std::filesystem::path();
    has_ = !file.empty();
    photo_ = has_ ? pictureDecorator(pathToUtf8(file)) : std::string("none");
    changed();
}

void PhotoViewModel::changed() {
    for (auto& model : models_) {
        for (const char* name : {"my_photo", "has_photo", "my_initials", "photo_error"}) {
            model.DirtyVariable(name);
        }
    }
}

} // namespace hurbex
