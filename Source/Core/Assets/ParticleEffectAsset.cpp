#include "Core/Assets/ParticleEffectAsset.h"
#include "Core/Log.h"

namespace Elysium {

bool ParticleEffectAsset::Load() {
    std::string error;
    if (!effect_.Load(GetPath(), error)) {
        LOG_ERRORF("ParticleEffectAsset", "Failed to load particle effect %s: %s", GetPath().c_str(), error.c_str());
        return false;
    }
    LOG_DEBUGF("ParticleEffectAsset", "Particle effect loaded: %s (%d emitters)", GetPath().c_str(), (int)effect_.emitters.size());
    SetLoaded(true);
    return true;
}

void ParticleEffectAsset::Unload() {
    effect_ = ParticleEffect{};
    SetLoaded(false);
}

REGISTER_ASSET_TYPE(ParticleEffect, ParticleEffectAsset);

}  // namespace Elysium
