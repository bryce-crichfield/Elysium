#include <doctest/doctest.h>
#include <memory>
#include <string>
#include <vector>
#include "Core/Components/NameComponent.h"
#include "Core/Components/TimelineComponent.h"
#include "Core/Components/TransformComponent.h"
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

TEST_CASE("ScriptModule queues timelines on an entity and reports on them") {
    ModuleFixture f;
    f.world.RegisterComponent<TimelineComponent>();
    const Entity card = f.Named("Card");

    const int first = f.module.TimelinePlay(card, "Timelines/A.xml", {{"X", Value(1.0f)}});
    const int second = f.module.TimelinePlay(card, "Timelines/B.xml", {});
    CHECK(first != second);
    const auto& queue = f.world.GetComponent<TimelineComponent>(card).queue;
    REQUIRE(queue.size() == 2);
    CHECK(queue[0].timeline == "Timelines/A.xml");
    CHECK(queue[0].parameters.at("X") == Value(1.0f));

    CHECK_FALSE(f.module.TimelineDone(card, first));
    CHECK_FALSE(f.module.TimelineFired(card, first, "Released"));
    f.module.TimelineStop(card, first);
    CHECK(f.module.TimelineDone(card, first));
    CHECK(f.module.TimelineFired(card, first, "Released"));

    const Entity bare = f.Named("Bare");
    CHECK(f.module.TimelineDone(bare, 1));
}
