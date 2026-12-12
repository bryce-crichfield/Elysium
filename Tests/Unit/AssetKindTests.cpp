#include <doctest/doctest.h>

#include "Core/AssetKind.h"

using namespace Elysium;

TEST_CASE("Lua and C# files under Scripts/ are scripts") {
    CHECK(AssetKindOf("Scripts/Ball.lua") == AssetKind::Script);
    CHECK(AssetKindOf("Scripts/Ball.cs") == AssetKind::Script);
    CHECK_FALSE(AssetKindOf("Scripts/Scripts.csproj").has_value());
}
