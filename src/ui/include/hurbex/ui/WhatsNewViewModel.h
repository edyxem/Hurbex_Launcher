#pragma once
// View-model of the "What's new" window (ui/screens/whatsnew.rml, data model "whatsnew"): what
// this version changes, shown once at the first start after an update.
// Which notes, and when: services/update (WhatsNew.h); src/app opens the window.

#include "hurbex/update/WhatsNew.h"

#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Types.h>

#include <functional>
#include <vector>

namespace Rml {
class Context;
}

namespace hurbex {

// One line, as the screen reads it: "section" or "item".
struct WhatsNewLineVM {
    Rml::String kind, text;
};

class WhatsNewViewModel {
public:
    bool bind(Rml::Context& context);
    // Shows or hides the document (set by src/app).
    void setVisibility(std::function<void(bool)> show) { show_ = std::move(show); }

    // `version`: this Hurbex ("1.0.3"), the title of the window.
    void open(const Rml::String& version, const std::vector<NoteLine>& notes);
    void close();

private:
    Rml::DataModelHandle model_;
    std::function<void(bool)> show_;
    bool open_ = false;
    Rml::String version_;
    std::vector<WhatsNewLineVM> lines_;
};

} // namespace hurbex
