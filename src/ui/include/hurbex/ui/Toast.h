#pragma once
// The short message at the bottom of a screen ("Invitation sent…"), gone after a few seconds.
// One object per data model: the page shows it with {{ toast }}.

#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Types.h>

#include <functional>

namespace hurbex {

class Toast {
public:
    // Runs some work on the UI thread after this many seconds.
    using Later = std::function<void(float, std::function<void()>)>;

    void bind(Rml::DataModelConstructor& ctor);
    // Takes the place of the message already there, if any. Without `later` it stays.
    void show(const Rml::String& text, const Later& later, float seconds = 2.6F);

private:
    Rml::DataModelHandle model_;
    Rml::String text_;
    int ticket_ = 0; // counts the messages: the end of an old one must not remove the new one
};

} // namespace hurbex
