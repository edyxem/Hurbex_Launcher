#pragma once
// The player's own captures of a game, shown in the hub of Home's Row view: read on the PC only,
// nothing goes online.
// - Steam: <Steam>\userdata\<account>\760\remote\<app id>\screenshots\*.jpg (F12 in a Steam game).
// - Xbox Game Bar (Win + Alt + Print Screen): <Videos>\Captures, the file name starts with the
//   game's window title.
// Slow (disk): never call it on the UI thread.

#include "hurbex/core/Game.h"
#include "hurbex/core/ports/ISystem.h"

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace hurbex {

struct CaptureFile {
    std::filesystem::path file;
    std::filesystem::file_time_type taken{};
};

// Where captures may be. Found once (registry), then reused for every game.
struct CaptureFolders {
    std::vector<std::filesystem::path> steamUserdata; // <Steam>\userdata\<account>, one per account
    std::filesystem::path gameBar;                    // <Videos>\Captures, empty when unknown
};

[[nodiscard]] CaptureFolders captureFolders(const ISystem& system);

// The captures of `game`, newest first.
[[nodiscard]] std::vector<CaptureFile> findCaptures(const Game& game, const CaptureFolders& folders);

// The folder to open for "see all the captures" of this game (empty when there is none).
[[nodiscard]] std::filesystem::path capturesFolder(const std::vector<CaptureFile>& found);

// "steam:208650" -> "208650"; nullopt for another store or an id that is not a number.
[[nodiscard]] std::optional<std::string> steamAppId(const GameId& id);

// Does a Game Bar file belong to this game? "Genshin Impact 2026-11-30 21-05-12.png" belongs to
// "Genshin Impact": its name, letters and digits only, case ignored, starts with the game's
// (3 of them at least, so that a very short name does not take every file).
[[nodiscard]] bool gameBarFileMatches(std::string_view fileName, std::string_view gameName);

} // namespace hurbex
