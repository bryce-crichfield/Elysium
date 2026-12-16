#pragma once

#include <set>
#include <string>

#include "Core/System.h"

namespace Elysium::Systems {

// Plays the front of every TimelineComponent's queue: starts it once its asset is in (binding
// each track to the field it writes), writes every track's value each frame, marks events
// passed, and moves on to the next when it ends. Runs after scripts, so it has the last word on
// the fields it plays.
class TimelineSystem : public System {
   public:
    TimelineSystem(Context context);
    void Update(float deltaTime) override;

   private:
    std::set<std::string> requested_;
};

}  // namespace Elysium::Systems
