#include <doctest/doctest.h>
#include <filesystem>
#include <fstream>
#include "Core/CommandLine.h"
#include "Core/Packaging.h"
#include "Core/Path.h"
#include "Core/Project.h"

using namespace Elysium;
namespace fs = std::filesystem;

namespace {

// A small project on disk, removed after the test.
struct PackFixture {
    fs::path base = fs::temp_directory_path() / "ElysiumPackTests";
    std::string dir = (base / "Game").generic_string() + "/";
    std::string pack = (base / "out" / "Game.pack").generic_string();
    std::string oldRoot = Path::GetAssetsRoot();
    std::string error;

    PackFixture() {
        fs::remove_all(base);
        Add("Project.xml", "<Project name=\"Game\"><EntryScene>Town</EntryScene></Project>");
        Add("Scenes/Town.xml", "<Scene/>");
        Add("Sounds/Hit.wav", std::string("RIFF\0\r\n\x1a\xff", 9));
        Add("Sounds/Music/Theme.ogg", "");
    }
    ~PackFixture() {
        Path::SetAssetsRoot(oldRoot);
        MountProjectFiles(nullptr);
        fs::remove_all(base);
    }

    void Add(const std::string& file, const std::string& bytes) {
        const fs::path path = fs::path(dir) / file;
        fs::create_directories(path.parent_path());
        std::ofstream(path, std::ios::binary) << bytes;
    }
    std::shared_ptr<PackFileSystem> Packed() {
        REQUIRE(WriteProjectPack(dir, pack, error));
        auto files = PackFileSystem::Open(pack, error);
        REQUIRE(files);
        return files;
    }
};

// A project, an engine build beside it, and a place to export to; removed after the test.
struct ExportFixture {
    fs::path base = fs::temp_directory_path() / "ElysiumExportTests";
    std::string project = (base / "Game").generic_string() + "/";
    std::string exe = (base / "Build" / "Elysium.exe").generic_string();
    std::string assets = (base / "Build" / "Assets").generic_string() + "/";
    fs::path out = base / "Dist";
    std::string error;

    ExportFixture() {
        fs::remove_all(base);
        Add(base / "Game" / "Project.xml", "<Project/>");
        Add(exe, "MZ");
        Add(fs::path(assets) / "Fonts" / "Ui.ttf", "font");
    }
    ~ExportFixture() { fs::remove_all(base); }

    static void Add(const fs::path& path, const std::string& bytes) {
        fs::create_directories(path.parent_path());
        std::ofstream(path, std::ios::binary) << bytes;
    }
    bool Export() { return ExportGame(project, exe, assets, out.generic_string(), error); }
};

}  // namespace

TEST_CASE("A pack reads back the project's files byte for byte") {
    PackFixture f;
    auto files = f.Packed();

    CHECK(files->Read("Sounds/Hit.wav") == std::string("RIFF\0\r\n\x1a\xff", 9));
    CHECK(files->Read("Scenes/Town.xml") == std::string("<Scene/>"));
    CHECK(files->Read("Sounds/Music/Theme.ogg") == std::string());
    CHECK(files->Exists("Project.xml"));
    CHECK_FALSE(files->Exists("Scenes"));
    CHECK_FALSE(files->Read("Scenes/Missing.xml"));
}

TEST_CASE("A pack lists a folder's own files") {
    PackFixture f;

    CHECK(f.Packed()->List("Sounds") == std::vector<std::string>{"Sounds/Hit.wav"});
}

TEST_CASE("A pack holds every file of the project but its docs, hidden files and packs") {
    PackFixture f;
    f.Add("Assets/Shaders/Fire.fs", "x");
    f.Add("Settings.xml", "x");
    f.Add("Docs/Notes.md", "x");
    f.Add(".git/HEAD", "x");
    f.Add("Old.pack", "x");
    auto files = f.Packed();

    CHECK(files->Exists("Assets/Shaders/Fire.fs"));
    CHECK(files->Exists("Settings.xml"));
    CHECK_FALSE(files->Exists("Docs/Notes.md"));
    CHECK_FALSE(files->Exists(".git/HEAD"));
    CHECK_FALSE(files->Exists("Old.pack"));
}

