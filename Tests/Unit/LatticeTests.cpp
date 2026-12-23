#include <doctest/doctest.h>
#include "Core/Math/Lattice.h"

using namespace Elysium;

namespace {
const Lattice kIso = Lattice::Isometric(128.0f, 64.0f);
bool Has(const std::vector<Vector2>& points, Vector2 p) {
    for (const Vector2& q : points) if ((q - p).Length() < 0.01f) return true;
    return false;
}
}  // namespace

TEST_CASE("A lattice point converts to its steps and back") {
    const Vector2 steps = kIso.ToSteps({128.0f, 0.0f});
    CHECK(steps.x == doctest::Approx(1.0f));
    CHECK(steps.y == doctest::Approx(1.0f));
    const Vector2 back = kIso.FromSteps(steps);
    CHECK(back.x == doctest::Approx(128.0f));
    CHECK(back.y == doctest::Approx(0.0f));
}

TEST_CASE("Nearest lines a point up with the tiles counted from an origin") {
    const Vector2 p = kIso.Nearest({60.0f, 60.0f}, {0.0f, 32.0f});
    CHECK(p.x == doctest::Approx(64.0f));
    CHECK(p.y == doctest::Approx(64.0f));
}

TEST_CASE("Block covers every tile between two corners, whichever way it's dragged") {
    const Vector2 from{0.0f, 32.0f}, to = from + kIso.FromSteps({2.0f, 1.0f});
    const auto tiles = kIso.Block(from, to);
    CHECK(tiles.size() == 6);
    CHECK(Has(tiles, from));
    CHECK(Has(tiles, to));
    CHECK(kIso.Block(to, from).size() == 6);
    CHECK(kIso.Block(from, from).size() == 1);
}

TEST_CASE("Line follows whichever row the drag is closer to") {
    const auto alongA = kIso.Line({0, 0}, kIso.FromSteps({3.0f, 0.4f}));
    CHECK(alongA.points.size() == 4);
    CHECK_FALSE(alongA.alongB);
    CHECK(Has(alongA.points, kIso.FromSteps({3.0f, 0.0f})));

    const auto alongB = kIso.Line({0, 0}, kIso.FromSteps({0.4f, -2.0f}));
    CHECK(alongB.points.size() == 3);
    CHECK(alongB.alongB);
    CHECK(Has(alongB.points, kIso.FromSteps({0.0f, -2.0f})));
}
