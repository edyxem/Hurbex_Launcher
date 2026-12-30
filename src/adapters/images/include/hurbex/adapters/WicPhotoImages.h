#pragma once
// The profile photos made with WIC (Windows Imaging Component, part of Windows).

#include "hurbex/core/ports/IPhotoImages.h"

namespace hurbex {

class WicPhotoImages final : public IPhotoImages {
public:
    bool makePhoto(const std::filesystem::path& picture, const std::filesystem::path& jpeg) override;
    bool makeRound(const std::filesystem::path& jpeg, const std::filesystem::path& round, int size) override;

    static constexpr int kSide = 256;          // of the JPEG, in pixels
    static constexpr int kLargestSide = 1024;  // refused beyond: 40 KB can hide a gigantic picture
    static constexpr int kLargestFile = 40960; // bytes, as on the server (…_photos.sql)
};

} // namespace hurbex
