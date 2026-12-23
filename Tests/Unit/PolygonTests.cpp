#include <doctest/doctest.h>
#include "Core/Math/Polygon.h"

using namespace Elysium;

TEST_CASE("A convex polygon overlaps a rectangle it touches, not one that only crosses its bounds") {
    const Polygon triangle{{0, 0}, {10, 0}, {0, 10}};

    CHECK(triangle.OverlapsRect({2, 2, 1, 1}));       // rectangle inside
    CHECK(triangle.OverlapsRect({-5, -5, 30, 30}));   // polygon inside
    CHECK(triangle.OverlapsRect({4, -5, 1, 30}));     // crossing, no corner of either in the other
    CHECK(triangle.OverlapsRect({4, 4, 10, 10}));     // over the slanted edge
    CHECK_FALSE(triangle.OverlapsRect({8, 8, 2, 2})); // inside the bounds, past the slanted edge
    CHECK_FALSE(triangle.OverlapsRect({20, 0, 5, 5}));
}

TEST_CASE("Rectangle overlap doesn't depend on winding") {
    CHECK(Polygon{{0, 0}, {0, 10}, {10, 0}}.OverlapsRect({4, 4, 10, 10}));
    CHECK_FALSE(Polygon{{0, 0}, {0, 10}, {10, 0}}.OverlapsRect({8, 8, 2, 2}));
}

TEST_CASE("A diamond's empty corners aren't part of it") {
    const Polygon diamond = Polygon::IsoDiamond(128, 64);
    CHECK_FALSE(diamond.OverlapsRect({-64, -32, 10, 5}));
    CHECK(diamond.OverlapsRect({-10, -5, 20, 10}));
}

TEST_CASE("An empty polygon overlaps nothing") {
    CHECK_FALSE(Polygon{}.OverlapsRect({0, 0, 10, 10}));
}
