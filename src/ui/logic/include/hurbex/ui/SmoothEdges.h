#pragma once
// Smooth edges for the shapes of the interface (round pictures, buttons, borders).
//
// A graphics card fills a triangle pixel by pixel, all or nothing: a slanted or round edge looks
// like a staircase. The usual cure (MSAA) draws the whole screen several times: too slow on a
// modest graphics chip (bench/README.md). Here only the edge pays: the outline of the shape gets
// a band one pixel wide that fades out, half inside and half outside the exact edge.
//
//   exact edge        ____|          full colour up to 1/2 pixel before the edge,
//   smooth edge       ___/·\___      then a slope down to nothing 1/2 pixel after it
//
// An edge that is straight and sits on a pixel stays perfectly sharp: the slope passes exactly
// between two pixels. No RmlUi here (unit-tested); used by third_party/rmlui_backends.

#include <cstdint>
#include <span>
#include <vector>

namespace hurbex {

// The same bytes as Rml::Vertex (checked where it is used).
struct EdgeVertex {
    float x = 0, y = 0;             // pixels
    std::uint32_t colour = 0;       // premultiplied RGBA: 0 = fully transparent
    float u = 0, v = 0;             // place in the picture or in the gradient
};

struct SmoothShape {
    std::vector<EdgeVertex> vertices;
    std::vector<int> indices; // three per triangle
};

// The shape with its fading band. Empty when it needs none: only upright rectangles (text,
// pictures, plain boxes), which are sharp already.
[[nodiscard]] SmoothShape smoothEdges(std::span<const EdgeVertex> vertices, std::span<const int> indices);

} // namespace hurbex
