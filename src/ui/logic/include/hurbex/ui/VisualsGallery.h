#pragma once
// The rules of ONE gallery of the "Edit the visuals" window (F-FI-05): the other covers, or
// the other banners, of a game. Pure logic, no RmlUi and no network: the view-model
// (src/ui/VisualsViewModel) asks the network through GalleryService and gives the answers here;
// this class says what the window shows. Unit-tested (tests/test_visuals_gallery.cpp).
//
// Why numbers: answers arrive later, on another thread, possibly after the player closed the
// window or opened another game. Each opening of the gallery is a "session" (reset() makes a
// new one) and each page request gets a "token"; an answer that carries an old number is simply
// ignored. That is how a late answer never shows up in the wrong place.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace hurbex {

// One picture of the list.
struct GalleryTile {
    std::string thumbUrl; // the small picture on the internet
    std::string url;      // the full picture, downloaded only when chosen
    std::string file;     // the small picture on the PC (UTF-8), empty while it downloads
    bool broken = false;  // its small picture could not be downloaded or read
};

// What the list area shows.
enum class GalleryView : std::uint8_t {
    Loading, // the first page is on its way
    Pictures,
    Empty,   // SteamGridDB has nothing for this game
    Offline, // no network, nothing shown yet
    Failed,  // the server could not answer, nothing shown yet
};

// How a page request ended (the same three cases as GalleryStatus).
enum class PageResult : std::uint8_t { Ok, Offline, Failed };

// A page to ask for: its number, and the token its answer must carry.
struct PageAsk {
    std::uint64_t token = 0;
    int page = 0;
};

class VisualsGallery {
public:
    // A new game, or the window opened again: everything shown before is forgotten and every
    // answer still on its way is ignored from now on.
    void reset();

    // Asks for the next page (the first one after reset()). Empty when nothing must be asked:
    // a page is already on its way, or there is no next page.
    [[nodiscard]] std::optional<PageAsk> nextPage();
    // A page arrived. False (and nothing changes) for an old token. The new tiles are added
    // after those already shown; `firstIndex()` gives the index of the first new one.
    bool pageArrived(std::uint64_t token, PageResult result,
                     const std::vector<std::pair<std::string, std::string>>& pictures, bool hasMore);
    // The index, in tiles(), of the first tile of the last page that arrived.
    [[nodiscard]] std::size_t firstIndex() const { return firstNew_; }
    // A small picture arrived for tiles()[index] (`file` empty: it could not be made). False for
    // an old session (the small pictures of every page of this session are kept).
    bool thumbnailArrived(std::uint64_t session, std::size_t index, const std::string& file);
    // The current session: small pictures and choices carry it.
    [[nodiscard]] std::uint64_t session() const { return session_; }

    // The player clicked tiles()[index]: returns the URL to download, or empty when the tile
    // does not exist or has no picture. The last click is the one shown as "on its way".
    [[nodiscard]] std::optional<std::string> choose(std::size_t index);
    // The download of the picture from tiles()[index] ended. The tile is marked "chosen" only
    // when it worked, and it is still the last click of this session.
    void choiceDone(std::uint64_t session, std::size_t index, bool ok);
    // "Original cover / banner": no tile of the list is the game's picture any more.
    void forgetChosen() { chosen_.reset(); }

    [[nodiscard]] GalleryView view() const;
    [[nodiscard]] const std::vector<GalleryTile>& tiles() const { return tiles_; }
    [[nodiscard]] bool canLoadMore() const { return hasMore_ && !loading_; }
    [[nodiscard]] bool loading() const { return loading_; }
    // A later page could not be loaded (the pictures shown before stay).
    [[nodiscard]] bool moreFailed() const { return moreFailed_; }
    // The tile being downloaded after a click, and the last one that became the game's picture.
    [[nodiscard]] std::optional<std::size_t> pending() const { return pending_; }
    [[nodiscard]] std::optional<std::size_t> chosen() const { return chosen_; }

private:
    std::vector<GalleryTile> tiles_;
    std::uint64_t session_ = 0;
    std::uint64_t token_ = 0;
    int nextPage_ = 0;
    bool loading_ = false;
    bool hasMore_ = true; // until the first answer says otherwise
    bool moreFailed_ = false;
    std::optional<PageResult> firstResult_; // how the first page ended
    std::size_t firstNew_ = 0;
    std::optional<std::size_t> pending_;
    std::optional<std::size_t> chosen_;
};

} // namespace hurbex
