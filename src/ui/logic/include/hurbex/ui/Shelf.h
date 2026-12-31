#pragma once
// The Shelf view of Home (F-BI-02): the games stand side by side like game cases, seen by their
// spines; only the selected one shows its cover. This file only does the arithmetic: how big the
// shelf is for a window, which games stand on it, and which view comes after another one.
//
// Sizes in dp, the same numbers as .bk in ui/styles/home.rcss: change both together.
//
// Pure logic, no RmlUi: tested in tests/test_shelf.cpp.

#include <string>
#include <string_view>

namespace hurbex {

// The switch of the Shelf view. Off since 2026-12-31, at the owner's request: no button, V skips it, a
// player who had chosen it gets the carousel. All its code stays; true brings it back.
inline constexpr bool kShelfView = false;

// The ways to show the games on Home, as they are kept in the settings. Anything else (an older or
// a newer Hurbex wrote it, or a view switched off) is the carousel.
[[nodiscard]] std::string homeViewFrom(std::string_view saved);
// The V key: carousel, grid, shelf when it is on, then the carousel again.
[[nodiscard]] std::string nextHomeView(std::string_view view);

inline constexpr float kBookStep = 52.0F;    // from one spine to the next (46 wide, 6 between two)
inline constexpr float kBookOpen = 194.0F;   // how much wider the open book is (240 instead of 46)
inline constexpr float kBookGap = 6.0F;
inline constexpr float kShelfHeight = 440.0F; // a book (336) and the room above and under it
inline constexpr float kMaxShelfScale = 1.45F;
inline constexpr int kMaxBooks = 24;          // places written in home.rcss
inline constexpr int kGoodBooks = 10;         // enough to look like a shelf
inline constexpr int kMinBooks = 3;

// How big the books are in a stage of width x height dp, and how many fit side by side.
struct ShelfFit {
    float scale = 1.0F;
    int room = kMinBooks;
};
[[nodiscard]] ShelfFit shelfFit(float stageWidth, float stageHeight);

// The books on the shelf: `count` games from number `first`. The selected one is in the middle,
// except near the two ends of the library, where the shelf stays full.
struct ShelfRange {
    int first = 0;
    int count = 0;
    friend bool operator==(const ShelfRange&, const ShelfRange&) = default;
};
[[nodiscard]] ShelfRange shelfRange(int selected, int total, int room);

// The width of `count` books side by side, one of them open.
[[nodiscard]] float shelfWidth(int count);

} // namespace hurbex
