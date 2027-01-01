#include "hurbex/ui/ChatPane.h"

#include <RmlUi/Core/Event.h>
#include <RmlUi/Core/Variant.h>

#include <utility>

namespace hurbex {

void ChatPane::setView(std::function<bool()> atEnd, std::function<void(bool)> showLast) {
    atEnd_ = std::move(atEnd);
    showLast_ = std::move(showLast);
}

void ChatPane::bind(Rml::DataModelConstructor& ctor, std::function<void(std::int64_t)> erase, std::function<void()> refresh) {
    refresh_ = std::move(refresh);
    model_ = ctor.GetModelHandle();
    ctor.Bind("below", &below_);
    const auto number = [](const Rml::VariantList& args) { return args.empty() ? std::int64_t{0} : args[0].Get<std::int64_t>(0); };
    ctor.BindEventCallback("pick_message", [this, number](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
        const std::int64_t message = number(args);
        picked_ = picked_ == message ? 0 : message; // a second click changes one's mind
        const bool atEnd = follows();
        refresh_();
        if (atEnd) {
            showLast(false); // the button of the last message appears below the others
        }
    });
    ctor.BindEventCallback("erase_message", [this, number, erase = std::move(erase)](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
        picked_ = 0;
        erase(number(args));
    });
    ctor.BindEventCallback("show_newest", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) { showLast(false); });
}

void ChatPane::open() {
    picked_ = 0;
    below_ = false;
    showLast(true);
}

void ChatPane::showLast(bool focusBox) const {
    if (showLast_) {
        showLast_(focusBox);
    }
}

void ChatPane::refreshed(bool follows, int unread) {
    below_ = !follows && unread > 0;
    if (follows) {
        showLast(false); // a new message, or a card that grew once answered
    }
}

void ChatPane::reachedEnd() {
    if (std::exchange(below_, false)) {
        model_.DirtyVariable("below");
        refresh_(); // marks them as read
    }
}

} // namespace hurbex
