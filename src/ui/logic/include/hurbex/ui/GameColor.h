#pragma once
// Per-game colour: every game gets its own stable colour, computed from its id.
//
// Hurbex is black and white; the only colour comes from the games. Until real
// cover art is downloaded (week 5), each card shows a gradient of this colour
// and the ambient background takes the colour of the selected game.
//
// "Stable" means: the same id always gives the same colour, on every PC and at
// every launch (no randomness, no dependency on the order of the games).
// This file has no RmlUi or Windows dependency, so it is unit-tested.

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace hurbex {

struct Rgb {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
    friend bool operator==(const Rgb&, const Rgb&) = default;
};

struct GameColors {
    Rgb accent; // lighter colour (top of the card, ambient glow)
    Rgb deep;   // dark colour (bottom of the card)
    friend bool operator==(const GameColors&, const GameColors&) = default;
};

// FNV-1a 32-bit hash: small, fast and identical on every compiler.
[[nodiscard]] std::uint32_t stableHash(std::string_view text);

// Converts a colour from HSL (hue 0-360, saturation and lightness 0-1) to RGB.
[[nodiscard]] Rgb hslToRgb(double hue, double saturation, double lightness);

// The two colours of a game, derived from its id ("steam:570").
[[nodiscard]] GameColors gameColors(std::string_view gameId);

// The two colours of a game whose cover has a tint (CoverTint.h): same hue as the cover, a bit
// calmer, at the same lightness as gameColors() so the text stays readable.
[[nodiscard]] GameColors tintColors(Rgb tint);

// The colours to paint for a game: from its cover's tint when it has one, else from its id.
[[nodiscard]] GameColors colorsFor(std::string_view gameId, const std::optional<Rgb>& tint);

// "#rrggbb", the format RCSS understands.
[[nodiscard]] std::string toHex(Rgb colour);

// A picture file as RCSS and RmlUi's texture list name it: forward slashes ("C:/covers/a.tga").
// Rml::ReleaseTexture() needs this exact name to free the picture.
[[nodiscard]] std::string rcssPicturePath(std::string fileUtf8);

// RCSS decorator drawing a picture file over the whole box, cropped to fill it ("cover" fit).
[[nodiscard]] std::string pictureDecorator(const std::string& fileUtf8);

// RCSS decorator of a card: the game's colour gradient, or its cover file when the player
// chose one (`coverUtf8` not empty), drawn to fill the card ("cover" fit), path in quotes.
[[nodiscard]] std::string cardDecorator(std::string_view gameId, const std::string& coverUtf8);

// RCSS decorator of the picture behind Home. A JPEG is a sharp copy made for it (2:1, its bottom
// faded to black, ICoverImages::makeBackdrop): as wide as the window, at its top ("contain"),
// black under it (home.rcss). Any other file (the cover softened, an older banner): fills it.
[[nodiscard]] std::string backdropDecorator(const std::string& fileUtf8);
// True for such a sharp copy: drawn across the window's width only, the rest left black.
[[nodiscard]] bool backdropFillsWidth(const std::string& fileUtf8);

// RCSS decorator of a card's reflection on the floor (mockup screen Main): with a cover, its
// reflection drawn in advance (`reflectionUtf8`, CoverReflection.h: upside down, already fading
// out), or nothing while it is being made; without a cover, the game's dark colour fading out.
[[nodiscard]] std::string cardReflection(bool hasCover, const std::string& reflectionUtf8, const GameColors& colours);

// RCSS decorator of a game seen by its spine (Shelf view): the middle of its cover, under the
// game's dark colour where the name is written; without a cover, its two colours. The picture of
// the cover is the one of the open book, so it is read once only. The relief comes above, in one
// picture for every book (assets/images/game-spine.tga).
[[nodiscard]] std::string spineDecorator(const std::string& coverUtf8, const GameColors& colours);

// Perceived brightness 0-255 (used by the tests to check that "deep" is darker).
[[nodiscard]] double luminance(Rgb colour);

} // namespace hurbex
