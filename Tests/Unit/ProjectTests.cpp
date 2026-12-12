#include <doctest/doctest.h>

#include "Core/Project.h"

using namespace Elysium;

TEST_CASE("ScriptLanguage parses the names a Project.xml uses") {
    CHECK(ParseScriptLanguage("Lua") == ScriptLanguage::Lua);
    CHECK(ParseScriptLanguage("CSharp") == ScriptLanguage::CSharp);
    CHECK_FALSE(ParseScriptLanguage("Python").has_value());
    CHECK_FALSE(ParseScriptLanguage("").has_value());
}

TEST_CASE("A project scripts in Lua unless it says otherwise") {
    CHECK(ProjectConfig{}.scriptLanguage == ScriptLanguage::Lua);
}
