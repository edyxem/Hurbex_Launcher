#pragma once
// Moving the focus with a controller on the screens that have no arrow keys of their own
// (Settings, Statistics, Profile, game page…): the next control is the nearest one in the
// direction pushed, from the places of the controls on the screen. Pure logic, tested.
// From the work of Lamine10x in his fork of Hurbex.

#include <cstddef>
#include <optional>
#include <span>

namespace hurbex {

enum class FocusDirection { Up, Down, Left, Right };

struct FocusRect {
    float left = 0.0f;
    float top = 0.0f;
    float width = 0.0f;
    float height = 0.0f;
};

// The control to focus among `items`. Nothing focused yet: the top-left one. Nothing in that
// direction: none (the focus stays).
[[nodiscard]] std::optional<std::size_t> nextFocusTarget(std::span<const FocusRect> items,
                                                         std::optional<std::size_t> current, FocusDirection direction);

} // namespace hurbex
