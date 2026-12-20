#pragma once
// The pictures of each game: its covers and its banner, kept as files in Hurbex's own folder.
//
// A game may have two covers, kept apart:
// - the ONLINE cover, downloaded with the game information (MetadataService, SteamGridDB),
//   setting "game.<id>.cover_online";
// - the cover CHOSEN by the player (game page, "Change the cover"), setting "game.<id>.cover".
// The chosen one is shown when there is one, otherwise the online one, otherwise the game's
// colour gradient. "Original cover" forgets only the chosen one: the online cover comes back.
// The banner (the wide picture at the top of the game page and the profile) works the same way:
// - the ONLINE banner, downloaded with the game information: "game.<id>.banner";
// - the banner CHOSEN by the player ("Edit the visuals"): "game.<id>.banner_chosen".
// The chosen one is shown when there is one; "Original banner" forgets only the chosen one.
//
// The picture behind Home (the "Home background" of "Edit the visuals") is chosen per game,
// setting "game.<id>.backdrop": the banner (the default), the cover (softened into a small file,
// SoftBackdrop.h, "game.<id>.backdrop_soft"), a picture of its own ("game.<id>.backdrop_picture")
// or none. Behind Home a banner is not the banner file itself (1240 x 400, blurred once stretched
// over a whole screen) but a sharp copy made from the same picture at the size of a screen
// (ICoverImages::makeBackdrop): "game.<id>.banner_backdrop", "game.<id>.banner_chosen_backdrop".
//
// Each cover keeps the background it was shown with (CoverLooks.h, "game.<id>.looks"): leaving a
// cover keeps the pair, with copies of both files; choosing that cover again brings its background
// back. A cover without a look yet changes nothing else.
//
// Every picture is turned into a file by ICoverImages; the original picture is never changed.
// The cover shown has a tint (CoverTint.h), kept as "game.<id>.tint" ("#rrggbb"; empty = no colour),
// and a reflection drawn in advance for Home's floor (CoverReflection.h), "game.<id>.reflection".
//
// Thread safety: the imports are slow (they read and write files) and run on worker threads;
// cover() is called by the UI thread. A mutex protects the caches shared by both.

#include "hurbex/core/Types.h"
#include "hurbex/core/ports/ICoverImages.h"
#include "hurbex/core/ports/IStorage.h"
#include "hurbex/library/CoverLooks.h"
#include "hurbex/library/CoverTint.h"

#include <filesystem>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace hurbex {

// Where the picture behind Home comes from, for one game.
enum class BackdropSource : std::uint8_t { Banner, Cover, Picture, None };
// "banner", "cover", "picture", "none" (kept in the database, used by the screens); anything else
// reads as Banner.
[[nodiscard]] std::string backdropSourceText(BackdropSource source);
[[nodiscard]] BackdropSource backdropSourceFrom(std::string_view text);

class CoverService {
public:
    // `folder`: where the picture files are written (created when needed).
    CoverService(IStorage& storage, ICoverImages& images, std::filesystem::path folder);

    // The cover to show: the one the player chose, else the online one (if its file still exists).
    [[nodiscard]] std::optional<std::filesystem::path> cover(const GameId& id);
    // Did the player choose a cover for this game? ("Original cover" is offered only then.)
    [[nodiscard]] bool hasChosenCover(const GameId& id);
    // Was a cover downloaded for this game?
    [[nodiscard]] bool hasOnlineCover(const GameId& id);

    // Makes a cover from the player's `picture` and keeps it as their choice. Each import gets a
    // new file name (RmlUi keeps images in memory by name); the previous chosen file is removed.
    // Returns false when the picture cannot be read: the old cover stays.
    bool importCover(const GameId& id, const std::filesystem::path& picture);
    // The same for a downloaded picture: kept as the online cover (never replaces a chosen one).
    bool importOnlineCover(const GameId& id, const std::filesystem::path& picture);

    // Back to the original cover: forgets the player's choice and removes its file. The online
    // cover comes back when there is one, otherwise the colour gradient.
    void resetCover(const GameId& id);

    // The banner to show: the one the player chose, else the online one (if its file still exists).
    [[nodiscard]] std::optional<std::filesystem::path> banner(const GameId& id);
    // Did the player choose a banner? ("Original banner" is offered only then.)
    [[nodiscard]] bool hasChosenBanner(const GameId& id);
    // Was a banner downloaded for this game?
    [[nodiscard]] bool hasOnlineBanner(const GameId& id);
    // Was the sharp copy for Home's background made with it? (Banners downloaded before it existed
    // have none: they are downloaded again once.)
    [[nodiscard]] bool hasOnlineBannerBackdrop(const GameId& id);
    // Makes a banner from a downloaded `picture` (ICoverImages::makeBanner) and keeps it as the
    // online banner, "game.<id>.banner" (never replaces a chosen one on screen), with its sharp
    // copy for Home's background. False when the picture cannot be read: the old banner stays.
    bool importBanner(const GameId& id, const std::filesystem::path& picture);
    // The same for a banner chosen by the player (a SteamGridDB picture or their own file).
    bool importChosenBanner(const GameId& id, const std::filesystem::path& picture);
    // Back to the original banner: forgets the player's choice and removes its file.
    void resetBanner(const GameId& id);

