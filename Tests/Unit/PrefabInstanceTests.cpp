#include <doctest/doctest.h>
#include <tinyxml2.h>
#include <filesystem>
#include <fstream>
#include "Core/Assets/PrefabAsset.h"
#include "Core/ComponentRegistry.h"
#include "Core/Components.h"
#include "Core/EntitySerializer.h"
#include "Core/FileSystem.h"
#include "Core/PrefabInstance.h"
#include "Core/Scene.h"
#include "Core/World.h"
#include "Core/Xml.h"
#include "Fakes/FakeServices.h"

using namespace Elysium;

namespace {

constexpr const char* kWall = R"(<Prefab><Entities><Entity id="0">
    <ModelComponent model="Wall.glb" yaw="45"/><NameComponent name="Wall"/><TransformComponent x="0" y="0"/>
</Entity></Entities></Prefab>)";

// A room with a group in it: one wall in the group, turned, and one loose under the root.
constexpr const char* kRoom = R"(<Prefab><Entities>
    <Entity id="0"><NameComponent name="Room"/><TransformComponent x="0" y="0"/></Entity>
    <Entity id="4"><NameComponent name="Walls"/><ParentComponent target="0"/><TransformComponent x="10" y="0"/></Entity>
</Entities>
    <PrefabInstance src="Wall.xml" id="Wall1" parent="4">
        <Override entity="0" component="ModelComponent" field="yaw" value="-45"/>
        <Override entity="0" component="TransformComponent" field="x" value="64"/>
    </PrefabInstance>
    <PrefabInstance src="Wall.xml" id="Wall2"/>
</Prefab>)";

struct PrefabFixture {
    Tests::FakeServices services;
    World world;
    std::string dir = (std::filesystem::temp_directory_path() / "ElysiumPrefabTests").generic_string() + "/";
    std::string oldRoot = Path::GetAssetsRoot();

    PrefabFixture() {
        std::filesystem::create_directories(dir);
        Path::SetAssetsRoot(dir);
        MountProjectFiles(std::make_shared<DirectoryFileSystem>(dir));
        Add("Wall.xml", kWall);
        Add("Room.xml", kRoom);
    }
    ~PrefabFixture() {
        Path::SetAssetsRoot(oldRoot);
        MountProjectFiles(nullptr);
        std::filesystem::remove_all(dir);
    }

    void Add(const char* file, const char* xml) {
        std::ofstream(dir + file) << xml;
        auto asset = std::make_unique<PrefabAsset>(Path::FromFullPath(dir + file));
        REQUIRE(asset->Load());
        services.assets.Put(std::move(asset));
    }
    PrefabSpawnResult Open(const char* file) {
        return Prefab::Get(services.locator, dir + file)->Spawn(&world, "", services.locator);
    }
    Entity Named(const std::string& name) {
        Entity entity = INVALID_ENTITY;
        world.GetEntityByName(name, &entity);
        return entity;
    }
    // What saving `world` writes for the placement `id`.
    tinyxml2::XMLElement* Saved(tinyxml2::XMLDocument& doc, const std::string& id, const std::unordered_map<Entity, int>* localIds) {
        tinyxml2::XMLElement* root = doc.NewElement("Prefab");
        doc.InsertFirstChild(root);
        XMLBuilder builder(&doc, root);
        PrefabInstances::Save(builder, &world, services.locator, nullptr, {}, localIds);
        for (auto* el = root->FirstChildElement("PrefabInstance"); el; el = el->NextSiblingElement("PrefabInstance")) {
            if (id == el->Attribute("id")) return el;
        }
        return nullptr;
    }
};

std::string OverrideOf(tinyxml2::XMLElement* placement, const std::string& component, const std::string& field) {
    for (auto* el = placement->FirstChildElement("Override"); el; el = el->NextSiblingElement("Override")) {
        if (component == el->Attribute("component") && field == el->Attribute("field")) return el->Attribute("value");
    }
    return "";
}

}  // namespace

TEST_CASE_FIXTURE(PrefabFixture, "A placement inside a prefab loads under the entity its parent names") {
    Open("Room.xml");
    CHECK(world.GetParent(Named("Wall1")) == Named("Walls"));
    CHECK(world.GetParent(Named("Wall2")) == Named("Room"));
}

