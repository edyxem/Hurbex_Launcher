#pragma once
// View-model of the command palette (ui/screens/palette.rml, data model "palette").
// Opened by Ctrl K or the header's Search button; Up/Down move, Tab changes group,
// Enter runs the chosen entry, Esc closes.

#include "hurbex/launch/LaunchService.h"
#include "hurbex/library/GameSettings.h"
#include "hurbex/library/LibraryService.h"
#include "hurbex/sessions/SessionService.h"
#include "hurbex/ui/Navigator.h"
#include "hurbex/ui/Palette.h"
#include "hurbex/ui/Translator.h"

#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Types.h>

#include <functional>
#include <vector>

namespace Rml {
class Context;
}

namespace hurbex {

struct PaletteRowVM {
    Rml::String title;
    Rml::String hint;
    Rml::String art;     // games: their colour; actions: empty
    Rml::String verb;    // "Play" / "Open"
    bool game = false;
    bool firstOfGroup = false;
    Rml::String group;   // translated group title, shown on the first row of a group
    Rml::String icon;    // actions: decorator of their icon
};

class PaletteViewModel {
public:
    PaletteViewModel(LibraryService& library, LaunchService& launch, SessionService& sessions,
                     const GameSettings& settings, INavigator& navigator, const Translator& tr);

    bool bind(Rml::Context& context);

    // Shows / hides the palette document (set by src/app: the View).
    void setVisibility(std::function<void(bool)> setVisible) { setVisible_ = std::move(setVisible); }
    // The cover file of a game (empty: none), for the small picture of each game line.
    void setCoverLookup(std::function<std::string(const GameId&)> lookup) { coverLookup_ = std::move(lookup); }
    // "Friends" among the actions, when there is a Friends screen.
    void setFriendsOffered(bool offered) { friendsOffered_ = offered; }

    void open();
    void close();
    [[nodiscard]] bool isOpen() const { return open_; }

private:
    bool friendsOffered_ = false;
    void onChanged(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onKey(Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList& args);
    void onRun(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onClose(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&);
    void rebuild();
    void run(std::size_t index);

    LibraryService& library_;
    LaunchService& launch_;
    SessionService& sessions_;
    const GameSettings& settings_;
    INavigator& navigator_;
    const Translator& tr_;
    std::function<void(bool)> setVisible_;
    std::function<std::string(const GameId&)> coverLookup_;
    Rml::DataModelHandle model_;

    bool open_ = false;
    std::vector<Game> games_;
    std::vector<PaletteEntry> entries_;
    std::vector<PaletteRowVM> rows_;
    Rml::String query_;
    int selected_ = 0;
};

} // namespace hurbex
