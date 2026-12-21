#include "Core/Assets/TimelineAsset.h"
#include "Core/Log.h"

namespace Elysium {

bool TimelineAsset::Load() {
    std::string error;
    if (!timeline_.Load(GetPath().GetFullPath(), error)) {
        LOG_ERRORF("TimelineAsset", "Failed to load timeline %s: %s", GetPath().c_str(), error.c_str());
        return false;
    }
    LOG_DEBUGF("TimelineAsset", "Timeline loaded: %s (%d tracks, %.2fs)", GetPath().c_str(), (int)timeline_.tracks.size(),
               timeline_.duration);
    SetLoaded(true);
    return true;
}

void TimelineAsset::Unload() {
    timeline_ = Timeline{};
    SetLoaded(false);
}

REGISTER_ASSET_TYPE(Timeline, TimelineAsset);

}  // namespace Elysium
