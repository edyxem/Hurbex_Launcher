#include "hurbex/ui/Toast.h"

namespace hurbex {

void Toast::bind(Rml::DataModelConstructor& ctor) {
    ctor.Bind("toast", &text_);
    model_ = ctor.GetModelHandle();
}

void Toast::show(const Rml::String& text, const Later& later, float seconds) {
    text_ = text;
    model_.DirtyVariable("toast");
    const int ticket = ++ticket_;
    if (later) {
        later(seconds, [this, ticket] {
            if (ticket == ticket_) {
                text_.clear();
                model_.DirtyVariable("toast");
            }
        });
    }
}

} // namespace hurbex
