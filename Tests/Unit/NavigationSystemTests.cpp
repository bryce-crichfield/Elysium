#include <doctest/doctest.h>
#include <chrono>
#include <memory>
#include <thread>
#include "Core/ComponentRegistry.h"
#include "Core/Components/ColliderComponent.h"
#include "Core/Components/TransformComponent.h"
#include "Core/Systems/NavigationSystem.h"
#include "Fakes/FakeServices.h"
#include "Fakes/FakeTaskService.h"

using namespace Elysium;

namespace {

struct NavFixture {
    Tests::FakeServices services;
    Tests::FakeTaskService& tasks;
    World world;
    Systems::NavigationSystem nav;

    NavFixture()
        : tasks(services.locator.Register<Tests::FakeTaskService, Services::ITaskService>(std::make_unique<Tests::FakeTaskService>())),
          nav(Context{&services.locator, nullptr, &world}) {
        ComponentRegistry::Instance().RegisterAllComponents(world);
        nav.Initialize({{"debugDraw", Value{false}}});
        // Two walls far apart, so the floor spans the space between them.
        Wall(-200.0f, -100.0f);
        Wall(200.0f, 100.0f);
    }

    void Wall(float x, float y) {
        const Entity e = world.CreateEntity();
        TransformComponent transform(x, y);
        transform.worldX = x;
        transform.worldY = y;
        world.AddComponent(e, transform);
        ColliderComponent collider;
        collider.width = 64.0f;
        collider.height = 64.0f;
        world.AddComponent(e, collider);
    }

    // Past the settle delay before a rebake.
    void Settle() {
        nav.Update(0.0f);
        std::this_thread::sleep_for(std::chrono::milliseconds(350));
        nav.Update(0.0f);
    }
};

}  // namespace

TEST_CASE("The first navmesh is baked at once") {
    NavFixture f;
    f.nav.Update(0.0f);
    CHECK(f.nav.IsWalkable({0.0f, 0.0f}));
    CHECK(f.tasks.queued.empty());
}

TEST_CASE("A rebake happens off the main thread, and the old mesh answers until it's done") {
    NavFixture f;
    f.nav.Update(0.0f);
    f.Wall(0.0f, 0.0f);
    f.Settle();

    REQUIRE(f.tasks.queued.size() == 1);
    CHECK(f.nav.IsWalkable({0.0f, 0.0f}));

    f.tasks.RunQueued();
    f.nav.Update(0.0f);
    CHECK_FALSE(f.nav.IsWalkable({0.0f, 0.0f}));
}

TEST_CASE("A change during a rebake is baked after it") {
    NavFixture f;
    f.nav.Update(0.0f);
    f.Wall(0.0f, 0.0f);
    f.Settle();
    f.Wall(100.0f, -50.0f);
    f.Settle();
    CHECK(f.tasks.queued.size() == 1);

    f.tasks.RunQueued();
    f.nav.Update(0.0f);
    REQUIRE(f.tasks.queued.size() == 1);
    f.tasks.RunQueued();
    f.nav.Update(0.0f);
    CHECK_FALSE(f.nav.IsWalkable({100.0f, -50.0f}));
}
