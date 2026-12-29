#include <doctest/doctest.h>
#include <memory>
#include "Core/Assets/ModelAsset.h"
#include "Core/Assets/TimelineAsset.h"
#include "Core/FileSystem.h"
#include "Core/Prefab.h"
#include "Core/Scene.h"
#include "Core/Sprite.h"
#include "Core/Xml.h"
#include "Fakes/MemoryFileSystem.h"
#include "raylib.h"

using namespace Elysium;

using Tests::MountedProject;

TEST_CASE("ReadFile reads project paths through the mounted file system") {
    MountedProject project;
    project.files->files["Scripts/Hero.lua"] = "return 1";

    auto text = ReadFile(Path("Scripts/Hero.lua"));
    REQUIRE(text);
    CHECK(*text == "return 1");
    CHECK(FileExists(Path("Scripts/Hero.lua")));
    CHECK_FALSE(ReadFile(Path("Scripts/Missing.lua")));
    CHECK_FALSE(FileExists(Path("Scripts/Missing.lua")));
}

TEST_CASE("ListFiles lists a project folder's own files") {
    MountedProject project;
    project.files->files["Sounds/Hit.wav"] = "";
    project.files->files["Sounds/Music/Theme.ogg"] = "";

    auto files = ListFiles(Path("Sounds/"));
    REQUIRE(files.size() == 1);
    CHECK(files[0] == Path("Sounds/Hit.wav"));
}

TEST_CASE("Project files resolve however the path was spelled") {
    MountedProject project;
    project.files->files["Scenes/Town.xml"] = "<Scene/>";

    CHECK(ReadFile(Path("Scenes\\Town.xml")));
    CHECK(ReadFile(Path("./Scenes/Town.xml")));
}

TEST_CASE("A path's extension is lowercase, with its dot") {
    CHECK(Path("Textures/Hero.v2.PNG").GetExtension() == ".png");
    CHECK(Path("Fonts.d/Ui").GetExtension() == "");
}

TEST_CASE("LoadXml parses a document from the mounted project") {
    MountedProject project;
    project.files->files["Config/Game.xml"] = "<Game speed=\"2\"/>";

    tinyxml2::XMLDocument doc;
    REQUIRE(LoadXml(Path("Config/Game.xml"), doc));
    CHECK(doc.FirstChildElement("Game")->IntAttribute("speed") == 2);

    tinyxml2::XMLDocument missing;
    CHECK_FALSE(LoadXml(Path("Config/Missing.xml"), missing));
}

TEST_CASE("Scene preloads are read from the mounted project") {
    MountedProject project;
    project.files->files["Scenes/Town.xml"] =
        "<Scene><SceneScript path=\"Scripts/Town.lua\"/>"
        "<Preload><Asset path=\"Sprites/Hero.xml\"/></Preload></Scene>";

    CHECK(ScenePath("Town") == Path("Scenes/Town.xml"));
    ScenePreloads preloads = ReadScenePreloads(ScenePath("Town"));
    CHECK(preloads.script == "Scripts/Town.lua");
    REQUIRE(preloads.assets.size() == 1);
    CHECK(preloads.assets[0] == "Sprites/Hero.xml");
}

TEST_CASE("Sprites load from the mounted project") {
    MountedProject project;
    project.files->files["Sprites/Hero.xml"] =
        "<Sprite name=\"Hero\" originY=\"1\"><Sheet name=\"Idle\" path=\"Sprites/Hero.png\" rows=\"1\" columns=\"4\"/></Sprite>";

    Sprite sprite = Sprite::LoadFromXml(Path("Sprites/Hero.xml"));
    CHECK(sprite.name == "Hero");
    CHECK(sprite.originY == 1.0f);
    REQUIRE(sprite.sheets.count("Idle") == 1);
    CHECK(sprite.sheets["Idle"].cols == 4);
}

TEST_CASE("Prefabs load from the mounted project") {
    MountedProject project;
    project.files->files["Prefabs/Unit.xml"] =
        "<Prefab><Parameters><Parameter name=\"Hp\" entity=\"0\" component=\"HealthComponent\" field=\"hp\"/>"
        "</Parameters><Entities/></Prefab>";

    Prefab prefab;
    REQUIRE(prefab.Load(Path("Prefabs/Unit.xml")));
    CHECK(prefab.FindParameter("Hp"));

    Prefab missing;
    CHECK_FALSE(missing.Load(Path("Prefabs/Missing.xml")));
}

TEST_CASE("Timelines load from the mounted project") {
    MountedProject project;
    project.files->files["Timelines/Fade.xml"] = "<Timeline duration=\"1\"/>";

    TimelineAsset asset{Path("Timelines/Fade.xml")};
    CHECK(asset.Load());

    TimelineAsset missing{Path("Timelines/Missing.xml")};
    CHECK_FALSE(missing.Load());
}

TEST_CASE("A glTF loads its external buffer, and fails if the file is shorter than declared") {
    MountedProject project;
    project.files->files["Models/Tree.gltf"] =
        R"({"asset":{"version":"2.0"},"buffers":[{"uri":"Tree.bin","byteLength":8}]})";

    project.files->files["Models/Tree.bin"] = "12345678";
    CHECK(ModelAsset(Path("Models/Tree.gltf")).Load());
    project.files->files["Models/Tree.bin"] = "1234";
    CHECK_FALSE(ModelAsset(Path("Models/Tree.gltf")).Load());
}

TEST_CASE("A model of a format the engine doesn't read fails to load") {
    MountedProject project;
    project.files->files["Models/Crate.obj"] = "v 0 0 0";

    CHECK_FALSE(ModelAsset(Path("Models/Crate.obj")).Load());
}

TEST_CASE("Engine files are read through their own mount") {
    Tests::MountedEngine engine;
    engine.files->files["Shaders/Fx.glsl"] = "void main(){}";
    const Path shader("Shaders/Fx.glsl", PathRoot::Engine);

    CHECK(ReadFile(shader) == std::string("void main(){}"));
    CHECK(FileExists(shader));
    auto listed = ListFiles(Path("Shaders", PathRoot::Engine));
    REQUIRE(listed.size() == 1);
    CHECK(listed[0] == shader);
}

TEST_CASE("raylib's own loads of engine files come through the mount") {
    Tests::MountedEngine engine;
    engine.files->files["Shaders/Fx.glsl"] = "packed";
    InstallRaylibFileCallbacks();

    char* text = ::LoadFileText(Path("Shaders/Fx.glsl", PathRoot::Engine).c_str());
    SetLoadFileDataCallback(nullptr);
    SetLoadFileTextCallback(nullptr);

    REQUIRE(text);
    CHECK(std::string(text) == "packed");
    ::UnloadFileText(text);
}
