#include "Core/Script.h"

#include <algorithm>
#include <sol/sol.hpp>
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

}  // namespace Elysium
