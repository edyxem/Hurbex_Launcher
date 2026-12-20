#pragma once
// Port: turns a picture chosen by the player into a cover file that Hurbex can draw.
// Implemented by src/adapters/images (WIC, part of Windows, then an uncompressed TGA file, or a
// JPEG file for the pictures the size of a screen: the RmlUi DX11 backend reads both).

#include <filesystem>

namespace hurbex {

class ICoverImages {
public:
    virtual ~ICoverImages() = default;

    // Reads `picture` (PNG, JPEG, BMP, GIF, TIFF…), crops its middle to the 5:7 shape of a box
    // cover, scales it down and writes it to `target`. Returns false when the picture cannot be
    // read or the file cannot be written. Slow (disk): never call it on the UI thread.
    virtual bool makeCover(const std::filesystem::path& picture, const std::filesystem::path& target) = 0;

    // The same for a banner, the wide picture at the top of the profile: its middle is kept with
    // the 31:10 shape of a SteamGridDB "hero" (1920 x 620), scaled down, square corners.
    virtual bool makeBanner(const std::filesystem::path& picture, const std::filesystem::path& target) = 0;

    // A small 16:9 thumbnail of a capture (the hub of Home's Row view): its middle, 320 x 180.
    // By default (test doubles): a banner.
    virtual bool makeThumbnail(const std::filesystem::path& picture, const std::filesystem::path& target) {
        return makeBanner(picture, target);
    }
    // The picture behind Home: its middle with a 2:1 shape (wider than a screen: a banner keeps
    // more of its sides), scaled with care to the width of a big screen (sharp once drawn across
    // it), its bottom faded to black, written to `target`. The adapter writes a JPEG (a TGA that
    // size would weigh 7 MB). By default (test doubles): a banner.
    virtual bool makeBackdrop(const std::filesystem::path& picture, const std::filesystem::path& target) {
        return makeBanner(picture, target);
    }
};

} // namespace hurbex
