#include "hurbex/ui/SmoothEdges.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>

namespace hurbex {
namespace {

constexpr float kHalf = 0.5F;     // half the width of the band, in pixels
constexpr float kStraight = 0.01F; // pixels: an edge that moves less than this is upright
constexpr float kGrid = 64.0F;    // two corners closer than 1/64 pixel are the same place

struct Vec {
    float x = 0, y = 0;
};

// Text and pictures are made of upright rectangles, four corners each: seen at once, nothing to do.
bool onlyRectangles(std::span<const EdgeVertex> v, std::span<const int> indices) {
    if (v.empty() || v.size() % 4 != 0 || indices.size() != v.size() / 4 * 6) {
        return false;
    }
    for (std::size_t i = 0; i < v.size(); i += 4) {
        for (std::size_t k = 0; k < 4; ++k) {
            const auto& a = v[i + k];
            const auto& b = v[i + (k + 1) % 4];
            if (std::abs(a.x - b.x) > kStraight && std::abs(a.y - b.y) > kStraight) {
                return false;
            }
        }
    }
    return true;
}

std::uint64_t pairOf(int a, int b) {
    return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(a)) << 32U) | static_cast<std::uint32_t>(b);
}

// A small dictionary "key -> number" in one block of memory: a colour that changes during an
// animation makes its shape anew at every frame, and std::unordered_map allocates at each entry.
class Numbers {
public:
    explicit Numbers(std::size_t expected) : cells_(std::bit_ceil(expected * 2 + 2)) {}

    // The number kept under `key`; `ifNew` is kept and returned when there is none yet.
    int findOrAdd(std::uint64_t key, int ifNew) {
        std::size_t i = (key * 0x9E3779B97F4A7C15ULL) >> 32U;
        for (;; ++i) {
            Cell& cell = cells_[i & (cells_.size() - 1)];
            if (cell.number < 0) {
                cell = {key, ifNew};
                return ifNew;
            }
            if (cell.key == key) {
                return cell.number;
            }
        }
    }

private:
    struct Cell {
        std::uint64_t key = 0;
        int number = -1; // -1: free
    };
    std::vector<Cell> cells_; // at least twice too many: a free one is always near
};

// A side of a triangle, turning always the same way round: the outside is on the same hand.
struct Side {
    int from = 0, to = 0;   // corners (indices in the vertices)
    int uses = 0;           // in how many triangles: 1 = on the outline of the shape
};

} // namespace

