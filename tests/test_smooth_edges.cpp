// The band that smooths the round shapes (SmoothEdges.h).
#include "hurbex/ui/SmoothEdges.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <numbers>
#include <vector>

using namespace hurbex;

namespace {

struct Shape {
    std::vector<EdgeVertex> v;
    std::vector<int> i;
};

// A ring (inner > 0) or a disc, the way RmlUi cuts them.
Shape ring(float centre, float inner, float outer, std::uint32_t colour, int parts = 32) {
    Shape s;
    for (int k = 0; k < parts; ++k) {
        const float a = 2 * std::numbers::pi_v<float> * static_cast<float>(k) / static_cast<float>(parts);
        s.v.push_back({centre + inner * std::cos(a), centre + inner * std::sin(a), colour, 0, 0});
        s.v.push_back({centre + outer * std::cos(a), centre + outer * std::sin(a), colour, 0, 0});
    }
    for (int k = 0; k < parts; ++k) {
        const int a = 2 * k;
        const int b = 2 * ((k + 1) % parts);
        s.i.insert(s.i.end(), {a, a + 1, b, b, a + 1, b + 1});
    }
    return s;
}

// How much of the colour a point gets (0 to 1): the alpha, blended inside the triangles.
float coverage(const SmoothShape& s, float x, float y) {
    float best = 0;
    for (std::size_t t = 0; t < s.indices.size(); t += 3) {
        const auto& a = s.vertices[static_cast<std::size_t>(s.indices[t])];
        const auto& b = s.vertices[static_cast<std::size_t>(s.indices[t + 1])];
        const auto& c = s.vertices[static_cast<std::size_t>(s.indices[t + 2])];
        const float area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
        if (std::abs(area) < 1e-6F) {
            continue;
        }
        const float wb = ((x - a.x) * (c.y - a.y) - (y - a.y) * (c.x - a.x)) / area;
        const float wc = ((b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x)) / area;
        const float wa = 1 - wb - wc;
        if (wa < -1e-4F || wb < -1e-4F || wc < -1e-4F) {
            continue;
        }
        const auto on = [](const EdgeVertex& v) { return v.colour != 0 ? 1.0F : 0.0F; };
        best = std::max(best, wa * on(a) + wb * on(b) + wc * on(c));
    }
    return best;
}

} // namespace

TEST_CASE("Smooth edges: rectangles, text and pictures are left alone") {
    const std::vector<EdgeVertex> box = {{0, 0, 1, 0, 0}, {10, 0, 1, 1, 0}, {10, 10, 1, 1, 1}, {0, 10, 1, 0, 1}};
    const std::vector<int> indices = {0, 3, 1, 1, 3, 2};
    CHECK(smoothEdges(box, indices).indices.empty());
    // The same box, cut in a way that is not "four corners each".
    const std::vector<EdgeVertex> cut = {{0, 0, 1, 0, 0}, {10, 0, 1, 1, 0}, {10, 10, 1, 1, 1}, {0, 10, 1, 0, 1}, {5, 5, 1, 0, 0}};
    const std::vector<int> fan = {4, 0, 1, 4, 1, 2, 4, 2, 3, 4, 3, 0};
    CHECK(smoothEdges(cut, fan).indices.empty());
    CHECK(smoothEdges({}, {}).indices.empty());
}

TEST_CASE("Smooth edges: a disc fades over one pixel, half of it at the exact edge") {
    const auto s = ring(30, 0, 20, 0xffffffffU, 64);
    const auto smooth = smoothEdges(s.v, s.i);
    REQUIRE_FALSE(smooth.indices.empty());
    CHECK(coverage(smooth, 30, 30) == Catch::Approx(1.0F).margin(0.01));
    CHECK(coverage(smooth, 30 + 19.4F, 30) == Catch::Approx(1.0F).margin(0.05));
    CHECK(coverage(smooth, 30 + 20.0F, 30) == Catch::Approx(0.5F).margin(0.05));
    CHECK(coverage(smooth, 30 + 20.6F, 30) == Catch::Approx(0.0F).margin(0.05));
}

