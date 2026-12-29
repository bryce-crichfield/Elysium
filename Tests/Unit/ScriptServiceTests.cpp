#include <doctest/doctest.h>
#include <memory>
#include <string>
#include "Fakes/MemoryFileSystem.h"
#include "Services/MessageService.h"
#include "Services/ScriptService.h"

using namespace Elysium;

namespace {

// A real ScriptService over an in-memory project.
struct ScriptFixture {
    Tests::MountedProject project;
    ServiceLocator locator;
    Services::ScriptService scripts{locator};

    ScriptFixture() {
        locator.Register<Services::MessageService, Services::IMessageService>(
            std::make_unique<Services::MessageService>(locator));
        scripts.Initialize();
    }
    ~ScriptFixture() { scripts.Shutdown(); }

    sol::protected_function_result Run(const char* code) {
        return scripts.GetLua().safe_script(code, sol::script_pass_on_error);
    }
};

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
