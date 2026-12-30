#include "Core/Script.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <sol/sol.hpp>
#include "Core/Log.h"
#include "Core/Xml.h"

namespace Elysium {

std::optional<Value> ValueFromLua(const sol::object& v) {
    if (v.is<bool>())
        return Value{v.as<bool>()};
    if (v.is<double>())
        return Value{(float)v.as<double>()};
    if (v.is<Color>())
        return Value{v.as<Color>()};
    if (v.is<std::string>())
        return Value{ParseHexColor(v.as<std::string>(), Colors::White)};
    if (v.is<Vector2>())
        return Value{v.as<Vector2>()};
    if (!v.is<sol::table>())
        return std::nullopt;

    sol::table t = v.as<sol::table>();
    if (t["r"].valid()) {
        return Value{Color{(unsigned char)t.get_or("r", 255), (unsigned char)t.get_or("g", 255),
                           (unsigned char)t.get_or("b", 255), (unsigned char)t.get_or("a", 255)}};
    }
    float x = t.get_or("x", 0.0f), y = t.get_or("y", 0.0f);
    if (t["w"].valid())
        return Value{Vector4{x, y, t.get_or("z", 0.0f), t.get_or("w", 0.0f)}};
    if (t["z"].valid())
        return Value{Vector3{x, y, t.get_or("z", 0.0f)}};
    return Value{Vector2{x, y}};
}

sol::object ValueToLua(sol::state_view lua, const Value& value) {
    if (value.Is<bool>())
        return sol::make_object(lua, value.As<bool>());
    if (value.Is<int>())
        return sol::make_object(lua, value.As<int>());
    if (value.Is<float>())
        return sol::make_object(lua, value.As<float>());
    if (value.Is<Vector2>())
        return sol::make_object(lua, value.As<Vector2>());
    if (value.Is<Vector3>()) {
        Vector3 v = value.As<Vector3>();
        return sol::make_object(lua, lua.create_table_with("x", v.x, "y", v.y, "z", v.z));
    }
    Vector4 v = value.As<Vector4>();
    auto channel = [](float f) { return (unsigned char)std::clamp(f * 255.0f + 0.5f, 0.0f, 255.0f); };
    return sol::make_object(lua, Color{channel(v.x), channel(v.y), channel(v.z), channel(v.w)});
}

namespace {

// `text` as Lua reads a number, integer or float; nil if it isn't one.
sol::object NumberFromText(sol::state_view lua, const char* text) {
    if (lua_stringtonumber(lua, text) == 0)
        return sol::nil;
    return sol::stack::pop<sol::object>(lua);
}

// sol's is<lua_Integer>() accepts floats too.
bool IsInteger(const sol::object& value) {
    value.push();
    const bool integer = lua_isinteger(value.lua_state(), -1);
    lua_pop(value.lua_state(), 1);
    return integer;
}

// The shortest text that NumberFromText reads back as the same number of the same kind.
std::string NumberText(const sol::object& number) {
    if (IsInteger(number))
        return std::to_string(number.as<lua_Integer>());
    char buffer[32];
    const auto end = std::to_chars(buffer, buffer + sizeof(buffer), number.as<double>()).ptr;
    const std::string text(buffer, end);
    return text.find_first_of(".e") == std::string::npos ? text + ".0" : text;
}

sol::object DataValue(sol::state_view lua, const char* text) {
    const std::string value = text ? text : "";
    if (value == "true" || value == "false")
        return sol::make_object(lua, value == "true");
    sol::object number = NumberFromText(lua, value.c_str());
    return number.valid() ? number : sol::make_object(lua, value);
}

constexpr int kMaxSaveDepth = 64;

// Whether XML can hold `text`.
bool IsXmlText(const std::string& text) {
    return std::none_of(text.begin(), text.end(), [](unsigned char c) { return c < 0x20 && c != '\n' && c != '\t'; });
}

// The type and text a save stores `value` as; nothing if it isn't a number, boolean or string it can hold.
std::optional<std::pair<const char*, std::string>> SaveScalar(const sol::object& value) {
    if (value.get_type() == sol::type::boolean)
        return std::pair("Boolean", std::string(value.as<bool>() ? "true" : "false"));
    if (value.get_type() == sol::type::number && std::isfinite(value.as<double>()))
        return std::pair("Number", NumberText(value));
    if (value.get_type() == sol::type::string && IsXmlText(value.as<std::string>()))
        return std::pair("Text", value.as<std::string>());
    return std::nullopt;
}

bool WriteSaveTable(const sol::table& table, tinyxml2::XMLElement& element, const std::string& name, int depth, std::string& error) {
    if (depth > kMaxSaveDepth) {
        error = name.substr(0, 60) + "... is nested too deep, or contains itself";
        return false;
    }
    // A read-only Data table keeps its fields out of reach here and would save as empty.
    if (table[sol::metatable_key].valid()) {
        error = name + " has a metatable; save plain tables (for Data, the name to look it up by)";
        return false;
    }

    for (const auto& [key, value] : table) {
        const bool index = IsInteger(key);
        if (!index && key.get_type() != sol::type::string) {
            error = name + " has a key that isn't a string or an integer";
            return false;
        }
        const std::string keyText = index ? NumberText(key) : key.as<std::string>();
        const std::string path = index ? name + "[" + keyText + "]" : name + "." + keyText;

        const bool nested = value.get_type() == sol::type::table;
        const auto scalar = SaveScalar(value);
        if ((!nested && !scalar) || !IsXmlText(keyText)) {
            error = path + " can't be saved; only numbers, text, booleans and tables of them can";
            return false;
        }

        tinyxml2::XMLElement* child = element.InsertNewChildElement(nested ? "Table" : scalar->first);
        child->SetAttribute(index ? "index" : "key", keyText.c_str());
        if (scalar)
            child->SetAttribute("value", scalar->second.c_str());
        else if (!WriteSaveTable(value.as<sol::table>(), *child, path, depth + 1, error))
            return false;
    }
    return true;
}

}  // namespace

sol::table TableFromDataXml(sol::state_view lua, const tinyxml2::XMLElement& element, const std::string& file) {
    sol::table table = lua.create_table();
    const auto set = [&](const char* name, const sol::object& value, int line) {
        if (table[name].valid())
            LOG_WARNINGF("Data", "%s:%d: <%s> has more than one '%s'; the last is used", file.c_str(), line, element.Name(), name);
        table[name] = value;
    };

    for (const auto* attribute = element.FirstAttribute(); attribute; attribute = attribute->Next())
        set(attribute->Name(), DataValue(lua, attribute->Value()), attribute->GetLineNum());
    int items = 0;
    for (const auto* child = element.FirstChildElement(); child; child = child->NextSiblingElement()) {
        const bool scalar = !child->FirstAttribute() && !child->FirstChildElement() && child->GetText();
        const sol::object value = scalar ? DataValue(lua, child->GetText()) : sol::object(TableFromDataXml(lua, *child, file));
        if (std::string(child->Name()) == "Item")
            table[++items] = value;
        else
            set(child->Name(), value, child->GetLineNum());
    }
    return table;
}

sol::table ReadOnlyTable(sol::state_view lua, const sol::table& table, const std::string& name) {
    // An empty stand-in in front of the values, so that every assignment reaches __newindex.
    static constexpr const char* kSource = R"(
        local function ReadOnly(values, name)
            for key, value in next, values do
                if type(value) == "table" then values[key] = ReadOnly(value, name .. "." .. tostring(key)) end
            end
            return setmetatable({}, {
                __index = values,
                __newindex = function(_, key) error(name .. "." .. tostring(key) .. " can't be set: it is read-only", 2) end,
                __len = function() return #values end,
                __pairs = function() return next, values end,
                __metatable = false,
            })
        end
        return ReadOnly(...)
    )";
    return lua.load(kSource).get<sol::protected_function>()(table, name);
}

