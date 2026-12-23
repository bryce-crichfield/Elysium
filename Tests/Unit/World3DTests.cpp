#include <doctest/doctest.h>
#include <cmath>
#include "Core/Math/World3D.h"

using namespace Elysium;
using World3D::Box;
using World3D::View;

namespace {
View Perspective() { return View::Perspective({0.0f, 0.0f}, 1000.0f, 35.0f, 800.0f, 600.0f, 20.0f, 30.0f); }

// Column-major: m applied to (p, 1).
void Apply(const Matrix& m, const float (&in)[4], float (&out)[4]) {
    for (int r = 0; r < 4; ++r) out[r] = m.data[r] * in[0] + m.data[4 + r] * in[1] + m.data[8 + r] * in[2] + m.data[12 + r] * in[3];
}
}  // namespace

TEST_CASE("A box has twelve edges, each running along one axis") {
    const Box box{{0.0f, 0.0f, 0.0f}, {1.0f, 2.0f, 3.0f}};
    const auto edges = box.Edges();
    REQUIRE(edges.size() == 12);
    float total = 0.0f;
    for (const auto& [a, b] : edges) {
        const int changed = (a.x != b.x) + (a.y != b.y) + (a.z != b.z);
        CHECK(changed == 1);
        total += std::fabs(b.x - a.x) + std::fabs(b.y - a.y) + std::fabs(b.z - a.z);
    }
    CHECK(total == doctest::Approx(4.0f * (1.0f + 2.0f + 3.0f)));
}

TEST_CASE("Merging boxes covers both") {
    Box box{{0.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f}};
    box.Merge({{-2.0f, 0.5f, 0.0f}, {0.5f, 4.0f, 1.0f}});
    CHECK(box.min.x == -2.0f);
    CHECK(box.min.y == 0.0f);
    CHECK(box.max.x == 1.0f);
    CHECK(box.max.y == 4.0f);
}

TEST_CASE("A segment in front of a perspective camera is left alone") {
    const View view = Perspective();
    Vector3 a{-10.0f, 0.0f, 0.0f}, b{10.0f, 0.0f, 0.0f};
    REQUIRE(view.ClipSegment(a, b));
    CHECK(a.x == -10.0f);
    CHECK(b.x == 10.0f);
}

TEST_CASE("A segment reaching behind a perspective camera is cut to its visible part") {
    const View view = Perspective();
    Vector3 a = view.focus;
    Vector3 b{view.eye.x + view.toward.x * 500.0f, view.eye.y + view.toward.y * 500.0f, view.eye.z + view.toward.z * 500.0f};
    REQUIRE(view.ClipSegment(a, b));
    CHECK(a.x == view.focus.x);
    // What's left ends in front of the eye, where it still projects sensibly.
    CHECK(view.Project(b).z < 0.0f);
    CHECK(view.Project(b).x == doctest::Approx(view.Project(view.focus).x).epsilon(0.01));
}

TEST_CASE("A segment wholly behind a perspective camera is dropped") {
    const View view = Perspective();
    auto behind = [&](float k) {
        return Vector3{view.eye.x + view.toward.x * k, view.eye.y + view.toward.y * k, view.eye.z + view.toward.z * k};
    };
    Vector3 a = behind(10.0f), b = behind(20.0f);
    CHECK_FALSE(view.ClipSegment(a, b));
}

TEST_CASE("An orthographic view never clips") {
    const View view({0.0f, 0.0f}, 1.0f, 800.0f, 600.0f, 0.0f, 30.0f);
    Vector3 a{0.0f, 0.0f, -1.0e6f}, b{0.0f, 0.0f, 1.0e6f};
    CHECK(view.ClipSegment(a, b));
    CHECK(a.z == -1.0e6f);
    CHECK(b.z == 1.0e6f);
}

TEST_CASE("A perspective view's camera and projection matrices compose to its view-projection") {
    const View view = Perspective();
    const float point[4] = {50.0f, 20.0f, -70.0f, 1.0f};
    float camera[4], clip[4], expected[4];
    Apply(view.CameraMatrix(), point, camera);
    Apply(view.ProjectionMatrix(), camera, clip);
    Apply(view.viewProjection, point, expected);
    for (int i = 0; i < 4; ++i) CHECK(clip[i] == doctest::Approx(expected[i]).epsilon(0.001));
}

TEST_CASE("A matrix taken into ground coordinates reads draw space as (x, y, height)") {
    const View view = Perspective();
    const float ground[4] = {30.0f, 40.0f, 5.0f, 1.0f};
    const Vector3 gl = World3D::ToGL(30.0f, 40.0f, 5.0f);
    const float point[4] = {gl.x, gl.y, gl.z, 1.0f};
    float a[4], b[4];
    Apply(World3D::FromGround(view.CameraMatrix()), ground, a);
    Apply(view.CameraMatrix(), point, b);
    for (int i = 0; i < 4; ++i) CHECK(a[i] == doctest::Approx(b[i]).epsilon(0.001));
}
