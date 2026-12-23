#pragma once

#include <vector>
#include "Core/Math/MathTypes.h"

namespace Elysium {

// Tiles laid in rows on the ground: every point is a whole number of steps along `a` and `b`.
struct Lattice {
    Vector2 a, b;

    // Rows along the edges of a diamond `width` wide and `height` tall.
    static Lattice Isometric(float width, float height);
    static Lattice Square(float width, float height);

    Vector2 ToSteps(Vector2 point) const;
    Vector2 FromSteps(Vector2 steps) const;
    Vector2 Nearest(Vector2 point, Vector2 origin) const;

    std::vector<Vector2> Block(Vector2 from, Vector2 to) const;

    // The tiles from `from` toward `to` along one row: the one the drag runs closer to.
    struct Row {
        std::vector<Vector2> points;
        bool alongB = false;
    };
    Row Line(Vector2 from, Vector2 to) const;
};

}  // namespace Elysium
