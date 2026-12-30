#pragma once
// Port: makes the round profile photos. Implemented by src/adapters/images (WicPhotoImages).
// Slow (disk): never call it on the UI thread.

#include <filesystem>

namespace hurbex {

class IPhotoImages {
public:
    virtual ~IPhotoImages() = default;

    // Reads `picture` (PNG, JPEG, BMP, GIF, TIFF…), keeps its middle square, the right way up, and
    // writes a small JPEG drawn again: nothing else of the first file is in it (place, date…).
    virtual bool makePhoto(const std::filesystem::path& picture, const std::filesystem::path& jpeg) = 0;

    // That JPEG, or the one of a friend, cut into a disc of `size` pixels that Hurbex can draw.
    // False for anything that is not a small picture: a friend's file is never trusted.
    virtual bool makeRound(const std::filesystem::path& jpeg, const std::filesystem::path& round, int size) = 0;
};

} // namespace hurbex
