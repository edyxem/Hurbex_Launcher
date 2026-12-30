#pragma once
// The player's own photo on every screen that shows it (F-PL-10): the header, the profile, the
// welcome screen and Settings > Account. One object for all of them: bind() adds the same names to
// each data model. Without a photo, the initials.

#include "hurbex/ui/Translator.h"

#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Types.h>

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace Rml {
class Context;
}

namespace hurbex {

struct PhotoActions {
    std::function<std::filesystem::path()> current; // the round picture; empty = none
    // Lets the player choose a picture: done(chosen, readable).
    std::function<void(std::function<void(bool chosen, bool ok)> done)> choose;
    std::function<void()> remove;
};

class PhotoViewModel {
public:
    PhotoViewModel(const Translator& tr, PhotoActions actions);

    // Adds "my_photo", "has_photo", "my_initials", "photo_error", "photo_choose()" and
    // "photo_remove()" to a data model that exists already. Before its page is loaded.
    bool bind(Rml::Context& context, const std::string& model);
    void setInitials(const Rml::String& initials);
    void refresh(); // the photo changed

private:
    void changed();

    const Translator& tr_;
    PhotoActions actions_;
    std::vector<Rml::DataModelHandle> models_;
    Rml::String photo_ = "none", initials_, error_;
    bool has_ = false, choosing_ = false;
};

} // namespace hurbex
