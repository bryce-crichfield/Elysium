#include "Core/Assets/ScriptAsset.h"
#include "Core/Asset.h"
#include "Core/FileSystem.h"
#include "Core/Log.h"

namespace Elysium {

bool ScriptAsset::Load() {
    auto text = ReadFile(GetPath());
    if (!text) {
        LOG_ERRORF("ScriptAsset", "Failed to load script: %s", GetPath().c_str());
        return false;
    }

    script_ = Script{std::move(*text), GetPath()};
    SetLoaded(true);
    LOG_DEBUGF("ScriptAsset", "Script loaded: %s", GetPath().c_str());
    return true;
}

REGISTER_ASSET_TYPE(Script, ScriptAsset);

}  // namespace Elysium
