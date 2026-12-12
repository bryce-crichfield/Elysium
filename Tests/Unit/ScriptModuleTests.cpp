#include <doctest/doctest.h>
#include <memory>
#include <string>
#include <vector>
#include "Core/Components/NameComponent.h"
#include "Core/Components/TransformComponent.h"
#include "Core/Event.h"
#include "Core/Input.h"
#include "Core/Network.h"
#include "Core/ScriptModule.h"
#include "Fakes/FakeNetworkService.h"
#include "Services/MessageService.h"

using namespace Elysium;

namespace {

// A ScriptModule over a world of its own, a real MessageService and a fake network.
struct ModuleFixture {
    ServiceLocator locator;
    Services::MessageService& messages;
    Tests::FakeNetworkService& network;
    World world;
    ScriptModule module;

    ModuleFixture()
        : messages(locator.Register<Services::MessageService, Services::IMessageService>(
              std::make_unique<Services::MessageService>(locator))),
          network(locator.Register<Tests::FakeNetworkService, Services::INetworkService>(
              std::make_unique<Tests::FakeNetworkService>())),
          module(locator) {
        world.RegisterComponent<NameComponent>();
        world.RegisterComponent<TransformComponent>();
        module.Initialize();
        module.SetActiveWorld(&world);
    }
    ~ModuleFixture() { module.Shutdown(); }

    Entity Named(const std::string& name) {
        Entity e = world.CreateEntity();
        world.AddComponent(e, NameComponent(name));
        return e;
    }

    void ReceiveScriptMessage(const std::string& text) {
        PacketWriter writer;
        writer.BeginPacket(PacketType::ScriptMessage).WriteBytes(text.data(), text.size());
        SerialBuffer packet = writer.Build();
        messages.Post<NetworkDataMessage>(NetworkPeer{1}, std::vector<uint8_t>(packet.Data(), packet.Data() + packet.Size()),
                                          uint8_t{0});
        messages.Update(0.0f);
    }
};

}  // namespace

TEST_CASE("ScriptModule finds an entity by name, including entity 0") {
    ModuleFixture f;
    const Entity first = f.Named("Camera");
    f.Named("Player");

    auto found = f.module.GetEntityByName("Camera");
    REQUIRE(found.has_value());
    CHECK(*found == first);
    CHECK_FALSE(f.module.GetEntityByName("Nobody").has_value());
}

TEST_CASE("ScriptModule lists children and entities with a component") {
    ModuleFixture f;
    const Entity parent = f.module.CreateEntity();
    const Entity child = f.module.CreateEntity();
    f.world.AddChild(parent, child);
    f.world.AddComponent(child, TransformComponent());

    CHECK(f.module.GetChildren(parent) == std::vector<Entity>{child});
    CHECK(f.module.FindEntitiesWithComponent("Transform") == std::vector<Entity>{child});
    CHECK(f.module.FindEntitiesWithComponent("NoSuchComponent").empty());
}

TEST_CASE("ScriptModule finds the nearest entity with a component") {
    ModuleFixture f;
    auto place = [&](float x, float y) {
        Entity e = f.module.CreateEntity();
        TransformComponent t;
        t.worldX = x;
        t.worldY = y;
        f.world.AddComponent(e, t);
        return e;
    };
    place(100, 100);
    const Entity near = place(10, 0);

    CHECK(f.module.FindNearestEntity(0, 0, "Transform") == near);
}

TEST_CASE("ScriptModule Distance") {
    ModuleFixture f;
    CHECK(f.module.Distance(0, 0, 3, 4) == doctest::Approx(5.0f));
}

TEST_CASE("ScriptModule queues network events until polled") {
    ModuleFixture f;
    f.ReceiveScriptMessage("hello");
    f.messages.Post<NetworkConnectedMessage>(NetworkMode::Server);
    f.messages.Update(0.0f);

    auto events = f.module.NetPoll();
    REQUIRE(events.size() == 2);
    CHECK(events[0].type == "message");
    CHECK(events[0].data == "hello");
    CHECK(events[1].type == "connected");
    CHECK(f.module.NetPoll().empty());
}

TEST_CASE("ScriptModule NetSend wraps the text in a ScriptMessage packet") {
    ModuleFixture f;
    f.network.mode = NetworkMode::Client;
    f.module.NetSend("move 3 4");

    REQUIRE(f.network.sent.size() == 1);
    const auto& bytes = f.network.sent[0];
    REQUIRE(bytes.size() == PacketHeader::SIZE + 8);
    CHECK(bytes[0] == static_cast<uint8_t>(PacketType::ScriptMessage));
    CHECK(std::string(bytes.begin() + PacketHeader::SIZE, bytes.end()) == "move 3 4");
}

TEST_CASE("ScriptModule describes input events as plain data for scripts") {
    ModuleFixture f;

    SUBCASE("keys") {
        KeyPressedEvent pressed(static_cast<int>(Key::A));
        auto e = f.module.DescribeEvent(pressed);
        REQUIRE(e);
        CHECK(e->type == ScriptEventType::KeyPressed);
        CHECK(e->key == static_cast<int>(Key::A));

        KeyReleasedEvent released(static_cast<int>(Key::Space));
        CHECK(f.module.DescribeEvent(released)->type == ScriptEventType::KeyReleased);
    }
    SUBCASE("mouse, in screen and (without a camera, the same) world coordinates") {
        MouseMovedEvent moved({10.0f, 20.0f}, {1.0f, 2.0f});
        auto e = f.module.DescribeEvent(moved);
        REQUIRE(e);
        CHECK(e->type == ScriptEventType::MouseMoved);
        CHECK(e->x == 10.0f);
        CHECK(e->y == 20.0f);
        CHECK(e->dx == 1.0f);
        CHECK(e->dy == 2.0f);
        CHECK(e->wx == 10.0f);
        CHECK(e->wy == 20.0f);

        MouseButtonPressedEvent button(static_cast<int>(MouseButton::Right), {5.0f, 6.0f});
        auto b = f.module.DescribeEvent(button);
        REQUIRE(b);
        CHECK(b->type == ScriptEventType::MouseButtonPressed);
        CHECK(b->button == static_cast<int>(MouseButton::Right));

        MouseWheelEvent wheel(-1.5f, {0.0f, 0.0f});
        CHECK(f.module.DescribeEvent(wheel)->wheel == -1.5f);
    }
    SUBCASE("events scripts don't see") {
        MouseEnterEvent enter;
        CHECK_FALSE(f.module.DescribeEvent(enter).has_value());
    }
}