bool TableToSaveXml(const sol::table& table, tinyxml2::XMLElement& element, const std::string& name, std::string& error) {
    return WriteSaveTable(table, element, name, 0, error);
}

std::optional<sol::table> TableFromSaveXml(sol::state_view lua, const tinyxml2::XMLElement& element) {
    sol::table table = lua.create_table();
    for (const auto* child = element.FirstChildElement(); child; child = child->NextSiblingElement()) {
        const std::string tag = child->Name();
        const char* key = child->Attribute("key");
        const char* index = child->Attribute("index");
        const char* text = child->Attribute("value");
        if (!key && !index)
            return std::nullopt;

        sol::object value;
        if (tag == "Table") {
            auto nested = TableFromSaveXml(lua, *child);
            if (!nested)
                return std::nullopt;
            value = *nested;
        } else if (text && tag == "Number") {
            value = NumberFromText(lua, text);
        } else if (text && tag == "Boolean") {
            value = sol::make_object(lua, std::string(text) == "true");
        } else if (text && tag == "Text") {
            value = sol::make_object(lua, std::string(text));
        }
        const sol::object field = key ? sol::make_object(lua, std::string(key)) : NumberFromText(lua, index);
        if (!value.valid() || !field.valid())
            return std::nullopt;
        table[field] = value;
    }
    return table;
}

}  // namespace Elysium
