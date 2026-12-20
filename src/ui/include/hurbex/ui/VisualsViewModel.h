#pragma once
// View-model of the "Edit the visuals" window (ui/screens/visuals.rml, data model "visuals"),
// opened from the game page (F-FI-05). One window for everything the player may change:
// - the game's name (LibraryService::setDisplayName);
// - its cover: a picture of the PC, the automatic one again, or one of the other covers that
//   SteamGridDB has (GalleryService, shown with VisualsGallery's rules);
// - its banner, the same way;
// - the picture behind Home: its banner, its cover (softened), a picture of its own (SteamGridDB
//   or the PC) or none (CoverService::backdropSource).
// - its looks: each cover keeps its own background (CoverLooks.h); one click shows both again.
// Nothing changes for a player who never opens it.
//
// Threads: GalleryService answers on the network thread; every answer is brought back to the UI
// thread by VisualsActions::post before it touches the window. Disk work (importing a picture,
// deleting the small pictures) runs through VisualsActions too, never on the UI thread.
// Memory: the small pictures are loaded only while the window is open; closing it releases
// them from the screen (Rml::ReleaseTexture) and deletes their files.

#include "hurbex/library/LibraryService.h"
#include "hurbex/metadata/GalleryService.h"
#include "hurbex/ui/Translator.h"
#include "hurbex/ui/VisualsGallery.h"

#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Types.h>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace Rml {
class Context;
}

namespace hurbex {

// A cover kept with its background: the pictures to show (UTF-8 paths, empty = none).
struct VisualLook {
    std::string key;
    std::string cover;
    std::string backdrop;
};

// What the window needs from src/app. Every callback is called on the UI thread.
struct VisualsActions {
    // Runs `work` on the UI thread (from the network thread).
    std::function<void(std::function<void()>)> post;
    // Runs `work` on a worker thread, then `done` on the UI thread.
    std::function<void(std::function<void()> work, std::function<void()> done)> background;
    // The cover and banner shown now (UTF-8 paths, empty = none) and whether the player chose them.
    std::function<std::string(const GameId&)> cover;
    std::function<std::string(const GameId&)> banner;
    std::function<bool(const GameId&, VisualKind)> hasChosen;
    // The Windows "Open" window for a picture, right after the click; done(nothing) if cancelled.
    std::function<void(std::function<void(std::optional<std::filesystem::path>)>)> pickPicture;
    // Keeps a picture of the PC as the player's cover or banner (slow: worker thread). False when
    // it cannot be read: the previous picture stays.
    std::function<bool(const GameId&, VisualKind, const std::filesystem::path&)> importPicture;
    // Back to the automatic cover or banner.
    std::function<void(const GameId&, VisualKind)> reset;
    // The picture behind Home (path, empty = none), its source ("banner", "cover", "picture",
    // "none") and a new source (slow for "cover": worker thread).
    std::function<std::string(const GameId&)> backdrop;
    std::function<std::string(const GameId&)> backdropSource;
    std::function<void(const GameId&, const std::string&)> setBackdropSource;
    // The other looks of the game, one shown again (false: its files are gone), one forgotten.
    // Slow, all three: worker thread.
    std::function<std::vector<VisualLook>(const GameId&)> looks;
    std::function<bool(const GameId&, const std::string& key)> applyLook;
    std::function<void(const GameId&, const std::string& key)> forgetLook;
    // A picture or the name of this game changed: the other screens are refreshed.
    std::function<void(const GameId&)> changed;
};

// One small picture of a list.
struct VisualTileVM {
    Rml::String art;     // decorator of the small picture, empty while it downloads
    bool broken = false; // could not be downloaded: a grey box
    bool pending = false; // clicked, downloading
    bool chosen = false;  // the game's picture now
};

// One look of the list: decorators of its cover and of its background (empty = none).
struct VisualLookVM {
    std::string key;
    Rml::String cover;
    Rml::String backdrop;
};

class VisualsViewModel {
public:
    VisualsViewModel(LibraryService& library, GalleryService& gallery, const Translator& tr, VisualsActions actions);

    bool bind(Rml::Context& context);
    void setVisibility(std::function<void(bool)> setVisible) { setVisible_ = std::move(setVisible); }

    void open(const GameId& id);
    void close();
    [[nodiscard]] bool isOpen() const { return open_; }

private:
    // One of the three lists (other covers, other banners, pictures for the background).
    struct List {
        VisualKind kind;
        VisualsGallery rules;
        std::vector<VisualTileVM> rows;
        Rml::String view = "loading"; // loading, pictures, empty, offline, failed
        bool more = false;            // "More" offered
        bool moreFailed = false;
    };
    [[nodiscard]] List& list(VisualKind kind) {
        return kind == VisualKind::Cover ? covers_ : kind == VisualKind::Banner ? banners_ : backdrops_;
    }
    [[nodiscard]] static const char* listName(VisualKind kind); // "covers", "banners", "backdrops"
    [[nodiscard]] static std::optional<VisualKind> kindOf(const Rml::VariantList& args);

    void askPage(VisualKind kind);
    void pageArrived(VisualKind kind, std::uint64_t token, GalleryStatus status, GalleryPage page);
    void showList(VisualKind kind);
    // Reads the looks on a worker thread, then shows them; asks for the pictures of the background
    // when they are on screen and were not asked yet.
    void askLooks();
    // Slow work that changes the game's pictures: on a worker thread, then everything is refreshed.
    // `failed`: text shown when `work` returned false.
    void change(std::function<bool()> work, const std::string& failed);
    void showCurrent(); // the name, the cover and banner shown now
    void setStatus(const std::string& key);
    void releaseImages(); // the small pictures of both lists, out of the screen's memory

    void onClose(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&);
    void onKey(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onName(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onNameReset(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&);
    void onPick(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onReset(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onChoose(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onMore(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onApplyLook(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onForgetLook(Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList& args);
    void onBackdrop(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);

    LibraryService& library_;
    GalleryService& gallery_;
    const Translator& tr_;
    VisualsActions actions_;
    std::function<void(bool)> setVisible_;
    Rml::DataModelHandle model_;
    bool open_ = false;
    GameId game_;

    List covers_{VisualKind::Cover, {}, {}};
    List banners_{VisualKind::Banner, {}, {}};
    List backdrops_{VisualKind::Backdrop, {}, {}}; // asked only when "A picture" is chosen
    std::vector<VisualLookVM> looks_;
    std::uint64_t looksAsked_ = 0; // an older answer is ignored
    std::vector<std::string> loadedImages_; // every small picture shown since the window opened

    // Bound data.
    Rml::String name_, foundName_, cover_, banner_, status_, backdrop_, backdropSource_ = "banner";
    bool nameChosen_ = false, coverChosen_ = false, bannerChosen_ = false;
};

} // namespace hurbex
