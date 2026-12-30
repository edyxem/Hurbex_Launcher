#include "hurbex/adapters/WicPhotoImages.h"

#include "hurbex/adapters/WicImageDecoder.h"

#include <algorithm>
#include <system_error>

namespace hurbex {

bool WicPhotoImages::makePhoto(const std::filesystem::path& picture, const std::filesystem::path& jpeg) {
    WicImageDecoder decoder;
    auto image = decoder.decodeCropped(picture, kSide, kSide, {.upright = true});
    if (!image) {
        return false;
    }
    // A JPEG has no transparency: what is see-through becomes dark grey.
    for (std::size_t i = 0; i < image->rgba.size(); i += 4) {
        const int alpha = image->rgba[i + 3];
        for (std::size_t c = 0; c < 3; ++c) {
            image->rgba[i + c] = static_cast<std::uint8_t>((image->rgba[i + c] * alpha + 0x26 * (255 - alpha)) / 255);
        }
        image->rgba[i + 3] = 255;
    }
    for (const float quality : {0.88F, 0.75F, 0.55F, 0.3F}) { // most photos weigh 15 to 25 KB at the first
        std::error_code ec;
        if (!writeJpeg(jpeg, *image, quality)) {
            return false;
        }
        if (std::filesystem::file_size(jpeg, ec) <= static_cast<std::uintmax_t>(kLargestFile) && !ec) {
            return true;
        }
    }
    return false;
}

bool WicPhotoImages::makeRound(const std::filesystem::path& jpeg, const std::filesystem::path& round, int size) {
    WicImageDecoder decoder;
    auto image = decoder.decodeCropped(jpeg, size, size, {.largestSide = kLargestSide});
    if (!image) {
        return false;
    }
    roundCorners(*image, static_cast<float>(size) / 2);
    return writeWhole(round, encodeTga(*image));
}

} // namespace hurbex
