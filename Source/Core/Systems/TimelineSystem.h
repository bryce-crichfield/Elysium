#pragma once

#include <set>
#include <string>

#include "Core/System.h"

namespace Elysium::Systems {

// Must run after ScriptSystem so it has the last word on the fields it plays.
class TimelineSystem : public System {
   public:
    TimelineSystem(Context context);
    void Update(float deltaTime) override;

   private:
    std::set<std::string> requested_;
};

}  // namespace Elysium::Systems