TEST_CASE("Smooth edges: a ring fades on both sides and keeps its width") {
    const auto s = ring(30, 18, 20, 0xffffffffU, 64);
    const auto smooth = smoothEdges(s.v, s.i);
    CHECK(coverage(smooth, 30 + 19.0F, 30) == Catch::Approx(1.0F).margin(0.05));
    CHECK(coverage(smooth, 30 + 20.0F, 30) == Catch::Approx(0.5F).margin(0.05));
    CHECK(coverage(smooth, 30 + 18.0F, 30) == Catch::Approx(0.5F).margin(0.05));
    CHECK(coverage(smooth, 30 + 17.4F, 30) == Catch::Approx(0.0F).margin(0.05));
}

TEST_CASE("Smooth edges: no line between a border and its background") {
    auto s = ring(30, 0, 18, 0xffffffffU, 64); // the background, then the border around it
    const auto border = ring(30, 18, 20, 0xffffffffU, 64);
    const int first = static_cast<int>(s.v.size());
    s.v.insert(s.v.end(), border.v.begin(), border.v.end());
    for (const int i : border.i) {
        s.i.push_back(first + i);
    }
    const auto smooth = smoothEdges(s.v, s.i);
    CHECK(coverage(smooth, 30 + 18.0F, 30) == Catch::Approx(1.0F).margin(0.01));
    CHECK(coverage(smooth, 30 + 20.0F, 30) == Catch::Approx(0.5F).margin(0.05));
}

TEST_CASE("Smooth edges: the straight sides of a round button stay sharp") {
    // An octagon-like button from x=0 to 40, y=0 to 20, with cut corners.
    const std::vector<EdgeVertex> v = {{5, 0, 9, 0, 0}, {35, 0, 9, 0, 0}, {40, 5, 9, 0, 0}, {40, 15, 9, 0, 0},
                                       {35, 20, 9, 0, 0}, {5, 20, 9, 0, 0}, {0, 15, 9, 0, 0}, {0, 5, 9, 0, 0}};
    std::vector<int> i;
    for (int k = 1; k + 1 < 8; ++k) {
        i.insert(i.end(), {0, k, k + 1});
    }
    const auto smooth = smoothEdges(v, i);
    REQUIRE_FALSE(smooth.indices.empty());
    // Centres of the pixels on each side of the top edge (y = 0).
    CHECK(coverage(smooth, 20.5F, 0.5F) == Catch::Approx(1.0F).margin(0.001));
    CHECK(coverage(smooth, 20.5F, -0.5F) == Catch::Approx(0.0F).margin(0.001));
    CHECK(coverage(smooth, 2.5F, 2.5F) == Catch::Approx(0.5F).margin(0.05)); // on the slanted corner
}

TEST_CASE("Smooth edges: the join of a round shape has no notch") {
    // RmlUi ends the outline where it began, a hair away, and closes it with a flat triangle.
    Shape s;
    const int parts = 32;
    s.v.push_back({30, 30, 9, 0, 0});
    for (int k = 0; k <= parts; ++k) {
        const float a = 2 * std::numbers::pi_v<float> * static_cast<float>(k) / static_cast<float>(parts);
        s.v.push_back({30 + 20 * std::cos(a), 30 + 20 * std::sin(a) + (k == parts ? 2e-5F : 0.0F), 9, 0, 0});
    }
    for (int k = 1; k <= parts; ++k) {
        s.i.insert(s.i.end(), {0, k, k + 1});
    }
    s.i.insert(s.i.end(), {parts, parts + 1, 1});
    const auto smooth = smoothEdges(s.v, s.i);
    CHECK(coverage(smooth, 50, 29) == Catch::Approx(coverage(smooth, 50, 31)).margin(0.02));
    CHECK(coverage(smooth, 50, 30) == Catch::Approx(0.5F).margin(0.05));
}