TEST_CASE_FIXTURE(PrefabFixture, "A prefab placed twice keeps each placement's groups to itself") {
    const Prefab* room = Prefab::Get(services.locator, dir + "Room.xml");
    room->Spawn(&world, "A", services.locator);
    room->Spawn(&world, "B", services.locator);
    CHECK(world.GetParent(Named("B::Wall1")) == Named("B::Walls"));
}

TEST_CASE_FIXTURE(PrefabFixture, "Saving a prefab writes a placement's parent by local id, and nothing for the root") {
    const PrefabSpawnResult spawned = Open("Room.xml");
    std::unordered_map<Entity, int> localIds;
    for (const auto& [id, entity] : spawned.ids) localIds[entity] = id;

    tinyxml2::XMLDocument doc;
    CHECK(std::string(Saved(doc, "Wall1", &localIds)->Attribute("parent")) == "4");
    CHECK(Saved(doc, "Wall2", &localIds)->Attribute("parent") == nullptr);
}

TEST_CASE_FIXTURE(PrefabFixture, "Saving a scene writes a placement's parent by name") {
    Open("Room.xml");
    tinyxml2::XMLDocument doc;
    CHECK(std::string(Saved(doc, "Wall1", nullptr)->Attribute("parent")) == "Walls");
}

TEST_CASE_FIXTURE(PrefabFixture, "Saving keeps the overrides a placement was loaded with") {
    Open("Room.xml");
    tinyxml2::XMLDocument doc;
    tinyxml2::XMLElement* wall = Saved(doc, "Wall1", nullptr);
    CHECK(OverrideOf(wall, "ModelComponent", "yaw") == "-45");
    CHECK(OverrideOf(wall, "TransformComponent", "x") == "64");
}

TEST_CASE_FIXTURE(PrefabFixture, "Saving still drops a placement edit that isn't its own to make") {
    Open("Room.xml");
    world.GetComponent<ModelComponent>(Named("Wall2")).yaw = 10.0f;
    tinyxml2::XMLDocument doc;
    CHECK(OverrideOf(Saved(doc, "Wall2", nullptr), "ModelComponent", "yaw") == "");
}

TEST_CASE_FIXTURE(PrefabFixture, "Override changes a placement's field and saves it") {
    Open("Room.xml");
    PrefabInstances::Override(&world, Named("Wall2"), {0, "ModelComponent", "yaw", "-45"}, services.locator);
    CHECK(world.GetComponent<ModelComponent>(Named("Wall2")).yaw == -45.0f);
    tinyxml2::XMLDocument doc;
    CHECK(OverrideOf(Saved(doc, "Wall2", nullptr), "ModelComponent", "yaw") == "-45");
}

TEST_CASE_FIXTURE(PrefabFixture, "A placement's overrides survive a delete and an undo") {
    Open("Room.xml");
    const std::string xml = EntityXml::SaveSubtree(world, Named("Wall1"));
    world.DestroyEntity(Named("Wall1"));
    EntityXml::LoadSubtree(world, xml, Named("Walls"), services.locator);
    tinyxml2::XMLDocument doc;
    CHECK(OverrideOf(Saved(doc, "Wall1", nullptr), "ModelComponent", "yaw") == "-45");
}

TEST_CASE_FIXTURE(PrefabFixture, "Saving a scene writes a renamed parent's new name") {
    Scene scene(services.locator);
    World& saved = *scene.GetWorld();
    const Entity tavern = saved.CreateEntity(), floor = saved.CreateEntity();
    saved.AddComponent(tavern, NameComponent("Tavern"));
    saved.AddComponent(floor, NameComponent("Floor"));
    saved.AddChild(tavern, floor);
    saved.GetComponent<NameComponent>(tavern).name = "Inn";
    REQUIRE(SaveScene(scene, dir + "Scene.xml"));

    tinyxml2::XMLDocument doc;
    REQUIRE(doc.LoadFile((dir + "Scene.xml").c_str()) == tinyxml2::XML_SUCCESS);
    std::string target;
    ForEachElement(doc.RootElement()->FirstChildElement("Entities"), "Entity", [&](tinyxml2::XMLElement* el) {
        if (auto* parent = el->FirstChildElement("ParentComponent")) target = parent->Attribute("target");
    });
    CHECK(target == "Inn");
}
