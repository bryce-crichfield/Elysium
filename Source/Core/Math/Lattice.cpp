#include "Core/Math/Lattice.h"

#include <algorithm>
#include <cmath>

namespace Elysium {

Lattice Lattice::Isometric(float width, float height) {
    return {{width * 0.5f, height * 0.5f}, {width * 0.5f, -height * 0.5f}};
}

Lattice Lattice::Square(float width, float height) { return {{width, 0.0f}, {0.0f, height}}; }

Vector2 Lattice::ToSteps(Vector2 p) const {
    const float det = a.x * b.y - a.y * b.x;
    if (std::fabs(det) < 1e-6f) return p;
    return {(p.x * b.y - p.y * b.x) / det, (a.x * p.y - a.y * p.x) / det};
}

Vector2 Lattice::FromSteps(Vector2 s) const { return {s.x * a.x + s.y * b.x, s.x * a.y + s.y * b.y}; }

Vector2 Lattice::Nearest(Vector2 point, Vector2 origin) const {
    const Vector2 steps = ToSteps(point - origin);
    return origin + FromSteps({std::round(steps.x), std::round(steps.y)});
}

std::vector<Vector2> Lattice::Block(Vector2 from, Vector2 to) const {
    const Vector2 span = ToSteps(to - from);
    const int x = (int)std::lround(span.x), y = (int)std::lround(span.y);
    std::vector<Vector2> points;
    points.reserve((size_t)(std::abs(x) + 1) * (std::abs(y) + 1));
    for (int i = std::min(x, 0); i <= std::max(x, 0); ++i) {
        for (int j = std::min(y, 0); j <= std::max(y, 0); ++j) points.push_back(from + FromSteps({(float)i, (float)j}));
    }
    return points;
}

Lattice::Row Lattice::Line(Vector2 from, Vector2 to) const {
    const Vector2 span = ToSteps(to - from);
    Row row;
    row.alongB = std::fabs(span.y) > std::fabs(span.x);
    row.points = Block(from, from + FromSteps(row.alongB ? Vector2{0.0f, span.y} : Vector2{span.x, 0.0f}));
    return row;
}

}  // namespace Elysium
