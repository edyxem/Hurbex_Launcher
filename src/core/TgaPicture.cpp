#include "hurbex/core/TgaPicture.h"

#include <algorithm>
#include <fstream>
#include <system_error>

namespace hurbex {

std::optional<TgaPicture> readTga(const std::filesystem::path& file) {
    // The size first: a broken header must not make Hurbex reserve gigabytes.
    std::error_code ec;
    const auto size = std::filesystem::file_size(file, ec);
    std::ifstream in(file, std::ios::binary);
    std::array<std::uint8_t, 18> header{};
    if (ec || !in.read(reinterpret_cast<char*>(header.data()), static_cast<std::streamsize>(header.size()))) {
        return std::nullopt;
    }
    if (header[2] != 2 || header[16] != 32) { // uncompressed colour, 32 bits per pixel
        return std::nullopt;
    }
    TgaPicture picture;
    picture.width = header[12] | (header[13] << 8);
    picture.height = header[14] | (header[15] << 8);
    picture.layout = header[17];
    const std::size_t bytes = static_cast<std::size_t>(picture.width) * picture.height * 4;
    if (bytes == 0 || size < header.size() + bytes) {
        return std::nullopt;
    }
    picture.bgra.resize(bytes);
    if (!in.read(reinterpret_cast<char*>(picture.bgra.data()), static_cast<std::streamsize>(bytes))) {
        return std::nullopt;
    }
    return picture;
}

TgaPicture rowsFromTop(TgaPicture picture) {
    if (picture.fromTop()) {
        return picture;
    }
    const auto row = static_cast<std::ptrdiff_t>(picture.width) * 4;
    for (int top = 0, bottom = picture.height - 1; top < bottom; ++top, --bottom) {
        std::swap_ranges(picture.bgra.begin() + row * top, picture.bgra.begin() + row * (top + 1),
                         picture.bgra.begin() + row * bottom);
    }
    picture.layout |= 0x20;
    return picture;
}

std::array<std::uint8_t, 18> tgaHeader(int width, int height, std::uint8_t layout) {
    std::array<std::uint8_t, 18> header{};
    header[2] = 2; // uncompressed colour
    header[12] = static_cast<std::uint8_t>(width & 0xff);
    header[13] = static_cast<std::uint8_t>((width >> 8) & 0xff);
    header[14] = static_cast<std::uint8_t>(height & 0xff);
    header[15] = static_cast<std::uint8_t>((height >> 8) & 0xff);
    header[16] = 32; // bits per pixel
    header[17] = layout;
    return header;
}

bool writeTga(const std::filesystem::path& file, const TgaPicture& picture) {
    const auto header = tgaHeader(picture.width, picture.height, picture.layout);
    std::ofstream out(file, std::ios::binary);
    out.write(reinterpret_cast<const char*>(header.data()), static_cast<std::streamsize>(header.size()));
    out.write(reinterpret_cast<const char*>(picture.bgra.data()), static_cast<std::streamsize>(picture.bgra.size()));
    return static_cast<bool>(out);
}

} // namespace hurbex
