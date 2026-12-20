#pragma once
// The looks of a game: each cover with the Home background it was shown with. When the player
// leaves a cover for another one, the pair is kept; coming back to that cover brings its
// background back (CoverService). Kept in the database as text, one look per line, newest first.
//
// A cover is recognised by its content (a hash of its file), so the same picture chosen again
// from SteamGridDB or from the PC finds its background.
//
// No Windows, no RmlUi: unit-tested in tests/test_cover_looks.cpp.

#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace hurbex {

struct CoverLook {
    std::string key;          // hash of the cover's content
    std::string source;       // "banner", "cover", "picture" or "none" (BackdropSource)
    std::string coverFile;    // names in the covers folder: copies that belong to the look
    std::string backdropFile; // empty: nothing to keep ("cover", "none", or no banner yet)
    friend bool operator==(const CoverLook&, const CoverLook&) = default;
};

inline constexpr std::size_t kMaxLooks = 12; // per game; the oldest goes first

[[nodiscard]] std::string looksToText(const std::vector<CoverLook>& looks);
// Lines that are not a look are skipped, and so is a file name that would leave the folder.
[[nodiscard]] std::vector<CoverLook> looksFromText(std::string_view text);

// Puts `look` first, in place of the one with the same cover. Returns the looks that left the
// list (the one replaced, the oldest ones beyond kMaxLooks): their files can go.
std::vector<CoverLook> putLookFirst(std::vector<CoverLook>& looks, CoverLook look);

// The content of a file as a short text (64-bit FNV-1a); empty when it cannot be read.
[[nodiscard]] std::string coverKeyOf(const std::filesystem::path& file);

} // namespace hurbex
