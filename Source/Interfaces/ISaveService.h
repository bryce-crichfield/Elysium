#pragma once

#include <optional>
#include <string>
#include "Interfaces/IService.h"

namespace Elysium::Services {

// Where the player's save is kept, as one text. What it holds is up to ScriptService.
class ISaveService : public IService {
   public:
    // The stored save, or nothing when there is none.
    virtual std::optional<std::string> Load() = 0;
    // Replaces the stored save whole; on failure the old one is still there.
    virtual bool Store(const std::string& text) = 0;
    // Moves a save that can't be read out of the way, so the next Store doesn't overwrite it.
    virtual void SetAside() = 0;
};

}  // namespace Elysium::Services
