#include <doctest/doctest.h>
#include <algorithm>
#include <vector>
#include "Core/Components/CircleComponent.h"
#include "Core/Scene.h"
#include "Fakes/FakeServices.h"
#include "Core/Components/LayerComponent.h"
#include "Core/Components/LightComponent.h"
#include "Core/Components/ParentComponent.h"
#include "Core/Components/TransformComponent.h"
#include "Core/Systems/RenderSystem.h"

using namespace Elysium;
using Elysium::Systems::RenderSorter;

namespace {

struct LayeredWorld {
    World world;

    LayeredWorld() {
        world.RegisterComponent<LayerComponent>();
        world.RegisterComponent<ParentComponent>();
    }

    Entity Add(int drawOrder, Entity parent = INVALID_ENTITY) {
        Entity e = world.CreateEntity();
        LayerComponent layer("ui");
        layer.drawOrder = drawOrder;
        world.AddComponent(e, layer);
        if (parent != INVALID_ENTITY) world.AddComponent(e, ParentComponent(parent, ""));
        return e;
    }
};

RenderRecord Record(Entity entity, int drawOrder, uint8_t depth, uint32_t collectionOrder, uint8_t layer = 0) {
    RenderRecord rec;
    rec.entity = entity;
    rec.layerIndex = layer;
    rec.drawOrder = drawOrder;
    rec.hierarchyDepth = depth;
    rec.collectionOrder = collectionOrder;
    return rec;
}

}  // namespace

TEST_CASE("An entity's draw order adds up its own and every ancestor's") {
    LayeredWorld w;
    Entity root = w.Add(3);
    Entity child = w.Add(0, root);
    Entity grandchild = w.Add(1, child);

    CHECK(RenderSorter::InheritedDrawOrder(w.world, root) == 3);
    CHECK(RenderSorter::InheritedDrawOrder(w.world, child) == 3);
    CHECK(RenderSorter::InheritedDrawOrder(w.world, grandchild) == 4);
}

TEST_CASE("An entity without a LayerComponent draws at order 0") {
    LayeredWorld w;
    CHECK(RenderSorter::InheritedDrawOrder(w.world, w.world.CreateEntity()) == 0);
}

TEST_CASE("Draw order paints each tree whole, lowest order first, whatever the collection order") {
    // Two cards, each a root with a child, collected interleaved and right card first.
    std::vector<RenderRecord> queue = {
        Record(10, 2, 0, 0),  // right card
        Record(20, 1, 0, 1),  // left card
        Record(11, 2, 1, 2),  // right card's art
        Record(21, 1, 1, 3),  // left card's art
    };
    std::sort(queue.begin(), queue.end(), [](const RenderRecord& a, const RenderRecord& b) {
        return RenderSorter::PaintsBefore(a, b, {});
    });

    std::vector<Entity> painted;
    for (const auto& rec : queue) painted.push_back(rec.entity);
    CHECK(painted == std::vector<Entity>{20, 21, 10, 11});
}

TEST_CASE("Layers still paint in their own order before draw order is compared") {
    RenderRecord low = Record(1, 100, 0, 0, 0);
    RenderRecord high = Record(2, 0, 0, 1, 1);
    CHECK(RenderSorter::PaintsBefore(low, high, {}));
    CHECK_FALSE(RenderSorter::PaintsBefore(high, low, {}));
}

TEST_CASE("A card raised above what carries it stands at its own position") {
    World world;
    const Entity torch = world.CreateEntity(), flame = world.CreateEntity();
    world.AddComponent(torch, TransformComponent(0.0f, 0.0f));
    world.AddComponent(flame, TransformComponent(0.0f, 0.0f));
    world.AddChild(torch, flame);
    world.AddComponent(torch, LightComponent{});
    world.GetComponent<TransformComponent>(torch).worldZ = 90.0f;

    world.GetComponent<TransformComponent>(flame).worldZ = 90.0f;
    CHECK(Systems::CardAnchor(world, flame) == torch);

    world.GetComponent<TransformComponent>(flame).worldZ = 143.0f;
    CHECK(Systems::CardAnchor(world, flame) == flame);
}

TEST_CASE("A card stands at its topmost ancestor that's something, past parents that only hold others") {
    World world;
    auto add = [&](Entity parent) {
        const Entity e = world.CreateEntity();
        world.AddComponent(e, TransformComponent(0.0f, 0.0f));
        if (parent != INVALID_ENTITY) world.AddChild(parent, e);
        return e;
    };
    const Entity room = add(INVALID_ENTITY), lights = add(room), torch = add(lights);
    const Entity bracket = add(torch), flame = add(bracket);
    CHECK(Systems::CardAnchor(world, flame) == flame);

    world.AddComponent(torch, LightComponent{});
    CHECK(Systems::CardAnchor(world, flame) == torch);
}

TEST_CASE("Entities the editor hides are left out, and everything under them") {
    Tests::FakeServices services;
    Scene scene(services.locator);
    scene.AddLayer(SceneLayer{});
    World world;
    auto add = [&](Entity parent) {
        const Entity e = world.CreateEntity();
        world.AddComponent(e, TransformComponent(0.0f, 0.0f));
        world.AddComponent(e, CircleComponent{});
        if (parent != INVALID_ENTITY) world.AddChild(parent, e);
        return e;
    };
    const Entity group = add(INVALID_ENTITY);
    add(group);
    const Entity other = add(INVALID_ENTITY);

    RenderSorter sorter;
    sorter.SetHiddenEntityOverride({group});
    sorter.Build(world, scene, {}, Systems::CameraView{{0.0f, 0.0f}, 1.0f, {0.0f, 0.0f, 800.0f, 600.0f}});

    std::vector<Entity> drawn;
    for (const auto& rec : sorter.GetQueue()) drawn.push_back(rec.entity);
    CHECK(drawn == std::vector<Entity>{other});
}
