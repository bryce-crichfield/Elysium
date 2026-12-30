#pragma once

#include <set>
#include <string>

#include "Core/System.h"

namespace Elysium::Systems {

// Spawns, moves and expires every ParticleComponent's particles; RenderSystem draws them. Goes
// after TransformSystem.
class ParticleSystem : public System {
   public:
    ParticleSystem(Context context);
    void Update(float deltaTime) override;
    // Plays while paused too, so the editor previews effects.
    bool RunsWhenPaused() const override { return true; }

   private:
    std::set<std::string> requested_;
};

}  // namespace Elysium::Systems
