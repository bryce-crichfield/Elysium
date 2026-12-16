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

    // Colors (Color, "#RRGGBBAA", {r,g,b,a}) become vec4 in 0..1; {x,y[,z[,w]]} becomes vecN.
    std::optional<Value> ValueFromLua(const sol::object& v);
    // vec4 comes back as a Color: nearly every vec4 is one.
    sol::object ValueToLua(sol::state_view lua, const Value& value);
}
