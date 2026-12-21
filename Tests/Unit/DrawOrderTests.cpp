#include <doctest/doctest.h>
#include <algorithm>
#include <vector>
#include "Core/Components/LayerComponent.h"
#include "Core/Components/ParentComponent.h"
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
