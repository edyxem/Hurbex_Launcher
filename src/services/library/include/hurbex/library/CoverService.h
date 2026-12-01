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
// Every picture is turned into a TGA file by ICoverImages; the original picture is never changed.
// The cover shown has a tint (CoverTint.h), kept as "game.<id>.tint" ("#rrggbb"; empty = no colour).
//
// Thread safety: the imports are slow (they read and write files) and run on worker threads;
// cover() is called by the UI thread. A mutex protects the caches shared by both.

#include "hurbex/core/Types.h"
#include "hurbex/core/ports/ICoverImages.h"
#include "hurbex/core/ports/IStorage.h"
#include "hurbex/library/CoverTint.h"

#include <filesystem>
#include <map>
#include <mutex>
#include <optional>
#include <string>

namespace hurbex {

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
    // Makes a banner from a downloaded `picture` (ICoverImages::makeBanner) and keeps it as the
    // online banner, "game.<id>.banner" (never replaces a chosen one on screen). False when the
    // picture cannot be read: the old banner stays.
    bool importBanner(const GameId& id, const std::filesystem::path& picture);
    // The same for a banner chosen by the player (a SteamGridDB picture or their own file).
    bool importChosenBanner(const GameId& id, const std::filesystem::path& picture);
    // Back to the original banner: forgets the player's choice and removes its file.
    void resetBanner(const GameId& id);

    // The tint of the cover shown, if there is a cover and its tint is known.
    [[nodiscard]] std::optional<Tint> tint(const GameId& id);

    // For a cover made before tints existed: computes and keeps its tint. Returns true when a
    // tint was computed. Slow (reads the file): never call it on the UI thread.
    bool computeMissingTint(const GameId& id);

    // File name used for a picture of this game: letters and digits of the id, then a number.
    [[nodiscard]] static std::string fileName(const GameId& id, std::uint64_t number);

private:
    using Cache = std::map<GameId, std::optional<std::filesystem::path>>;
    // The file kept under this setting (read once, then from `cache`), if it still exists.
    [[nodiscard]] std::optional<std::filesystem::path> file(const std::string& key, Cache& cache, const GameId& id);
    // Turns `picture` into a new file named "<prefix><id>-<n>.tga", keeps it under `key` and
    // removes the file it replaces. Empty when the picture cannot be read.
    std::optional<std::filesystem::path> keep(const std::string& key, Cache& cache, const GameId& id,
                                              const std::filesystem::path& picture, bool banner);
    void removeOwnFile(const std::filesystem::path& file) const;
    void keepTint(const GameId& id, const std::optional<std::filesystem::path>& file);
    [[nodiscard]] std::uint64_t nextNumber();

    IStorage& storage_;
    ICoverImages& images_;
    std::filesystem::path folder_;
    std::mutex mutex_;
    Cache chosen_;  // read once per game
    Cache online_;  // read once per game
    Cache banners_; // read once per game: the online banners
    Cache chosenBanners_; // read once per game
    std::map<GameId, std::optional<Tint>> tints_;
    std::uint64_t counter_ = 0;
};

} // namespace hurbex
