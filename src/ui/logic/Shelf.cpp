#include "hurbex/ui/Shelf.h"

#include <algorithm>
#include <array>
#include <span>

namespace hurbex {
namespace {
constexpr std::array<std::string_view, 3> kAllViews{"carousel", "grid", "shelf"};
constexpr std::span<const std::string_view> kViews = std::span(kAllViews).first(kShelfView ? 3 : 2);
constexpr float kSides = 12.0F; // left empty on each side of the books
} // namespace

std::string homeViewFrom(std::string_view saved) {
    const auto it = std::ranges::find(kViews, saved);
    return std::string(it == kViews.end() ? kViews.front() : *it);
}

std::string nextHomeView(std::string_view view) {
    const auto it = std::ranges::find(kViews, homeViewFrom(view));
    return std::string(it + 1 == kViews.end() ? kViews.front() : *(it + 1));
}

float shelfWidth(int count) {
    return count <= 0 ? 0.0F : static_cast<float>(count) * kBookStep - kBookGap + kBookOpen;
}

ShelfFit shelfFit(float stageWidth, float stageHeight) {
    if (stageWidth <= 0 || stageHeight <= 0) {
        return {};
    }
    const float wide = std::max(stageWidth - 2 * kSides, 1.0F);
    ShelfFit fit;
    // Bigger books in a big window, as long as kGoodBooks of them stand side by side; smaller than
    // drawn only when even kMinBooks do not fit, or when the window is low.
    const float bigger = std::max(wide / shelfWidth(kGoodBooks), std::min(1.0F, wide / shelfWidth(kMinBooks)));
    fit.scale = std::min({stageHeight / kShelfHeight, bigger, kMaxShelfScale});
    const int fits = static_cast<int>((wide / fit.scale - kBookOpen + kBookGap) / kBookStep + 0.001F);
    fit.room = std::clamp(fits, kMinBooks, kMaxBooks);
    return fit;
}

ShelfRange shelfRange(int selected, int total, int room) {
    const int count = std::clamp(total, 0, std::max(room, 1));
    const int first = std::clamp(selected - count / 2, 0, std::max(total - count, 0));
    return {first, count};
}

} // namespace hurbex
