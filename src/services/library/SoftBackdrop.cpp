#include "hurbex/library/SoftBackdrop.h"

#include "hurbex/core/TgaPicture.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace hurbex {

std::vector<std::uint8_t> shrinkMiddle(std::span<const std::uint8_t> pixels, int width, int height, int outWidth,
                                       int outHeight) {
    std::vector<std::uint8_t> out(static_cast<std::size_t>(outWidth) * outHeight * 4, 0);
    if (width <= 0 || height <= 0 || outWidth <= 0 || outHeight <= 0 ||
        pixels.size() < static_cast<std::size_t>(width) * height * 4) {
        return out;
    }
    // The middle part with the shape of the result: full width of a tall picture, full height of a wide one.
    const double shape = static_cast<double>(outWidth) / outHeight;
    int cropWidth = width;
    int cropHeight = height;
    if (static_cast<double>(width) / height > shape) {
        cropWidth = std::max(1, static_cast<int>(std::lround(height * shape)));
    } else {
        cropHeight = std::max(1, static_cast<int>(std::lround(width / shape)));
    }
    const int left = (width - cropWidth) / 2;
    const int top = (height - cropHeight) / 2;
    for (int oy = 0; oy < outHeight; ++oy) {
        const int y0 = top + oy * cropHeight / outHeight;
        const int y1 = std::max(y0 + 1, top + (oy + 1) * cropHeight / outHeight);
        for (int ox = 0; ox < outWidth; ++ox) {
            const int x0 = left + ox * cropWidth / outWidth;
            const int x1 = std::max(x0 + 1, left + (ox + 1) * cropWidth / outWidth);
            std::array<std::uint64_t, 3> sum{};
            std::uint64_t count = 0;
            for (int y = y0; y < y1 && y < height; ++y) {
                for (int x = x0; x < x1 && x < width; ++x) {
                    const std::size_t i = (static_cast<std::size_t>(y) * width + x) * 4;
                    if (pixels[i + 3] < 128) {
                        continue; // see-through: a rounded corner, not part of the picture
                    }
                    sum[0] += pixels[i];
                    sum[1] += pixels[i + 1];
                    sum[2] += pixels[i + 2];
                    ++count;
                }
            }
            const std::size_t o = (static_cast<std::size_t>(oy) * outWidth + ox) * 4;
            for (std::size_t c = 0; c < 3 && count > 0; ++c) {
                out[o + c] = static_cast<std::uint8_t>(sum[c] / count);
            }
            out[o + 3] = 255;
        }
    }
    return out;
}

namespace {

// One box blur along a line of `count` pixels, `step` bytes apart from `start`.
void blurLine(std::vector<std::uint8_t>& pixels, std::size_t start, std::size_t step, int count, int radius,
              std::vector<std::uint8_t>& line) {
    line.resize(static_cast<std::size_t>(count) * 3);
    for (int i = 0; i < count; ++i) {
        for (std::size_t c = 0; c < 3; ++c) {
            line[static_cast<std::size_t>(i) * 3 + c] = pixels[start + static_cast<std::size_t>(i) * step + c];
        }
    }
    const int width = 2 * radius + 1;
    for (std::size_t c = 0; c < 3; ++c) {
        int sum = 0;
        for (int k = -radius; k <= radius; ++k) {
            sum += line[static_cast<std::size_t>(std::clamp(k, 0, count - 1)) * 3 + c];
        }
        for (int i = 0; i < count; ++i) {
            pixels[start + static_cast<std::size_t>(i) * step + c] = static_cast<std::uint8_t>((sum + width / 2) / width);
            const int leaving = std::clamp(i - radius, 0, count - 1);
            const int coming = std::clamp(i + radius + 1, 0, count - 1);
            sum += line[static_cast<std::size_t>(coming) * 3 + c] - line[static_cast<std::size_t>(leaving) * 3 + c];
        }
    }
}

} // namespace

void boxBlur(std::vector<std::uint8_t>& pixels, int width, int height, int radius, int passes) {
    if (width <= 0 || height <= 0 || radius <= 0 || pixels.size() < static_cast<std::size_t>(width) * height * 4) {
        return;
    }
    std::vector<std::uint8_t> line;
    for (int pass = 0; pass < passes; ++pass) {
        for (int y = 0; y < height; ++y) {
            blurLine(pixels, static_cast<std::size_t>(y) * width * 4, 4, width, radius, line);
        }
        for (int x = 0; x < width; ++x) {
            blurLine(pixels, static_cast<std::size_t>(x) * 4, static_cast<std::size_t>(width) * 4, height, radius, line);
        }
    }
}

bool makeSoftBackdrop(const std::filesystem::path& coverTga, const std::filesystem::path& target) {
    const auto cover = readTga(coverTga);
    if (!cover) {
        return false;
    }
    // Same byte order in and out (blue, green, red, alpha): the average does not care.
    auto soft = shrinkMiddle(cover->bgra, cover->width, cover->height, kSoftWidth, kSoftHeight);
    boxBlur(soft, kSoftWidth, kSoftHeight, kSoftBlurRadius, 3);
    // The rows stay in the order of the cover.
    return writeTga(target, {.width = kSoftWidth, .height = kSoftHeight, .layout = cover->layout, .bgra = std::move(soft)});
}

} // namespace hurbex
