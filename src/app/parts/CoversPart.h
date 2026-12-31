#pragma once
// The pictures and the texts of the games: covers, banners, tints and reflections kept on this PC
// (CoverService), what is found online (MetadataService), and the other pictures the player can
// choose from (GalleryService).

#include "Shell.h"
#include "hurbex/adapters/WicImageDecoder.h"
#include "hurbex/adapters/WinHttpNetwork.h"
#include "hurbex/library/CoverService.h"
#include "hurbex/metadata/GalleryService.h"
#include "hurbex/metadata/MetadataService.h"
#include "hurbex/ui/CoverRetry.h"
#include "hurbex/ui/GameInfo.h"

#include <atomic>
#include <map>
#include <memory>
#include <set>
#include <thread>

namespace hurbex {

class TranslatingSystemInterface;

// A picture file as the screens want it: its path in UTF-8, empty when there is none.
[[nodiscard]] std::string pathText(const std::optional<std::filesystem::path>& file);

class CoversPart {
  public:
    CoversPart(const Shell& shell, const OnlineConfig& online);
    CoversPart(const CoversPart&) = delete;
    CoversPart& operator=(const CoversPart&) = delete;

    // Looks online for what is missing, now and after every scan; brings the old covers up to date.
    void start();
    // Asks for the covers and details of the games that have none, when the player allows it.
    void fetch();
    // RmlUi could not read a cover: `showAgain` is called a moment later (UI thread).
    void retryUnreadable(TranslatingSystemInterface& system, std::function<void()> showAgain);
    // The player's own picture for a game: its cover, its banner or the background of Home.
    bool importPicture(const GameId& id, VisualKind kind, const std::filesystem::path& picture);

    // What the screens ask about a game: they keep a copy of these functions.
    std::function<std::string(const GameId&)> coverOf;
    std::function<std::optional<Rgb>(const GameId&)> tintOf; // the colour of its backgrounds (CoverTint.h)
    std::function<GameInfo(const GameId&)> infoOf;
    // The softened cover (CoverService::soft), made in the background the first time: `made` is
    // then called (UI thread), to ask again.
    [[nodiscard]] std::string softCoverOf(const GameId& id, std::function<void()> made);

  private:
    const Shell& shell_;
    WicCoverImages images_;
    // A cover the screen could not read (file busy for a moment) is asked for again a little
    // later, under a slightly different name (CoverRetry.h): otherwise its card stays empty.
    CoverRetry retry_;
    bool retryPending_ = false;
    // What was found online, kept in memory (the database is read once per game); emptied when a
    // new answer arrives.
    std::map<GameId, GameInfo> infos_;
    std::set<GameId> softAsked_; // once per game while Hurbex runs
    std::atomic<bool> refreshPending_{false};
    std::atomic<int> fetchesLeft_{0};

    [[nodiscard]] GameInfo readInfo(const GameId& id);
    void showLeft(int left);
    void updateOldCovers();

  public:
    CoverService covers;
    WinHttpNetwork network; // has its own thread; also used by the updates
    MetadataService metadata;
    GalleryService gallery;

  private:
    // The wait before asking for a cover again has its own small thread: the worker queue must not
    // be blocked for 15 s. Stopped at once when Hurbex closes.
    std::jthread retryTimer_;
};

} // namespace hurbex
