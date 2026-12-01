#pragma once
// The gallery of the "Edit the visuals" window (F-FI-05): other covers and banners of a game,
// found on SteamGridDB, that the player may choose instead of the automatic ones.
//
// How it works, step by step:
// 1. page(): asks the server function "visuals" (supabase/functions/visuals) for one page of
//    pictures (24 at most). The SteamGridDB key stays on the server; Hurbex sends the public
//    anon key only. The answer lists, for each picture, a small one (to show) and the full one.
// 2. thumbnails(): downloads the small pictures ONE AFTER THE OTHER and turns each into a small
//    TGA file (the only format the screen reads), in the gallery's own temporary folder.
//    stopThumbnails() stops the chain (window closed) and clearThumbnails() deletes the files.
// 3. choose(): downloads the full picture the player clicked and keeps it as their choice
//    (CoverService, through GalleryLinks). If it cannot be downloaded or read, the previous
//    picture stays: a game never loses its cover. When the player clicks again before the first
//    picture has arrived, only the last click is kept.
//
// Threads: every callback runs on the network thread (INetwork); src/app brings it back to the
// UI thread (UiDispatcher). The UI never waits for the network.

#include "hurbex/core/Game.h"
#include "hurbex/core/ports/INetwork.h"

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace hurbex {

// The two kinds of pictures of a game the window lets the player change.
enum class VisualKind : std::uint8_t { Cover, Banner };

struct GalleryPicture {
    std::string thumbUrl; // the small picture, shown in the list
    std::string url;      // the full picture, downloaded only when chosen
    int width = 0;
    int height = 0;
};

struct GalleryPage {
    int page = 0;
    bool hasMore = false; // a next page may exist
    std::vector<GalleryPicture> pictures;
};

// How a page request ended.
enum class GalleryStatus : std::uint8_t {
    Ok,      // the page (possibly empty: SteamGridDB has nothing for this game)
    Offline, // no network: nothing was asked
    Failed,  // the server answered with an error (busy, limit reached…): asked again later
};

// The server's answer, read without the network (tested). Only https pictures are kept; anything
// that is not such an answer gives nothing.
[[nodiscard]] std::optional<GalleryPage> parseGallery(const std::string& json);

// What GalleryService needs from the rest of Hurbex (given by src/app).
struct GalleryLinks {
    std::string endpoint; // https://<project>.supabase.co/functions/v1/visuals; empty = offline only
    std::string anonKey;  // public key of the project (may ship in the app)
    std::string language = "en";
    // Turns a downloaded picture into a small TGA (WicCoverImages::makeThumbnail). Slow: it runs
    // on the network thread, never on the UI thread.
    std::function<bool(const std::filesystem::path& picture, const std::filesystem::path& target, VisualKind kind)>
        makeThumbnail;
    // Keeps a downloaded full picture as the player's choice (CoverService::importCover or
    // importChosenBanner). False when it cannot be read: the previous picture stays.
    std::function<bool(const GameId& id, VisualKind kind, const std::filesystem::path& picture)> saveChoice;
};

class GalleryService {
public:
    // `folder`: the gallery's own temporary folder (small pictures and downloads), emptied by
    // clearThumbnails().
    GalleryService(INetwork& network, GalleryLinks links, std::filesystem::path folder);

    // One page of the gallery of `game` for this kind. `searchName`: the name found by the store
    // or the folder (not the player's own name), used when SteamGridDB has no Steam id.
    void page(const Game& game, const std::string& searchName, VisualKind kind, int page,
              std::function<void(GalleryStatus, GalleryPage)> done);

    // Downloads the small pictures one after the other; `each(index, file)` is called for each
    // of them (`file` empty when it could not be downloaded or read). Stops at the first call of
    // stopThumbnails() made after it started.
    void thumbnails(std::vector<GalleryPicture> pictures, VisualKind kind,
                    std::function<void(std::size_t index, std::optional<std::filesystem::path> file)> each);
    // Stops every chain of thumbnails() in progress (the window was closed or changed page).
    void stopThumbnails() { ++thumbnailRun_; }
    // Deletes the small pictures and the downloads left in the gallery's folder. Call it when the
    // window is closed and the screen no longer shows them.
    void clearThumbnails();

    // Downloads the full picture and keeps it as the player's choice. done(true) once it is the
    // game's picture; done(false) when it could not be downloaded or read (the previous picture
    // stays), or when a later choice for the same game and kind replaced it.
    void choose(const GameId& id, VisualKind kind, const GalleryPicture& picture, std::function<void(bool)> done);

    [[nodiscard]] std::string pageUrl(const Game& game, const std::string& searchName, VisualKind kind, int page) const;

private:
    void nextThumbnail(std::uint64_t run, std::shared_ptr<std::vector<GalleryPicture>> pictures, std::size_t index,
                       VisualKind kind,
                       std::function<void(std::size_t, std::optional<std::filesystem::path>)> each);
    [[nodiscard]] std::filesystem::path newFile(const char* prefix, const char* extension);

    INetwork& network_;
    GalleryLinks links_;
    std::filesystem::path folder_;
    std::atomic<std::uint64_t> thumbnailRun_{0}; // a new number stops the chains started before
    std::atomic<std::uint64_t> files_{0};        // a new name for every file (the screen keeps pictures by name)
    std::mutex choicesMutex_;
    std::map<std::string, std::uint64_t> lastChoice_; // "<kind>|<game id>" -> number of its last click
    std::uint64_t choices_ = 0;                        // under choicesMutex_
};

} // namespace hurbex
