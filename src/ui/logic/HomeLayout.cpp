#include "hurbex/ui/HomeLayout.h"

#include <array>

namespace hurbex {
namespace {

constexpr std::array<std::pair<HomeLayout, std::string_view>, 3> kLayouts{{
    {HomeLayout::Carousel, "carousel"},
    {HomeLayout::Grid, "grid"},
    {HomeLayout::Row, "row"},
}};

} // namespace

HomeLayout nextHomeLayout(HomeLayout layout) {
    switch (layout) {
    case HomeLayout::Carousel: return HomeLayout::Grid;
    case HomeLayout::Grid: return HomeLayout::Row;
    case HomeLayout::Row: return HomeLayout::Carousel;
    }
    return HomeLayout::Carousel;
}

std::string_view homeLayoutKey(HomeLayout layout) {
    for (const auto& [value, key] : kLayouts) {
        if (value == layout) {
            return key;
        }
    }
    return "carousel";
}

std::optional<HomeLayout> homeLayoutFromKey(std::string_view key) {
    for (const auto& [value, name] : kLayouts) {
        if (name == key) {
            return value;
        }
    }
    return std::nullopt;
}

std::string backdropPicture(const std::string& banner, const std::string& cover) {
    return banner.empty() ? cover : banner;
}

} // namespace hurbex
