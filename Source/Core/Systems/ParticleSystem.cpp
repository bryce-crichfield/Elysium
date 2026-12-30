#include "Core/Systems/ParticleSystem.h"

#include "Core/Components/ParticleComponent.h"
#include "Core/Components/TransformComponent.h"
#include "Core/Math/World3D.h"
#include "Core/Path.h"
#include "Core/SystemRegistry.h"
#include "Interfaces/IAssetService.h"

namespace Elysium::Systems {

ParticleSystem::ParticleSystem(Context context) : System(context) {}

void ParticleSystem::Update(float deltaTime) {
    auto& assets = services->Get<Services::IAssetService>();
    world->Query<TransformComponent, ParticleComponent>([&](Entity entity, auto& transform, auto& particles) {
        if (particles.stateEffect != particles.effect) {
            // Seeded apart, so two torches don't flicker in step.
            particles.state = ParticleState((unsigned int)(entity + 1) * 2654435761u);
            particles.stateEffect = particles.effect;
        }
        if (particles.effect.empty())
            return;

        const ParticleEffect* effect = assets.Get<ParticleEffect>(Path(particles.effect));
        if (!effect) {
            if (requested_.insert(particles.effect).second)
                assets.LoadAsset<ParticleEffect>(Path(particles.effect));
            return;
        }
        for (const ParticleEmitter& emitter : effect->emitters) {
            if (requested_.insert(emitter.texture).second)
                assets.LoadAsset<Texture>(emitter.TexturePath());
        }

        particles.state.Update(*effect, World3D::ToGL(transform.worldX, transform.worldY, transform.worldZ), particles.playing, deltaTime);
    });
}

}  // namespace Elysium::Systems

REGISTER_SYSTEM(Elysium::Systems::ParticleSystem)
