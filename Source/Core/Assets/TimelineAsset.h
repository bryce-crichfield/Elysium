#pragma once

#include "Core/Asset.h"
#include "Core/Timeline.h"

namespace Elysium {

class TimelineAsset : public AssetBase<TimelineAsset> {
   public:
    using AssetBase::AssetBase;

    bool Load() override;
    void Unload() override;

    Timeline& GetData() { return timeline_; }

   private:
    Timeline timeline_;
};

}  // namespace Elysium
