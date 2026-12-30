#pragma once
#include <string>
#include "Core/Component.h"
#include "Core/Particles.h"

namespace Elysium {
// Plays a particle effect where its entity stands, on a World3D layer. Its particles go when the
// entity does, so an effect meant to outlive something needs an entity of its own.
struct ParticleComponent {
    std::string effect;
    bool playing = true;  // off stops spawning; on again starts the effect over

    // Runtime, kept by ParticleSystem.
    ParticleState state;
    std::string stateEffect;  // the effect `state` belongs to

    static constexpr const char* Name() { return "Particle"; }
    static constexpr const char* XmlTag() { return "ParticleComponent"; }

    static void LoadXml(ParticleComponent& c, tinyxml2::XMLElement* el, ServiceLocator& services);
    static void SaveXml(const ParticleComponent& c, XMLBuilder& builder);
    static FieldList Fields();
    static void BindLua(sol::usertype<ParticleComponent>& ut);
    static void SetFromLua(ParticleComponent& c, sol::object v);
};
}  // namespace Elysium
