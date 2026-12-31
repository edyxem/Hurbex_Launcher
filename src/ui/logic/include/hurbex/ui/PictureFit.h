#pragma once
// Which part of a picture is seen in a box it must fill entirely without being squashed: its
// middle, as `background-size: cover` does on a web page. No RmlUi here (unit-tested); used by
// RoundedPicture.h.

namespace hurbex {

// In a graphics card a picture goes from 0 to 1 in both directions, whatever its size. The point of
// the box x pixels from its left edge shows the point left + x * perPixelX of the picture.
struct PictureFit {
    float left = 0, top = 0;
    float perPixelX = 0, perPixelY = 0;
};

[[nodiscard]] PictureFit coverFit(float pictureWidth, float pictureHeight, float boxWidth, float boxHeight);

} // namespace hurbex
