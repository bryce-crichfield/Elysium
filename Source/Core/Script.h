#pragma once

#include <sol/forward.hpp>
#include <optional>
#include <string>
#include "Core/Path.h"
#include "Core/Value.h"

namespace Elysium {
    struct Script {
        std::string source;
        Path path;
    };

    struct ScriptResult {
        bool success = false;
        std::string error;
    };

    // Concept for components that can be bound to Lua
    template<typename T>
    concept Scriptable = requires(sol::usertype<T>& ut) {
        { T::BindLua(ut) } -> std::same_as<void>;
    };

    // Concept for components that can set values from Lua objects (for loading/initializing from Lua tables)
    template<typename T>
    concept LuaSettable = requires(T& c, sol::object v) {
        { T::SetFromLua(c, v) } -> std::same_as<void>;
    };

    // Lua -> Value. Numbers become floats; colors (a Color, a "#RRGGBBAA" string, or an
    // {r,g,b,a} table in 0..255) become vec4 in 0..1; {x,y[,z[,w]]} tables become vecN.
    std::optional<Value> ValueFromLua(const sol::object& v);

    // Value -> Lua. vec4 comes back as a Color (0..255): nearly every vec4 is a color, and it
    // round-trips through ValueFromLua.
    sol::object ValueToLua(sol::state_view lua, const Value& value);
}
