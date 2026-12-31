#include "hurbex/ui/GameColor.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace hurbex {

std::uint32_t stableHash(std::string_view text) {
    std::uint32_t hash = 2166136261U; // FNV offset basis
    for (const char c : text) {
        hash ^= static_cast<std::uint8_t>(c);
        hash *= 16777619U; // FNV prime
    }
    return hash;
}

Rgb hslToRgb(double hue, double saturation, double lightness) {
    // Standard formula (CSS Color Module Level 3, "HSL colors").
    hue = std::fmod(std::fmod(hue, 360.0) + 360.0, 360.0);
    saturation = std::clamp(saturation, 0.0, 1.0);
    lightness = std::clamp(lightness, 0.0, 1.0);
    const double chroma = (1.0 - std::abs(2.0 * lightness - 1.0)) * saturation;
    const double sector = hue / 60.0;
    const double x = chroma * (1.0 - std::abs(std::fmod(sector, 2.0) - 1.0));
    double r = 0.0;
    double g = 0.0;
    double b = 0.0;
    if (sector < 1.0) {
        r = chroma;
        g = x;
    } else if (sector < 2.0) {
        r = x;
        g = chroma;
    } else if (sector < 3.0) {
        g = chroma;
        b = x;
    } else if (sector < 4.0) {
        g = x;
        b = chroma;
    } else if (sector < 5.0) {
        r = x;
        b = chroma;
    } else {
        r = chroma;
        b = x;
    }
    const double m = lightness - chroma / 2.0;
    const auto channel = [m](double v) { return static_cast<std::uint8_t>(std::lround((v + m) * 255.0)); };
    return Rgb{channel(r), channel(g), channel(b)};
}

GameColors gameColors(std::string_view gameId) {
    const std::uint32_t hash = stableHash(gameId);
    // Hue: anywhere on the colour wheel. Saturation stays low (0.30 to 0.44) so the
    // colours look calm and "muted", like in the mockup (mockup screen Main).
    const double hue = static_cast<double>(hash % 360U);
    const double saturation = 0.30 + static_cast<double>((hash >> 9U) % 15U) / 100.0;
    return GameColors{
        .accent = hslToRgb(hue, saturation, 0.42),
        .deep = hslToRgb(hue + 18.0, saturation, 0.11),
    };
}

GameColors tintColors(Rgb tint) {
    // RGB -> hue and saturation (HSL), then the same lightness as gameColors().
    const double r = tint.r / 255.0;
    const double g = tint.g / 255.0;
    const double b = tint.b / 255.0;
    const double max = std::max({r, g, b});
    const double min = std::min({r, g, b});
    const double chroma = max - min;
    double hue = 0.0;
    if (chroma > 0.0) {
        if (max == r) {
            hue = 60.0 * std::fmod((g - b) / chroma + 6.0, 6.0);
        } else if (max == g) {
            hue = 60.0 * ((b - r) / chroma + 2.0);
        } else {
            hue = 60.0 * ((r - g) / chroma + 4.0);
        }
    }
    const double lightness = (max + min) / 2.0;
    const double saturation =
        (lightness <= 0.0 || lightness >= 1.0) ? 0.0 : chroma / (1.0 - std::abs(2.0 * lightness - 1.0));
    // Clearly coloured, but never loud: at most 0.62 (the id colours stay between 0.30 and 0.44).
    const double calm = std::min(saturation, 0.62);
    return GameColors{
        .accent = hslToRgb(hue, calm, 0.42),
        .deep = hslToRgb(hue, calm, 0.11),
    };
}

GameColors colorsFor(std::string_view gameId, const std::optional<Rgb>& tint) {
    return tint ? tintColors(*tint) : gameColors(gameId);
}

std::string toHex(Rgb colour) { return std::format("#{:02x}{:02x}{:02x}", colour.r, colour.g, colour.b); }

std::string rcssPicturePath(std::string fileUtf8) {
    std::ranges::replace(fileUtf8, '\\', '/'); // RCSS reads forward slashes
    return fileUtf8;
}

std::string pictureDecorator(const std::string& fileUtf8) {
    return std::format("rounded-picture(\"{}\")", rcssPicturePath(fileUtf8));
}

bool backdropFillsWidth(const std::string& fileUtf8) {
    return fileUtf8.size() > 4 && (fileUtf8.ends_with(".jpg") || fileUtf8.ends_with(".JPG"));
}

std::string backdropDecorator(const std::string& fileUtf8) {
    const std::string path = rcssPicturePath(fileUtf8);
    return std::format("image(\"{}\" {})", path, backdropFillsWidth(path) ? "contain center top" : "cover");
}

std::string cardDecorator(std::string_view gameId, const std::string& coverUtf8) {
    if (!coverUtf8.empty()) {
        return pictureDecorator(coverUtf8);
    }
    const GameColors colours = gameColors(gameId);
    return std::format("linear-gradient(160deg, {} 0%, {} 100%)", toHex(colours.accent), toHex(colours.deep));
}

std::string cardReflection(bool hasCover, const std::string& reflectionUtf8, const GameColors& colours) {
    if (hasCover) {
        // The file has the reflection's own shape: it fills it.
        return reflectionUtf8.empty() ? std::string("none")
                                      : std::format("image(\"{}\" fill)", rcssPicturePath(reflectionUtf8));
    }
    const std::string deep = toHex(colours.deep);
    return std::format("vertical-gradient({}59 {}00)", deep, deep);
}

std::string spineDecorator(const std::string& coverUtf8, const GameColors& colours) {
    const std::string accent = toHex(colours.accent), deep = toHex(colours.deep);
    if (coverUtf8.empty()) {
        return std::format("linear-gradient(180deg, {0} 0%, {1} 55%, {0} 100%)", accent, deep);
    }
    // Both ends melt into the game's light colour.
    return std::format("linear-gradient(180deg, {0} 0%, {0}d8 12%, {1}b0 32%, {1}b0 68%, {0}d8 88%, {0} 100%), {2}",
                       accent, deep, pictureDecorator(coverUtf8));
}

double luminance(Rgb colour) { return 0.2126 * colour.r + 0.7152 * colour.g + 0.0722 * colour.b; }

} // namespace hurbex
