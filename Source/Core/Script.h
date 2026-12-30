#pragma once

#include <sol/forward.hpp>
#include <optional>
#include <string>
#include "Core/Path.h"
#include "Core/Value.h"

namespace tinyxml2 {
class XMLElement;
}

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

    // A hand-written data element as a table: attributes and child elements are its fields, by
    // name, and <Item> children its list. Text that reads as a number or true/false becomes one.
    // `file` is for reporting mistakes.
    sol::table TableFromDataXml(sol::state_view lua, const tinyxml2::XMLElement& element, const std::string& file);
    // Makes `table` and every table in it refuse changes. `name` is what the errors call it.
    sol::table ReadOnlyTable(sol::state_view lua, const sol::table& table, const std::string& name);

    // Tables of numbers, strings, booleans and tables, written with their types so they read back
    // exactly. Writing stops at the first thing that can't be, naming it under `name` in `error`.
    bool TableToSaveXml(const sol::table& table, tinyxml2::XMLElement& element, const std::string& name, std::string& error);
    // Nothing if `element` isn't what TableToSaveXml writes.
    std::optional<sol::table> TableFromSaveXml(sol::state_view lua, const tinyxml2::XMLElement& element);
}
