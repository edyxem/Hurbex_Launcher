#pragma once
// Pictures read with WIC (Windows Imaging Component, part of Windows) and written as
// uncompressed TGA, the only format the RmlUi DX11 backend reads.
// Used for the covers chosen by the player (WicCoverImages implements the core port).

#include "hurbex/core/ports/ICoverImages.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <vector>

namespace hurbex {

struct DecodedImage {
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> rgba; // 8-bit RGBA pixels, row by row from the top, straight alpha
};

// A rectangle of a picture, in pixels.
struct CropRect {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
};

// The largest middle part of a `width` × `height` picture that has the shape `ratio`
// (width / height): a wide picture loses its sides, a tall one its top and bottom.
[[nodiscard]] CropRect centreCrop(int width, int height, double ratio);

// The bytes of an uncompressed 32-bit TGA file of this image (rows from the top).
[[nodiscard]] std::vector<std::uint8_t> encodeTga(const DecodedImage& image);

// Makes the four corners transparent, rounded with this radius in pixels (soft edge): RmlUi
// draws a picture as a plain rectangle, it does not cut it to the card's rounded corners.
void roundCorners(DecodedImage& image, float radius);

// The same on a TGA file made by encodeTga (covers made before corners were rounded).
// False when the file is not such a TGA.
bool roundTgaCorners(const std::filesystem::path& file, float radius);

class WicImageDecoder {
public:
    // Reads the picture, keeps its middle part with the shape width:height and scales it to
    // exactly width × height. Nothing when the file is not a picture WIC can read.
    std::optional<DecodedImage> decodeCropped(const std::filesystem::path& file, int width, int height);
};

// The core port: picture -> 400 × 560 cover (5:7), or 1240 × 400 banner (31:10) -> TGA file.
class WicCoverImages final : public ICoverImages {
public:
    bool makeCover(const std::filesystem::path& picture, const std::filesystem::path& target) override;
    bool makeBanner(const std::filesystem::path& picture, const std::filesystem::path& target) override;
    // A small picture for a list (the gallery of the "Edit the visuals" window): the middle of
    // `picture` with the shape width:height, scaled down, square corners, as a TGA file.
    // False when the picture cannot be read or the file cannot be written.
    static bool makeThumbnail(const std::filesystem::path& picture, const std::filesystem::path& target, int width,
                              int height);

    static constexpr int kWidth = 400;
    static constexpr int kHeight = 560;
    static constexpr float kCornerRadius = 28.0F; // the cards' 16 dp radius at 250 dp, scaled to 400 px
    static constexpr int kBannerWidth = 1240;  // wide enough for a full-width band on a big screen
    static constexpr int kBannerHeight = 400;
};

} // namespace hurbex
