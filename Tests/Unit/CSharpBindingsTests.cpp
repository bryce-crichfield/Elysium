#include <doctest/doctest.h>

#include <string>

#include "Core/CSharpBindings.h"
#include "Core/ComponentRegistry.h"
#include "Core/Components/CircleComponent.h"
#include "Core/Components/TransformComponent.h"
#include "Core/Entity.h"

using namespace Elysium;

namespace {

bool Contains(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

}  // namespace

TEST_CASE("The registry hands out a registered component's address by name") {
    World world;
    ComponentRegistry::Instance().RegisterAllComponents(world);
    Entity entity = world.CreateEntity();
    auto& registry = ComponentRegistry::Instance();

    CHECK(registry.GetComponent("Transform", world, entity) == nullptr);

    world.AddComponent(entity, TransformComponent(3.0f, 4.0f));
    CHECK(registry.GetComponent("Transform", world, entity) == &world.GetComponent<TransformComponent>(entity));
    CHECK(registry.GetComponent("NoSuchComponent", world, entity) == nullptr);
}

TEST_CASE("C# component bindings wrap each reflected component's fields") {
    const std::string cs = GenerateCSharpComponents(ComponentRegistry::Instance());

    SUBCASE("a struct per component, keyed by its registry name") {
        CHECK(Contains(cs, "public readonly unsafe struct Transform : IComponent<Transform>"));
        CHECK(Contains(cs, "Native.ComponentId(\"Transform\")"));
    }
    SUBCASE("serialized number fields are writable refs, named from their XML key") {
        CHECK(Contains(cs, "public ref float X => ref *(float*)Native.Field(entity, Id, 0);"));
        CHECK(Contains(cs, "public ref float ScaleX => ref *(float*)Native.Field(entity, Id, 3);"));
        CHECK(Contains(cs, "public ref float Radius => ref *(float*)Native.Field(entity, Id, 0);"));
    }
    SUBCASE("runtime state is read-only, named from its section and label") {
        CHECK(Contains(cs, "public ref readonly float WorldX => ref *(float*)Native.Field(entity, Id, 6);"));
    }
    SUBCASE("strings go through native calls, and a field can't share its type's name") {
        CHECK(Contains(cs, "public readonly unsafe struct Name : IComponent<Name>"));
        CHECK(Contains(cs, "public string Value"));
        CHECK(Contains(cs, "Native.GetString(Native.Field(entity, Id, 0))"));
    }
    SUBCASE("components without fields get no binding") {
        CHECK_FALSE(Contains(cs, "struct Script "));
    }
}