TEST_CASE("A pack finds files whatever the case, as Windows does") {
    PackFixture f;
    auto files = f.Packed();

    CHECK(files->Read("scenes/TOWN.xml") == std::string("<Scene/>"));
    CHECK(files->Exists("SOUNDS/hit.wav"));
    CHECK(files->List("sounds").size() == 1);
}

TEST_CASE("Packing again replaces the pack") {
    PackFixture f;
    f.Packed();
    f.Add("Scenes/Town.xml", "<Scene name=\"New\"/>");

    CHECK(f.Packed()->Read("Scenes/Town.xml") == std::string("<Scene name=\"New\"/>"));
}

TEST_CASE("A project packs and opens under a folder with accents") {
    PackFixture f;
    const std::string pack = (f.base / u8"Jos\u00e9" / "Game.pack").generic_string();

    REQUIRE(WriteProjectPack(f.dir, pack, f.error));
    auto files = PackFileSystem::Open(pack, f.error);
    REQUIRE(files);
    CHECK(files->Read("Scenes/Town.xml") == std::string("<Scene/>"));
}

TEST_CASE("A project can't take the engine pack's name") {
    PackFixture f;

    CHECK_FALSE(WriteProjectPack(f.dir, (f.base / "engine.pack").generic_string(), f.error));
    CHECK_FALSE(f.error.empty());
    CHECK_FALSE(fs::exists(f.base / "engine.pack"));
}

TEST_CASE("The engine's pack isn't written beside its loose assets, which it would hide") {
    PackFixture f;
    f.Add("../Assets/Fonts/Ui.ttf", "font");

    CHECK_FALSE(WriteEnginePack((f.base / "Assets").generic_string() + "/", (f.base / "Engine.pack").generic_string(), f.error));
    CHECK_FALSE(f.error.empty());
    CHECK_FALSE(fs::exists(f.base / "Engine.pack"));
}

TEST_CASE("Packing a game writes the engine's pack beside the project's, or neither") {
    PackFixture f;
    f.Add("../Assets/Fonts/Ui.ttf", "font");
    const std::string assets = (f.base / "Assets").generic_string() + "/";

    CHECK(WritePacks(f.dir, assets, f.pack, f.error));
    CHECK(fs::exists(f.pack));
    CHECK(fs::exists(f.base / "out" / "Engine.pack"));

    CHECK_FALSE(WritePacks(f.dir, assets, (f.base / "Game.pack").generic_string(), f.error));
    CHECK_FALSE(fs::exists(f.base / "Game.pack"));
}

TEST_CASE("Packing something that isn't a project fails and writes nothing") {
    PackFixture f;

    CHECK_FALSE(WriteProjectPack((f.base / "Nowhere").generic_string() + "/", f.pack, f.error));
    CHECK_FALSE(f.error.empty());
    CHECK_FALSE(fs::exists(f.pack));
}

TEST_CASE("Opening a file that isn't a whole pack fails") {
    PackFixture f;
    f.Packed();

    CHECK_FALSE(PackFileSystem::Open(f.dir + "Scenes/Town.xml", f.error));
    CHECK_FALSE(f.error.empty());

    fs::resize_file(f.pack, fs::file_size(f.pack) - 1);
    CHECK_FALSE(PackFileSystem::Open(f.pack, f.error));
}

TEST_CASE("The default pack is named after the project's folder") {
    CHECK(fs::path(DefaultPackPath("C:/Games/Battler/")).generic_string() == "Packs/Battler.pack");
}

TEST_CASE("A project opens from its folder or from its pack") {
    PackFixture f;
    f.Packed();

    for (const std::string& path : {f.dir + "Project.xml", f.pack}) {
        ProjectConfig project;
        REQUIRE(OpenProject(path, project));
        CHECK(project.entryScene == "Town");
        CHECK(Path::GetAssetsRoot() == project.rootDir);
        CHECK(ReadFile(Path("Scenes/Town.xml")) == std::string("<Scene/>"));
    }
}