SmoothShape smoothEdges(std::span<const EdgeVertex> vertices, std::span<const int> indices) {
    SmoothShape out;
    if (indices.size() < 3 || onlyRectangles(vertices, indices)) {
        return out;
    }

    // Several corners may sit at the same place (a border and its background): one number per place.
    std::vector<int> place(vertices.size());
    Numbers known(vertices.size());
    int placeCount = 0;
    for (std::size_t i = 0; i < vertices.size(); ++i) {
        const auto key = pairOf(static_cast<int>(std::lround(vertices[i].x * kGrid)),
                                static_cast<int>(std::lround(vertices[i].y * kGrid)));
        place[i] = known.findOrAdd(key, placeCount);
        placeCount += place[i] == placeCount ? 1 : 0;
    }

    // The outline: the sides that belong to one triangle only.
    std::vector<Side> sides;
    sides.reserve(indices.size());
    Numbers seen(indices.size());
    for (std::size_t t = 0; t + 2 < indices.size(); t += 3) {
        int c[3] = {indices[t], indices[t + 1], indices[t + 2]};
        const auto at = [&](int k) { return vertices[static_cast<std::size_t>(c[k])]; };
        const float area = (at(1).x - at(0).x) * (at(2).y - at(0).y) - (at(1).y - at(0).y) * (at(2).x - at(0).x);
        const auto placeOf = [&](int k) { return place[static_cast<std::size_t>(c[k])]; };
        if (std::abs(area) < 1e-6F || placeOf(0) == placeOf(1) || placeOf(1) == placeOf(2) || placeOf(2) == placeOf(0)) {
            continue; // flat: draws nothing (RmlUi closes a round shape with one of these)
        }
        if (area < 0) {
            std::swap(c[1], c[2]);
        }
        for (int k = 0; k < 3; ++k) {
            const int from = c[k];
            const int to = c[(k + 1) % 3];
            const int a = place[static_cast<std::size_t>(from)];
            const int b = place[static_cast<std::size_t>(to)];
            const auto side = static_cast<std::size_t>(
                seen.findOrAdd(pairOf(std::min(a, b), std::max(a, b)), static_cast<int>(sides.size())));
            if (side == sides.size()) {
                sides.push_back({from, to, 0});
            }
            ++sides[side].uses;
        }
    }
    std::erase_if(sides, [](const Side& s) { return s.uses != 1; });
    const auto slanted = [&](const Side& s) {
        const auto& a = vertices[static_cast<std::size_t>(s.from)];
        const auto& b = vertices[static_cast<std::size_t>(s.to)];
        return std::abs(a.x - b.x) > kStraight && std::abs(a.y - b.y) > kStraight;
    };
    if (std::ranges::none_of(sides, slanted)) {
        return out;
    }

    // Which way is out, at each place of the outline: between its two sides, longer in a corner so
    // that both sides move by the same width.
    const auto total = static_cast<std::size_t>(placeCount);
    std::vector<Vec> sum(total);
    std::vector<int> count(total);
    const auto outwards = [&](const Side& s) {
        const auto& a = vertices[static_cast<std::size_t>(s.from)];
        const auto& b = vertices[static_cast<std::size_t>(s.to)];
        const float dx = b.x - a.x;
        const float dy = b.y - a.y;
        const float length = std::sqrt(dx * dx + dy * dy);
        return Vec{dy / length, -dx / length};
    };
    for (const Side& s : sides) {
        const Vec n = outwards(s);
        for (const int corner : {s.from, s.to}) {
            const auto p = static_cast<std::size_t>(place[static_cast<std::size_t>(corner)]);
            sum[p].x += n.x;
            sum[p].y += n.y;
            ++count[p];
        }
    }
    std::vector<Vec> move(total);
    for (std::size_t p = 0; p < move.size(); ++p) {
        const float square = sum[p].x * sum[p].x + sum[p].y * sum[p].y;
        if (count[p] == 2 && square > 0.5F) { // sharper than that: the point would shoot far out
            move[p] = {2.0F * sum[p].x / square * kHalf, 2.0F * sum[p].y / square * kHalf};
        } else if (square > 0.01F) {
            const float length = std::sqrt(square);
            move[p] = {sum[p].x / length * kHalf, sum[p].y / length * kHalf};
        }
    }

    // The shape itself, a little smaller…
    out.vertices.assign(vertices.begin(), vertices.end());
    out.indices.assign(indices.begin(), indices.end());
    for (std::size_t i = 0; i < vertices.size(); ++i) {
        const Vec m = move[static_cast<std::size_t>(place[i])];
        out.vertices[i].x -= m.x;
        out.vertices[i].y -= m.y;
    }
    // …and the band around it, from its colour to nothing.
    std::vector<int> outer(vertices.size(), -1); // corner of the shape -> its transparent twin outside
    const auto twin = [&](int corner) {
        const auto i = static_cast<std::size_t>(corner);
        if (outer[i] < 0) {
            outer[i] = static_cast<int>(out.vertices.size());
            const Vec m = move[static_cast<std::size_t>(place[i])];
            EdgeVertex v = vertices[i];
            v.x += m.x;
            v.y += m.y;
            v.colour = 0;
            out.vertices.push_back(v);
        }
        return outer[i];
    };
    for (const Side& s : sides) {
        const int a = twin(s.from);
        const int b = twin(s.to);
        out.indices.insert(out.indices.end(), {s.from, a, s.to, s.to, a, b});
    }
    return out;
}

} // namespace hurbex
