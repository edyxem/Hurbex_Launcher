#include "hurbex/library/CoverReflection.h"

#include "hurbex/core/TgaPicture.h"

#include <algorithm>
#include <cmath>

namespace hurbex {

std::vector<std::uint8_t> mirrorFade(std::span<const std::uint8_t> pixels, int width, int height, int rows) {
    rows = std::min(rows, height);
    const int outWidth = width / 2;
    const int outHeight = rows / 2;
    std::vector<std::uint8_t> out(static_cast<std::size_t>(std::max(outWidth, 0)) * std::max(outHeight, 0) * 4, 0);
    if (outWidth <= 0 || outHeight <= 0 || pixels.size() < static_cast<std::size_t>(width) * height * 4) {
        return out;
    }
    const double fadeRows = kReflectionFadeEnd * outHeight;
    for (int oy = 0; oy < outHeight; ++oy) {
        // Row oy of the reflection: the picture's rows counted from its bottom.
        const int y0 = height - 1 - 2 * oy;
        const int y1 = y0 - 1;
        const double fade = std::clamp(1.0 - (oy + 0.5) / fadeRows, 0.0, 1.0);
        for (int ox = 0; ox < outWidth; ++ox) {
            std::array<unsigned, 4> sum{};
            for (const int y : {y0, y1}) {
                for (const int x : {2 * ox, 2 * ox + 1}) {
                    const std::size_t i = (static_cast<std::size_t>(y) * width + x) * 4;
                    for (std::size_t c = 0; c < 4; ++c) {
                        sum[c] += pixels[i + c];
                    }
                }
            }
            const std::size_t o = (static_cast<std::size_t>(oy) * outWidth + ox) * 4;
            for (std::size_t c = 0; c < 3; ++c) {
                out[o + c] = static_cast<std::uint8_t>(sum[c] / 4);
            }
            out[o + 3] = static_cast<std::uint8_t>(std::lround(sum[3] / 4.0 * fade));
        }
    }
    return out;
}

bool makeCoverReflection(const std::filesystem::path& coverTga, const std::filesystem::path& target) {
    const auto file = readTga(coverTga);
    if (!file || file->width < 2 || file->height < 2) {
        return false;
    }
    const auto [width, height, layout, pixels] = rowsFromTop(*file);
    const int rows = static_cast<int>(std::lround(height * kReflectionShare));
    return writeTga(target, {.width = width / 2, .height = rows / 2, .bgra = mirrorFade(pixels, width, height, rows)});
}

} // namespace hurbex