TEST_CASE("A project's data stays out of its pack, as files beside it that can be edited") {
    PackFixture f;
    f.Add("Data/Cards.xml", "<Cards/>");
    auto files = f.Packed();
    const fs::path data = f.base / "out" / "GameData";

    CHECK_FALSE(files->Exists("Data/Cards.xml"));
    CHECK(fs::is_regular_file(data / "Cards.xml"));

    ProjectConfig project;
    REQUIRE(OpenProject(f.pack, project));
    f.Add("../out/GameData/Cards.xml", "<Cards edited=\"true\"/>");
    f.Add("../out/GameData/Items.xml", "<Items/>");
    CHECK(ReadFile(Path("Data/Cards.xml")) == std::string("<Cards edited=\"true\"/>"));
    CHECK(FileExists(Path("Data/Items.xml")));
    CHECK(ListFiles(Path("Data")).size() == 2);
    CHECK(ListFiles(Path("Data")).front().GetRelativePath().rfind("Data/", 0) == 0);
    CHECK(ReadFile(Path("Scenes/Town.xml")) == std::string("<Scene/>"));
}

TEST_CASE("Packing again replaces the data beside the pack") {
    PackFixture f;
    f.Add("Data/Cards.xml", "<Cards/>");
    f.Packed();
    f.Add("Data/Cards.xml", "<Cards new=\"true\"/>");
    f.Packed();

    CHECK(DirectoryFileSystem((f.base / "out" / "GameData").generic_string() + "/").Read("Cards.xml") ==
          std::string("<Cards new=\"true\"/>"));
}

TEST_CASE("A project that can't be opened leaves the open one in place") {
    PackFixture f;
    ProjectConfig project;
    REQUIRE(OpenProject(f.dir + "Project.xml", project));

    ProjectConfig broken;
    f.Add("Broken.pack", "not a pack");
    CHECK_FALSE(OpenProject(f.dir + "Missing.xml", broken));
    CHECK_FALSE(OpenProject(f.dir + "Broken.pack", broken));
    CHECK(Path::GetAssetsRoot() == f.dir);
    CHECK(FileExists(Path("Scenes/Town.xml")));
}

TEST_CASE("Full paths under a pack map back to project paths") {
    PackFixture f;
    f.Packed();

    ProjectConfig project;
    REQUIRE(OpenProject(f.pack, project));
    CHECK(Path::FromFullPath(Path("Scenes/Town.xml").GetFullPath()).GetRelativePath() == "Scenes/Town.xml");
    // A prefab names others relative to its own folder.
    CHECK(Path::FromFullPath(project.rootDir + "Prefabs/Props/../Wall.xml").GetRelativePath() == "Prefabs/Wall.xml");
}

TEST_CASE("--pack asks for a pack, optionally saying where") {
    auto parse = [](std::vector<std::string> args) {
        std::vector<char*> argv{const_cast<char*>("Elysium")};
        for (auto& arg : args)
            argv.push_back(arg.data());
        return CommandLine::Parse(static_cast<int>(argv.size()), argv.data());
    };

    CHECK_FALSE(parse({}).packPath);
    CHECK(parse({"--Pack"}).packPath == std::string());
    CHECK(parse({"--pack=out/Game.pack"}).packPath == std::string("out/Game.pack"));
}

TEST_CASE("The engine's pack holds its assets but not the editor's") {
    PackFixture f;
    const fs::path assets = f.base / "Assets";
    f.Add("../Assets/Scripts/Elysium/Component.lua", "return {}");
    f.Add("../Assets/Fonts/Ui.ttf", "font");
    f.Add("../Assets/Editor/Themes/Dark.xml", "<Theme/>");

    REQUIRE(WriteEnginePack(assets.generic_string(), f.pack, f.error));
    auto files = PackFileSystem::Open(f.pack, f.error);
    REQUIRE(files);
    CHECK(files->Read("Scripts/Elysium/Component.lua") == std::string("return {}"));
    CHECK(files->Exists("Fonts/Ui.ttf"));
    CHECK_FALSE(files->Exists("Editor/Themes/Dark.xml"));
}

