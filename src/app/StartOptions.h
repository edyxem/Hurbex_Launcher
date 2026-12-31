#pragma once
// How Hurbex was started: the words of its command line, read once.

#include "LibraryMode.h"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace hurbex {

struct StartOptions {
    // The hurbex:// link the player clicked (--link "<the link>", installer/hurbex.iss), or empty.
    // Any website can write that link: it is a text to check, never options.
    std::string openedLink;
    // Trials of the online part, in debug builds only (docs/development.md): several Hurbex on one
    // PC, each with its own data (--try-folder=aya), talking through a server of this PC
    // (--try-online=http://127.0.0.1:54400), with the live connection of another (server/, "npm run
    // trial": --try-live=http://127.0.0.1:54401).
    std::string trialFolder, trialServer, trialLive;
    // --demo: invented games. --showcase: well-known real games for the website screenshots
    // (docs/website-screenshots.md). --bench never touches the real library: the demo games, or with
    // --showcase the ones of the showcase (they have real pictures: the background is measured too).
    LibraryMode mode = LibraryMode::Real;
    bool bench = false; // --bench: the benchmark (Bench.h)
    bool windowed =
        false; // --windowed: a normal window of 1280 x 800 whatever the setting (benchmark comparisons)
    // --preview-update (with --demo): the "What's new" window and an offer of a version that does
    // not exist, to look at both without an update.
    bool previewUpdate = false;
    std::optional<std::size_t> demoFriends; // --friends=200 (with --demo): many friends, to try the screens

    // For the benchmark only.
    std::string benchView;               // --view=grid: Home as a grid or a shelf instead of the carousel
    std::optional<std::string> benchOut; // --bench-out=<folder>
    bool benchShort = false;             // --bench-short: to compare the memory of two versions quickly
    std::optional<int> benchAsleep;      // --bench-asleep=<seconds>: does it stay low in a long game?
};

[[nodiscard]] StartOptions readStartOptions(std::string_view commandLine);

} // namespace hurbex
