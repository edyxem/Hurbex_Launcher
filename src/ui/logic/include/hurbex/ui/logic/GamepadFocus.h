#pragma once

#include <cstddef>
#include <cstdint>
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

[[nodiscard]] std::optional<std::size_t> nextFocusTarget(std::span<const FocusRect> items,
                                                         std::optional<std::size_t> current,
                                                         FocusDirection direction);

[[nodiscard]] bool isSonyGamepad(std::uint16_t vendorId, std::uint16_t usagePage, std::uint16_t usage);

} // namespace hurbex