TEST_CASE("An export holds the exe, the engine's pack and the game's") {
    ExportFixture f;
    REQUIRE(f.Export());

    CHECK(fs::is_regular_file(f.out / "Game.exe"));
    auto engine = PackFileSystem::Open((f.out / "Engine.pack").generic_string(), f.error);
    REQUIRE(engine);
    CHECK(engine->Exists("Fonts/Ui.ttf"));
    CHECK_FALSE(fs::exists(f.out / "Assets"));
    CHECK(PackFileSystem::Open((f.out / "Game.pack").generic_string(), f.error));
    CHECK(FindProjectPack(f.out.generic_string()) == (f.out / "Game.pack").generic_string());
}

TEST_CASE("An export holds the game's data as loose files") {
    ExportFixture f;
    f.Add(f.base / "Game" / "Data" / "Cards.xml", "<Cards/>");
    REQUIRE(f.Export());

    CHECK(fs::is_regular_file(f.out / "GameData" / "Cards.xml"));
}

TEST_CASE("An export carries the runtime DLL a Tracy build needs") {
    ExportFixture f;
    f.Add(f.base / "Build" / "libwinpthread-1.dll", "MZ");
    REQUIRE(f.Export());

    CHECK(fs::is_regular_file(f.out / "libwinpthread-1.dll"));
}

TEST_CASE("An export whose exe can't be replaced leaves the packs alone") {
    ExportFixture f;
    REQUIRE(f.Export());
    f.Add(f.base / "Game" / "Scenes" / "New.xml", "<Scene/>");
    fs::remove(f.out / "Game.exe");
    fs::create_directories(f.out / "Game.exe");  // stands in for an exe that is still running

    CHECK_FALSE(f.Export());
    auto game = PackFileSystem::Open((f.out / "Game.pack").generic_string(), f.error);
    REQUIRE(game);
    CHECK_FALSE(game->Exists("Scenes/New.xml"));
}

TEST_CASE("An export can't go inside the project, whose next pack would include it") {
    ExportFixture f;
    f.out = f.base / "Game" / "Dist";

    CHECK_FALSE(f.Export());
    CHECK_FALSE(f.error.empty());
    CHECK_FALSE(fs::exists(f.out));
}

TEST_CASE("Exporting without a built exe or engine assets fails") {
    ExportFixture f;
    f.exe += ".missing";
    CHECK_FALSE(f.Export());
    CHECK_FALSE(f.error.empty());

    ExportFixture g;
    g.assets += "missing/";
    CHECK_FALSE(g.Export());
    CHECK_FALSE(g.error.empty());
}

TEST_CASE("A folder's pack is only found when there is exactly one") {
    ExportFixture f;
    const std::string dir = (f.base / "Game").generic_string();
    CHECK_FALSE(FindProjectPack(dir));

    f.Add(f.base / "Game" / "engine.pack", "");
    CHECK_FALSE(FindProjectPack(dir));
    f.Add(f.base / "Game" / "A.pack", "");
    CHECK(FindProjectPack(dir) == dir + "/A.pack");
    f.Add(f.base / "Game" / "B.pack", "");
    CHECK_FALSE(FindProjectPack(dir));
}

TEST_CASE("The default export is named after the project's folder") {
    CHECK(DefaultExportPath("C:/Games/Battler/") == "Dist/Battler");
}

TEST_CASE("--export asks for an export, and no --project is given by default") {
    char name[] = "Elysium";
    char flag[] = "--export";
    char* argv[] = {name, flag};
    const CommandLineArgs args = CommandLine::Parse(2, argv);

    CHECK(args.exportPath == std::string());
    CHECK(args.projectPath.empty());
}