TEST_CASE("Smooth edges: no line from the middle to the join, wherever the shape stands") {
    // Seen on "Finished on 31/12/2026": the two ends of the outline, a hair apart, fell on each side
    // of a rounding, so the seam inside the button was drawn as an edge.
    const int parts = 32;
    for (int step = 0; step <= 256; ++step) {
        const float at = 30 + static_cast<float>(step) / 256.0F;
        for (const float hair : {-4e-6F, 4e-6F}) {
            Shape s;
            s.v.push_back({at, at, 9, 0, 0});
            for (int k = 0; k <= parts; ++k) {
                const float a = 2 * std::numbers::pi_v<float> * static_cast<float>(k % parts) / static_cast<float>(parts);
                const float off = k == parts ? hair : 0.0F;
                s.v.push_back({at + 20 * std::cos(a) + off, at + 20 * std::sin(a) + off, 9, 0, 0});
            }
            for (int k = 1; k <= parts; ++k) {
                s.i.insert(s.i.end(), {0, k, k + 1});
            }
            const auto smooth = smoothEdges(s.v, s.i);
            INFO("centre at " << at);
            REQUIRE(smooth.indices.size() == s.i.size() + 6U * parts); // two triangles per side of the outline
        }
    }
}

TEST_CASE("Smooth edges: a border and a background of another colour melt into each other over one pixel") {
    // A thin border looked dotted in the round corners: only its outside was smoothed.
    constexpr std::uint32_t kBackground = 0xff101010U;
    constexpr std::uint32_t kBorder = 0xffa0a0a0U;
    for (const bool borderFirst : {false, true}) {
        const auto inside = ring(30, 0, 19, borderFirst ? kBorder : kBackground, 64);
        const auto around = ring(30, 19, 20, borderFirst ? kBackground : kBorder, 64);
        Shape s = inside;
        const int first = static_cast<int>(s.v.size());
        s.v.insert(s.v.end(), around.v.begin(), around.v.end());
        for (const int i : around.i) {
            s.i.push_back(first + i);
        }
        const auto smooth = smoothEdges(s.v, s.i);
        // How much of the colour around there is at this distance of the middle, and how many times
        // the place is painted (a see-through colour painted twice would show).
        const auto look = [&](float distance, float angle) {
            const float x = 30 + distance * std::cos(angle);
            const float y = 30 + distance * std::sin(angle);
            std::pair<float, int> seen{0.0F, 0};
            for (std::size_t t = 0; t < smooth.indices.size(); t += 3) {
                const auto& a = smooth.vertices[static_cast<std::size_t>(smooth.indices[t])];
                const auto& b = smooth.vertices[static_cast<std::size_t>(smooth.indices[t + 1])];
                const auto& c = smooth.vertices[static_cast<std::size_t>(smooth.indices[t + 2])];
                const float area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
                if (std::abs(area) < 1e-4F) {
                    continue;
                }
                const float wb = ((x - a.x) * (c.y - a.y) - (y - a.y) * (c.x - a.x)) / area;
                const float wc = ((b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x)) / area;
                if (const float wa = 1 - wb - wc; wa > 0 && wb > 0 && wc > 0) {
                    const auto on = [&](const EdgeVertex& v) { return v.colour == around.v[0].colour ? 1.0F : 0.0F; };
                    seen.first += wa * on(a) + wb * on(b) + wc * on(c);
                    ++seen.second;
                }
            }
            return seen;
        };
        for (const float angle : {0.13F, 0.81F, 2.37F, 4.02F}) {
            CHECK(look(18.3F, angle).first == Catch::Approx(0.0F).margin(0.05));
            CHECK(look(19.0F, angle).first == Catch::Approx(0.5F).margin(0.06));
            CHECK(look(19.45F, angle).first == Catch::Approx(0.95F).margin(0.06));
            for (const float distance : {17.0F, 18.3F, 18.8F, 19.2F, 19.45F}) {
                CHECK(look(distance, angle).second == 1);
            }
        }
    }
}
