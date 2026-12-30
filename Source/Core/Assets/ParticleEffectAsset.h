#pragma once

#include "Core/Asset.h"
#include "Core/Particles.h"

namespace Elysium {

class ParticleEffectAsset : public AssetBase<ParticleEffectAsset> {
   public:
    using AssetBase::AssetBase;

    bool Load() override;
    void Unload() override;

    ParticleEffect& GetData() { return effect_; }

   private:
    ParticleEffect effect_;
};

}  // namespace Elysium
