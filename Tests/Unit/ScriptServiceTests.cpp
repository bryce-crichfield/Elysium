#include <doctest/doctest.h>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include "Fakes/FakeServices.h"
#include "Fakes/MemoryFileSystem.h"
#include "Services/MessageService.h"
#include "Services/SaveService.h"
#include "Services/ScriptService.h"

using namespace Elysium;

namespace {

// A real ScriptService over an in-memory project and save.
struct ScriptFixture {
    Tests::MountedProject project;
    ServiceLocator locator;
    Tests::FakeSaveService& save;
    Services::ScriptService scripts{locator};

    explicit ScriptFixture(std::map<std::string, std::string> files = {}, std::optional<std::string> saved = {})
        : save(locator.Register<Tests::FakeSaveService, Services::ISaveService>(std::make_unique<Tests::FakeSaveService>())) {
        project.files->files = std::move(files);
        save.text = std::move(saved);
        locator.Register<Services::MessageService, Services::IMessageService>(
            std::make_unique<Services::MessageService>(locator));
        scripts.Initialize();
    }
    ~ScriptFixture() { scripts.Shutdown(); }

    sol::protected_function_result Run(const char* code) {
        return scripts.GetLua().safe_script(code, sol::script_pass_on_error);
    }
    // Whether the Lua expression `condition` is true.
    bool Holds(const std::string& condition) {
        auto result = Run(("return " + condition).c_str());
        REQUIRE_MESSAGE(result.valid(), condition);
        return result.get<bool>();
    }
    std::string Error(const char* code) {
        auto result = Run(code);
        REQUIRE_FALSE(result.valid());
        return sol::error(result).what();
    }
};

const char* const kCards = R"(<Cards>
    <Bolt name="Bolt" cost="2" speed="1.5" fast="true" tint="#5AA8FF">
        <Effects>
            <Item type="damage" amount="3"/>
            <Item type="heal" amount="1"/>
        </Effects>
        <Text>Blast a spot</Text>
    </Bolt>
    <Mend name="Mend" cost="1"/>
</Cards>)";

}  // namespace

TEST_CASE("require loads a module from the mounted project") {
    ScriptFixture f;
    f.project.files->files["Scripts/Hero.lua"] = "return { hp = 7 }";

    auto slashed = f.Run("return require('Scripts/Hero').hp");
    REQUIRE(slashed.valid());
    CHECK(slashed.get<int>() == 7);
    auto dotted = f.Run("return require('Scripts.Hero').hp");
    REQUIRE(dotted.valid());
    CHECK(dotted.get<int>() == 7);
}

TEST_CASE("require loads a folder's init.lua") {
    ScriptFixture f;
    f.project.files->files["Scripts/Battle/init.lua"] = "return 3";

    auto result = f.Run("return require('Scripts/Battle')");
    REQUIRE(result.valid());
    CHECK(result.get<int>() == 3);
}

TEST_CASE("require falls back to the engine's own scripts") {
    ScriptFixture f;

    CHECK(f.Run("return require('Scripts/Elysium/Component')").valid());
}

TEST_CASE("require reports a module it can't find or compile") {
    ScriptFixture f;
    f.project.files->files["Scripts/Broken.lua"] = "return +";

    auto missing = f.Run("require('Scripts/Nope')");
    REQUIRE_FALSE(missing.valid());
    CHECK(std::string(sol::error(missing).what()).find("Scripts/Nope.lua") != std::string::npos);

    auto broken = f.Run("require('Scripts/Broken')");
    REQUIRE_FALSE(broken.valid());
    CHECK(std::string(sol::error(broken).what()).find("Broken.lua") != std::string::npos);
}

TEST_CASE("Each file in Data is a table of its attributes and elements") {
    ScriptFixture f({{"Data/Cards.xml", kCards}, {"Data/Units.xml", "<Units><Knight str=\"6\"/></Units>"}});

    CHECK(f.Holds("Data.Cards.Bolt.name == 'Bolt'"));
    CHECK(f.Holds("Data.Cards.Bolt.Text == 'Blast a spot'"));
    CHECK(f.Holds("math.type(Data.Cards.Bolt.cost) == 'integer' and Data.Cards.Bolt.cost == 2"));
    CHECK(f.Holds("Data.Cards.Bolt.speed == 1.5"));
    CHECK(f.Holds("Data.Cards.Bolt.fast == true"));
    CHECK(f.Holds("Data.Cards.Bolt.tint == '#5AA8FF'"));
    CHECK(f.Holds("Data.Units.Knight.str == 6"));
    CHECK(f.Holds("Data.Items == nil"));
}

TEST_CASE("Item elements make a list, in order") {
    ScriptFixture f({{"Data/Cards.xml", kCards}});

    CHECK(f.Holds("#Data.Cards.Bolt.Effects == 2"));
    CHECK(f.Holds("Data.Cards.Bolt.Effects[1].type == 'damage' and Data.Cards.Bolt.Effects[2].type == 'heal'"));
}

TEST_CASE("Data can be looped over") {
    ScriptFixture f({{"Data/Cards.xml", kCards}});

    CHECK(f.Run("local n = 0 for id, card in pairs(Data.Cards) do n = n + card.cost end return n").get<int>() == 3);
    CHECK(f.Run("local n = 0 for i, e in ipairs(Data.Cards.Bolt.Effects) do n = n + e.amount * i end return n").get<int>() == 5);
}