    // The picture behind Home for this game, following its source (none: the colour alone).
    // A missing picture of its own falls back to the banner.
    [[nodiscard]] std::optional<std::filesystem::path> backdrop(const GameId& id);
    [[nodiscard]] BackdropSource backdropSource(const GameId& id);
    // Keeps the source. For Cover, makes the soft picture now (slow: worker thread); false when
    // there is no readable cover yet (the choice is kept: it comes with the next cover).
    bool setBackdropSource(const GameId& id, BackdropSource source);
    // Makes a picture of the player's own (a SteamGridDB picture or a file of the PC) the one
    // behind Home, source Picture. False when it cannot be read: nothing changes.
    bool importBackdrop(const GameId& id, const std::filesystem::path& picture);
    [[nodiscard]] bool hasBackdropPicture(const GameId& id);

    // The looks kept for this game (a cover and its background), newest first, without the one of
    // the cover shown. These three read and write files: worker thread.
    struct Look {
        std::string key;
        std::filesystem::path cover;
        BackdropSource source = BackdropSource::Banner;
        std::optional<std::filesystem::path> backdrop; // for Banner and Picture, when there is one
    };
    [[nodiscard]] std::vector<Look> otherLooks(const GameId& id);
    // Shows this cover and its background again. False when the look or its files are gone.
    bool applyLook(const GameId& id, const std::string& key);
    void forgetLook(const GameId& id, const std::string& key);

    // The tint of the cover shown, if there is a cover and its tint is known.
    [[nodiscard]] std::optional<Tint> tint(const GameId& id);

    // For a cover made before tints existed: computes and keeps its tint. Returns true when a
    // tint was computed. Slow (reads the file): never call it on the UI thread.
    bool computeMissingTint(const GameId& id);

    // The reflection of the cover shown (CoverReflection.h), if it was made.
    [[nodiscard]] std::optional<std::filesystem::path> reflection(const GameId& id);
    // For a cover made before reflections existed: makes it. True when one was made. Slow: worker thread.
    bool computeMissingReflection(const GameId& id);

    // File name used for a picture of this game: letters and digits of the id, then a number.
    [[nodiscard]] static std::string fileName(const GameId& id, std::uint64_t number);

private:
    using Cache = std::map<GameId, std::optional<std::filesystem::path>>;
    // The file kept under this setting (read once, then from `cache`), if it still exists.
    [[nodiscard]] std::optional<std::filesystem::path> file(const std::string& key, Cache& cache, const GameId& id);
    enum class Made : std::uint8_t { Cover, Banner, Backdrop };
    // Turns `picture` into a new file (ICoverImages, by `made`), keeps it under `key` and removes
    // the file it replaces. Empty when the picture cannot be read.
    std::optional<std::filesystem::path> keep(const std::string& key, Cache& cache, const GameId& id,
                                              const std::filesystem::path& picture, Made made);
    // A banner and its sharp copy for Home's background, under these two settings.
    bool keepBanner(const std::string& key, Cache& cache, const std::string& backdropKey, Cache& backdrops,
                    const GameId& id, const std::filesystem::path& picture);
    // The cover shown changed: its tint, its reflection and its soft background follow.
    void coverShown(const GameId& id);
    bool makeReflection(const GameId& id);
    [[nodiscard]] std::optional<std::filesystem::path> bannerBackdrop(const GameId& id);
    void removeOwnFile(const std::filesystem::path& file) const;
    void keepTint(const GameId& id, const std::optional<std::filesystem::path>& file);
    // Keeps `made` under `key` and removes the file it replaces.
    void replace(const std::string& key, Cache& cache, const GameId& id, const std::optional<std::filesystem::path>& made);
    // The cover changed: its soft picture follows when it is the background.
    void followCover(const GameId& id);
    bool makeSoft(const GameId& id);
    // Hash of the cover shown (CoverLooks.h), empty without a cover.
    [[nodiscard]] std::string shownKey(const GameId& id);
    // Keeps the cover shown with its background: called before another cover takes its place.
    void rememberLook(const GameId& id);
    // The background kept with the cover shown now, if any, comes back.
    void recallLook(const GameId& id);
    void removeLookFiles(const std::vector<CoverLook>& looks) const;
    // A copy of `file` in the covers folder, under a new name starting with `prefix`.
    [[nodiscard]] std::optional<std::filesystem::path> copyOf(const std::filesystem::path& file, const char* prefix,
                                                              const GameId& id);
    [[nodiscard]] std::uint64_t nextNumber();

    IStorage& storage_;
    ICoverImages& images_;
    std::filesystem::path folder_;
    std::mutex looksMutex_; // the list of looks; taken before mutex_, never after
    std::mutex mutex_;
    Cache chosen_;  // read once per game
    Cache online_;  // read once per game
    Cache banners_; // read once per game: the online banners
    Cache chosenBanners_; // read once per game
    Cache backdropPictures_; // read once per game
    Cache softs_;            // read once per game
    Cache bannerBackdrops_;  // read once per game: sharp copies of the online banners
    Cache chosenBannerBackdrops_;
    Cache reflections_;
    std::map<GameId, BackdropSource> sources_;
    std::map<GameId, std::optional<Tint>> tints_;
    std::uint64_t counter_ = 0;
};

} // namespace hurbex
