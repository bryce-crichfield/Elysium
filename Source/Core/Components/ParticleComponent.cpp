#include "Core/Components/ParticleComponent.h"
#include "Core/ComponentRegistry.h"
#include "Core/Path.h"
#include "Core/ServiceLocator.h"
#include "Core/Xml.h"
#include "Interfaces/IAssetService.h"

namespace Elysium {

void ParticleComponent::LoadXml(ParticleComponent& c, tinyxml2::XMLElement* el, ServiceLocator& services) {
    if (const char* effect = el->Attribute("effect"))
        c.effect = effect;
    c.playing = el->BoolAttribute("playing", c.playing);
    if (!c.effect.empty())
        services.Get<Services::IAssetService>().LoadAsset<ParticleEffect>(Path(c.effect));
}

void ParticleComponent::SaveXml(const ParticleComponent& c, XMLBuilder& builder) {
    auto element = builder.AddElement("ParticleComponent").SetAttribute("effect", c.effect.c_str());
    if (!c.playing)
        element.SetAttribute("playing", c.playing);
}

FieldList ParticleComponent::Fields() {
    return {
        Field("Effect", &ParticleComponent::effect, "effect").Asset(AssetKind::ParticleEffect),
        Field("Playing", &ParticleComponent::playing, "playing"),
    };
}

void ParticleComponent::BindLua(sol::usertype<ParticleComponent>& ut) {
    ut["effect"] = &ParticleComponent::effect;
    ut["playing"] = &ParticleComponent::playing;
}

void ParticleComponent::SetFromLua(ParticleComponent& c, sol::object v) {
    if (!v.is<sol::table>())
        return;
    sol::table t = v.as<sol::table>();
    c.effect = t.get_or("effect", c.effect);
    c.playing = t.get_or("playing", c.playing);
}

REGISTER_COMPONENT(ParticleComponent);
}  // namespace Elysium
