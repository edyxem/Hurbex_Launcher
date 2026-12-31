#include "hurbex/ui/PictureFit.h"

#include <algorithm>

namespace hurbex {

PictureFit coverFit(float pictureWidth, float pictureHeight, float boxWidth, float boxHeight) {
    if (pictureWidth <= 0 || pictureHeight <= 0 || boxWidth <= 0 || boxHeight <= 0) {
        return {};
    }
    // Enlarged just enough to reach both sides of the box; what goes past the edges is not seen.
    const float scale = std::max(boxWidth / pictureWidth, boxHeight / pictureHeight);
    const float shownWidth = pictureWidth * scale;
    const float shownHeight = pictureHeight * scale;
    return {.left = (shownWidth - boxWidth) / 2 / shownWidth,
            .top = (shownHeight - boxHeight) / 2 / shownHeight,
            .perPixelX = 1 / shownWidth,
            .perPixelY = 1 / shownHeight};
}

} // namespace hurbex
