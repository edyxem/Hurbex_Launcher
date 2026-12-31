#include "hurbex/library/CoverTint.h"

#include "hurbex/core/TgaPicture.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <format>
#include <utility>
#include <vector>

namespace hurbex {
namespace {

constexpr int kSlices = 36; // hue slices of 10 degrees

// Sums of one hue slice: the weight of its votes, and the weighted colour of its pixels.
struct Slice {
    double weight = 0.0;
    double r = 0.0;
    double g = 0.0;
    double b = 0.0;
};

std::uint8_t toByte(double value) { return static_cast<std::uint8_t>(std::clamp(std::lround(value), 0L, 255L)); }

} // namespace

std::optional<Tint> dominantTint(std::span<const std::uint8_t> rgba, int width, int height) {
    if (width <= 0 || height <= 0 || rgba.size() < static_cast<std::size_t>(width) * height * 4) {
        return std::nullopt;
    }
    std::array<Slice, kSlices> slices{};
    double allR = 0.0;
    double allG = 0.0;
    double allB = 0.0;
    std::size_t opaque = 0;
    double vividWeight = 0.0;
    const std::size_t count = static_cast<std::size_t>(width) * height;
    for (std::size_t i = 0; i < count; ++i) {
        const std::uint8_t* p = &rgba[i * 4];
        if (p[3] < 200) {
            continue; // the rounded corners, or a transparent picture
        }
        ++opaque;
        allR += p[0];
        allG += p[1];
        allB += p[2];
        const double r = p[0] / 255.0;
        const double g = p[1] / 255.0;
        const double b = p[2] / 255.0;
        const double max = std::max({r, g, b});
        const double min = std::min({r, g, b});
        const double chroma = max - min;
        const double saturation = max > 0.0 ? chroma / max : 0.0;
        if (saturation < 0.2 || max < 0.2) {
            continue; // grey, black or too dark: no vote
        }
        double hue = 0.0; // 0 to 360
        if (max == r) {
            hue = 60.0 * std::fmod((g - b) / chroma + 6.0, 6.0);
        } else if (max == g) {
            hue = 60.0 * ((b - r) / chroma + 2.0);
        } else {
            hue = 60.0 * ((r - g) / chroma + 4.0);
        }
        const double weight = saturation * saturation * max; // the more vivid, the louder the vote
        Slice& slice = slices[static_cast<std::size_t>(hue / 10.0) % kSlices];
        slice.weight += weight;
        slice.r += p[0] * weight;
        slice.g += p[1] * weight;
        slice.b += p[2] * weight;
        vividWeight += weight;
    }
    if (opaque == 0) {
        return std::nullopt;
    }
    // Almost no colour: the average grey of the picture.
    if (vividWeight < 0.02 * static_cast<double>(opaque)) {
        const double n = static_cast<double>(opaque);
        return Tint{toByte(allR / n), toByte(allG / n), toByte(allB / n)};
    }
    // The winning slice, counted with its two neighbours (a hue on the edge of two slices).
    const auto around = [&slices](int i, auto&& field) {
        const auto at = [&slices](int k) -> const Slice& { return slices[static_cast<std::size_t>((k + kSlices) % kSlices)]; };
        return field(at(i - 1)) + field(at(i)) + field(at(i + 1));
    };
    const auto weightOf = [](const Slice& s) { return s.weight; };
    int best = 0;
    for (int i = 1; i < kSlices; ++i) {
        if (around(i, weightOf) > around(best, weightOf)) {
            best = i;
        }
    }
    const double total = around(best, weightOf);
    return Tint{toByte(around(best, [](const Slice& s) { return s.r; }) / total),
                toByte(around(best, [](const Slice& s) { return s.g; }) / total),
                toByte(around(best, [](const Slice& s) { return s.b; }) / total)};
}

std::optional<Tint> tintOfTgaFile(const std::filesystem::path& file) {
    auto picture = readTga(file);
    if (!picture) {
        return std::nullopt;
    }
    auto& rgba = picture->bgra; // the row order does not matter for a tint
    for (std::size_t i = 0; i < rgba.size(); i += 4) {
        std::swap(rgba[i], rgba[i + 2]); // blue, green, red, alpha -> red, green, blue, alpha
    }
    return dominantTint(rgba, picture->width, picture->height);
}

std::string tintToText(Tint tint) { return std::format("#{:02x}{:02x}{:02x}", tint.r, tint.g, tint.b); }

std::optional<Tint> tintFromText(std::string_view text) {
    if (text.size() != 7 || text[0] != '#') {
        return std::nullopt;
    }
    std::array<std::uint8_t, 3> parts{};
    for (std::size_t i = 0; i < 3; ++i) {
        const char* first = text.data() + 1 + i * 2;
        unsigned value = 0;
        const auto [end, error] = std::from_chars(first, first + 2, value, 16);
        if (error != std::errc() || end != first + 2) {
            return std::nullopt;
        }
        parts[i] = static_cast<std::uint8_t>(value);
    }
    return Tint{parts[0], parts[1], parts[2]};
}

} // namespace hurbex
