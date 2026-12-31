#pragma once
// The picture files Hurbex makes for itself (covers, banners, reflections, photos): uncompressed
// 32-bit TGA, the format RmlUi reads. A header of 18 bytes, then 4 bytes per pixel:
// blue, green, red, alpha.

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <vector>

namespace hurbex {

// Byte 17 of the header: 8 bits of alpha, rows from the top. What Hurbex writes.
inline constexpr std::uint8_t kTgaFromTop = 0x28;

struct TgaPicture {
    int width = 0;
    int height = 0;
    std::uint8_t layout = kTgaFromTop; // byte 17 of the header, as found
    std::vector<std::uint8_t> bgra;    // the pixels, rows in the order of the file

    [[nodiscard]] bool fromTop() const { return (layout & 0x20) != 0; }
};

// Nothing when the file is missing, cut short, or not an uncompressed 32-bit TGA.
[[nodiscard]] std::optional<TgaPicture> readTga(const std::filesystem::path& file);

// The same picture with its rows from the top, whatever the order of the file.
[[nodiscard]] TgaPicture rowsFromTop(TgaPicture picture);

[[nodiscard]] std::array<std::uint8_t, 18> tgaHeader(int width, int height, std::uint8_t layout = kTgaFromTop);

// False when the disk refuses it.
[[nodiscard]] bool writeTga(const std::filesystem::path& file, const TgaPicture& picture);

} // namespace hurbex
