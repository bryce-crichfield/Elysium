#include "Core/Components/LayerComponent.h"
#include "Core/ComponentRegistry.h"
#include "tinyxml2.h"

namespace Elysium {
    LayerComponent::LayerComponent(const std::string& name, bool isVisible)
        : name(name), isVisible(isVisible) {}

    void LayerComponent::LoadXml(LayerComponent& c, tinyxml2::XMLElement* el, ServiceLocator& services) {
        const char* name = el->Attribute("name");
        c.name = name ? name : "default";
        c.isVisible = el->BoolAttribute("visible", true);
        c.hideInFog = el->BoolAttribute("hideInFog", c.hideInFog);
        c.flat = el->BoolAttribute("flat", c.flat);
        c.opacity = el->FloatAttribute("opacity", c.opacity);
        c.drawOrder = el->IntAttribute("drawOrder", c.drawOrder);
    }

    void LayerComponent::SaveXml(const LayerComponent& c, XMLBuilder& builder) {
        auto b = builder.AddElement("LayerComponent")
            .SetAttribute("name", c.name.c_str());
        if (!c.isVisible) b.SetAttribute("visible", false);
        if (c.hideInFog) b.SetAttribute("hideInFog", true);
        if (c.flat) b.SetAttribute("flat", true);
        if (c.opacity != 1.0f) b.SetAttribute("opacity", c.opacity);
        if (c.drawOrder != 0) b.SetAttribute("drawOrder", c.drawOrder);
    }

    FieldList LayerComponent::Fields() {
        return {
            Field("Name", &LayerComponent::name, "name"),
            Field("Visible", &LayerComponent::isVisible, "visible"),
            Field("Hide in Fog", &LayerComponent::hideInFog, "hideInFog"),
            Field("Lie Flat", &LayerComponent::flat, "flat"),
            Field("Opacity", &LayerComponent::opacity, "opacity").Range(0.0f, 1.0f),
            Field("Draw Order", &LayerComponent::drawOrder, "drawOrder"),
        };
    }

    void LayerComponent::BindLua(sol::usertype<LayerComponent>& ut) {
        ut["name"]      = &LayerComponent::name;
        ut["isVisible"] = &LayerComponent::isVisible;
        ut["hideInFog"] = &LayerComponent::hideInFog;
        ut["inFog"]     = &LayerComponent::inFog;
        ut["flat"]      = &LayerComponent::flat;
        ut["opacity"]   = &LayerComponent::opacity;
        ut["drawOrder"] = &LayerComponent::drawOrder;
    }

    void LayerComponent::SetFromLua(LayerComponent& c, sol::object v) {
        if (v.is<sol::table>()) {
            sol::table t = v.as<sol::table>();
            c.name = t.get_or("name", c.name);
        }
    }

    REGISTER_COMPONENT(LayerComponent);
}
