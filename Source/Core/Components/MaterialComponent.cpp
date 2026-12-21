#include "Core/Components/MaterialComponent.h"
#include "Core/Components/ShaderComponent.h"
#include "Core/Assets/ShaderAsset.h"
#include "Core/ComponentRegistry.h"
#include "Core/ServiceLocator.h"
#include "Core/Graphics.h"
#include "Core/Shader.h"
#include "Core/Xml.h"
#include "Interfaces/IAssetService.h"

#include <algorithm>
#include <filesystem>
#include <optional>

namespace Elysium {
    void MaterialComponent::SaveXml(const MaterialComponent& c, XMLBuilder& builder) {
        auto el = builder.AddElement("MaterialComponent")
            .SetAttribute("padding", c.padding)
            .SetAttribute("enabled", c.enabled);
        for (const MaterialLayer& layer : c.layers) {
            auto layerEl = el.AddElement("Layer")
                .SetAttribute("material", layer.material.c_str())
                .SetAttribute("enabled", layer.enabled);
            if (!layer.texturePath.empty()) layerEl.SetAttribute("texture", layer.texturePath.c_str());
            SaveUniformOverrides(layerEl, layer.overrides);
        }
    }

    void MaterialComponent::LoadXml(MaterialComponent& c, tinyxml2::XMLElement* el, ServiceLocator& services) {
        auto& assetService = services.Get<Elysium::Services::IAssetService>();

        c.padding = el->FloatAttribute("padding", 0.0f);
        c.enabled = el->BoolAttribute("enabled", true);
        c.layers.clear();

        for (auto* layerEl = el->FirstChildElement("Layer"); layerEl; layerEl = layerEl->NextSiblingElement("Layer")) {
            MaterialLayer layer;
            if (const char* material = layerEl->Attribute("material")) layer.material = material;
            layer.enabled = layerEl->BoolAttribute("enabled", true);
            if (const char* texture = layerEl->Attribute("texture")) layer.texturePath = texture;
            if (!layer.texturePath.empty()) assetService.LoadAsset<Texture>(Path(layer.texturePath));
            LoadUniformOverrides(layerEl, layer.overrides);
            c.layers.push_back(std::move(layer));
        }
    }

    // Lua:
    //   local mat = GetComponent(entity, "Material")
    //   local flat = mat:Layer("Flat")          -- first layer using that material, or nil
    //   flat:Set("uColor", "#FF8800FF")         -- or a Color, {r,g,b,a}, number, {x,y}
    //   local c = flat:Get("uColor")            -- nil until set (the shader default applies)
    //   flat.enabled = false
    //   mat:LayerAt(1), mat.layerCount           -- positional access, 1-based
    void MaterialComponent::BindLua(sol::usertype<MaterialComponent>& ut) {
        ut["padding"] = &MaterialComponent::padding;
        ut["enabled"] = &MaterialComponent::enabled;
        ut["layerCount"] = sol::readonly_property([](MaterialComponent& c) { return (int)c.layers.size(); });
        ut["Layer"] = [](MaterialComponent& c, const std::string& material) -> MaterialLayer* {
            for (MaterialLayer& layer : c.layers) {
                if (layer.material == material) return &layer;
            }
            return nullptr;
        };
        ut["LayerAt"] = [](MaterialComponent& c, int index) -> MaterialLayer* {
            if (index < 1 || index > (int)c.layers.size()) return nullptr;
            return &c.layers[index - 1];
        };

        sol::state_view lua(ut.lua_state());
        auto layerType = lua.new_usertype<MaterialLayer>("MaterialLayer", sol::no_constructor);
        layerType["material"] = sol::readonly_property([](MaterialLayer& l) { return l.material; });
        layerType["enabled"] = &MaterialLayer::enabled;
        layerType["texture"] = &MaterialLayer::texturePath;
        layerType["Set"] = [](MaterialLayer& l, const std::string& name, sol::object v) {
            if (std::optional<Value> value = ValueFromLua(v)) l.overrides[name] = *value;
        };
        layerType["Get"] = [](MaterialLayer& l, const std::string& name, sol::this_state s) -> sol::object {
            auto it = l.overrides.find(name);
            if (it == l.overrides.end()) return sol::lua_nil;
            return ValueToLua(s, it->second);
        };
        layerType["Clear"] = [](MaterialLayer& l, const std::string& name) { l.overrides.erase(name); };
    }

    REGISTER_COMPONENT(MaterialComponent);
}