TEST_CASE("Data can't be changed by scripts") {
    ScriptFixture f({{"Data/Cards.xml", kCards}});

    CHECK(f.Error("Data.Cards.Bolt.cost = 0").find("Data.Cards.Bolt.cost") != std::string::npos);
    CHECK(f.Error("Data.Cards.Bolt.Effects[3] = {}").find("read-only") != std::string::npos);
    CHECK(f.Error("Data.Cards = {}").find("read-only") != std::string::npos);
    CHECK(f.Holds("Data.Cards.Bolt.cost == 2"));
}

TEST_CASE("A data file that doesn't parse leaves the others") {
    ScriptFixture f({{"Data/Broken.xml", "<Cards><Bolt></Cards>"}, {"Data/Cards.xml", kCards}, {"Data/Notes.txt", "x"}});

    CHECK(f.Holds("Data.Broken == nil and Data.Notes == nil"));
    CHECK(f.Holds("Data.Cards.Mend.cost == 1"));
}

TEST_CASE("Save starts empty, and nothing is stored before a commit") {
    ScriptFixture f;

    CHECK(f.Holds("next(Save) == nil"));
    REQUIRE(f.Run("Save.Run = { wins = 1 }").valid());
    CHECK_FALSE(f.save.text);
}

TEST_CASE("A committed save comes back as it was") {
    ScriptFixture before;
    REQUIRE(before.Run(R"(
        Save.Run = { wins = 3, health = 0.1, whole = 2.0, won = false, party = { "Knight", "Archer" }, empty = {} }
        Save.Name = "007"
        Save.Note = " <a & \"b\">\nnext "
        Save["odd key: 1"] = -5
        Save.Slots = { [3] = "third" }
    )").valid());
    REQUIRE(before.Holds("SaveCommit()"));

    ScriptFixture after({}, before.save.text);
    CHECK(after.Holds("math.type(Save.Run.wins) == 'integer' and Save.Run.wins == 3"));
    CHECK(after.Holds("Save.Run.health == 0.1"));
    CHECK(after.Holds("math.type(Save.Run.whole) == 'float'"));
    CHECK(after.Holds("Save.Run.won == false"));
    CHECK(after.Holds("#Save.Run.party == 2 and Save.Run.party[2] == 'Archer'"));
    CHECK(after.Holds("next(Save.Run.empty) == nil"));
    CHECK(after.Holds("Save.Name == '007'"));
    CHECK(after.Holds("Save.Note == ' <a & \"b\">\\nnext '"));
    CHECK(after.Holds("Save['odd key: 1'] == -5"));
    CHECK(after.Holds("Save.Slots[3] == 'third'"));
}

TEST_CASE("A save holding something that can't be saved keeps the old one and names it") {
    ScriptFixture f({{"Data/Cards.xml", kCards}});
    REQUIRE(f.Holds("SaveCommit()"));
    const auto saved = f.save.text;

    for (const char* value : {"print", "0/0", "math.huge", "Data.Cards.Bolt", "{ [true] = 1 }", "{ [1.5] = 1 }", "'a\\0b'", "setmetatable({}, {})"}) {
        CAPTURE(value);
        auto result = f.Run((std::string("Save.Run = { hero = ") + value + " } return SaveCommit()").c_str());
        REQUIRE(result.valid());
        CHECK_FALSE(result.get<bool>(0));
        CHECK(result.get<std::string>(1).find("Save.Run.hero") != std::string::npos);
        CHECK(f.save.text == saved);
    }
}

TEST_CASE("A save that contains itself fails to commit") {
    ScriptFixture f;

    CHECK(f.Holds("not (function() Save.Loop = Save return (SaveCommit()) end)()"));
    CHECK_FALSE(f.save.text);
}

TEST_CASE("A commit that can't be stored says so") {
    ScriptFixture f;
    f.save.full = true;

    CHECK(f.Holds("not SaveCommit()"));
}

TEST_CASE("A damaged save is set aside, not overwritten") {
    for (const char* damaged : {"<Save><Table key=", "<Save><Number key=\"hp\" value=\"x\"/></Save>", "<Save><What key=\"a\"/></Save>", ""}) {
        CAPTURE(damaged);
        ScriptFixture f({}, damaged);
        CHECK(f.Holds("next(Save) == nil"));
        CHECK(f.save.aside == std::string(damaged));
    }
}

TEST_CASE("The save is a file, replaced whole and set aside when damaged") {
    namespace fs = std::filesystem;
    const fs::path folder = fs::temp_directory_path() / "ElysiumSaveTests" / "Game";
    fs::remove_all(folder.parent_path());
    Services::SaveService save(folder.generic_string());

    CHECK_FALSE(save.Load());
    REQUIRE(save.Store("one"));
    REQUIRE(save.Store("two"));
    CHECK(save.Load() == std::string("two"));
    CHECK(std::distance(fs::directory_iterator(folder), fs::directory_iterator()) == 1);

    save.SetAside();
    CHECK_FALSE(save.Load());
    CHECK(fs::exists(folder / "Save.broken.xml"));
    fs::remove_all(folder.parent_path());
}

TEST_CASE("A game's save folder is named after it, whatever the name holds") {
    using Services::UserSaveFolder;
    auto name = [](const char* game) { return std::filesystem::path(UserSaveFolder(game)).filename().string(); };

    CHECK(name("Battler") == "Battler");
    CHECK(name("Tom: A/B?") == "Tom_ A_B_");
    CHECK(name("..") == "Elysium");
    CHECK(name("") == "Elysium");
}
