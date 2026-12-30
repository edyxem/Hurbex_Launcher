#pragma once
// View-model of the local profile (ui/screens/profile.rml, data model "profile"):
// name, level and XP, figures, showcase, recent activity, badges.
// Numbers come from computeProgress / the services; this class only formats them.

#include "hurbex/core/Friends.h"
#include "hurbex/core/ports/IShareCard.h"
#include "hurbex/core/ports/IStorage.h"
#include "hurbex/library/LibraryService.h"
#include "hurbex/sessions/Progress.h"
#include "hurbex/ui/Format.h"
#include "hurbex/ui/GameColor.h"
#include "hurbex/ui/Navigator.h"
#include "hurbex/ui/Translator.h"

#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Types.h>

#include <filesystem>
#include <functional>
#include <optional>
#include <vector>

namespace Rml {
class Context;
}

namespace hurbex {

struct BadgeVM {
    Rml::String id, name, description, progress; // progress: bar width "40%"
    Rml::String xp;                              // "+150"
    bool unlocked = false;
};
struct ShowcaseVM {
    Rml::String name, caption, art;
    bool hasCover = false; // with a cover, its name is not written on it (as on Home)
};
struct ActivityVM {
    Rml::String text, when;
};

class ProfileViewModel {
public:
    static constexpr const char* kNameSetting = "profile.name";
    // The Hurbex name of the account becomes the name of the profile, and follows it when it
    // changes, unless the player chose another one here.
    void nameFromAccount(const std::string& name);

    ProfileViewModel(IStorage& storage, LibraryService& library, INavigator& navigator, const Translator& tr);

    bool bind(Rml::Context& context);
    void refresh();

    // The player's round photo, for the share card; empty = none.
    void setPhotoLookup(std::function<std::filesystem::path()> lookup) { photoLookup_ = std::move(lookup); }
    // Called with the new initials when the name changes (the header's avatar).
    void setOnInitials(std::function<void(const Rml::String&)> callback) { onInitials_ = std::move(callback); }
    // The cover file of a game (empty: none), for the showcase cards; same lookup as the home screen.
    void setCoverLookup(std::function<std::string(const GameId&)> lookup) { coverLookup_ = std::move(lookup); }
    // The banner file of a game (UTF-8 path, empty = none): the wide picture at the top of the
    // profile, for the most played game.
    void setBannerLookup(std::function<std::string(const GameId&)> lookup) { bannerLookup_ = std::move(lookup); }
    // The tint of a game's cover (CoverTint.h), for the colours of the share card.
    void setTintLookup(std::function<std::optional<Rgb>(const GameId&)> lookup) { tintLookup_ = std::move(lookup); }
    // The cover as a file on disk (empty: none), for the share card picture.
    void setCoverFileLookup(std::function<std::filesystem::path(const GameId&)> lookup) {
        coverFileLookup_ = std::move(lookup);
    }
    // Share card (F-ST-07): `save` asks where ("Save as") and draws the PNG, then done(picked, ok)
    // on the UI thread; `copy` puts the picture on the clipboard. Both optional.
    void setShare(std::function<void(const ShareCard&, std::function<void(bool, bool)>)> save,
                  std::function<bool(const ShareCard&)> copy) {
        shareSave_ = std::move(save);
        shareCopy_ = std::move(copy);
    }
    // Folder of Hurbex's fonts, used by the share card.
    void setFontsFolder(std::filesystem::path folder) { fontsFolder_ = std::move(folder); }
    [[nodiscard]] Rml::String initials() const;
    // What friends see of these numbers, when the player shows them (F-AM-18). Reads every session.
    [[nodiscard]] FriendFigures figures() const;
    // "+120 XP · level 7" for the end-of-session recap: XP won by the last session.
    [[nodiscard]] Rml::String lastSessionXpText();
    // Ids of the badges unlocked by the last recorded session.
    [[nodiscard]] std::vector<std::string> lastSessionNewBadges();

private:
    void onEdit(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&);
    void onName(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onBadge(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onBack(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&);

    IStorage& storage_;
    LibraryService& library_;
    INavigator& navigator_;
    const Translator& tr_;
    std::function<void(const Rml::String&)> onInitials_;
    std::function<std::filesystem::path()> photoLookup_;
    std::function<std::string(const GameId&)> coverLookup_;
    std::function<std::optional<Rgb>(const GameId&)> tintLookup_;
    std::function<std::string(const GameId&)> bannerLookup_;
    Rml::String heroArt_ = "vertical-gradient(#1d2c55 #000000)"; // the band at the top
    std::function<std::filesystem::path(const GameId&)> coverFileLookup_;
    std::function<void(const ShareCard&, std::function<void(bool, bool)>)> shareSave_;
    std::function<bool(const ShareCard&)> shareCopy_;
    std::filesystem::path fontsFolder_;
    ShareCard shareCard_;        // what the share card shows, rebuilt with the page
    Rml::String shareStatus_;    // "Picture saved." / "Picture copied…"
    Rml::DataModelHandle model_;

    Rml::String initialsText_;
    Rml::String name_, title_, level_, xpText_, xpWidth_, nextTitle_, hours_, sessions_, games_, badgeCount_;
    bool editing_ = false;
    int selectedBadge_ = -1;
    Rml::String selectedName_, selectedText_;
    bool selectedUnlocked_ = false;
    std::vector<BadgeVM> badges_;
    std::vector<ShowcaseVM> showcase_;
    std::vector<ActivityVM> activity_;
};

} // namespace hurbex
