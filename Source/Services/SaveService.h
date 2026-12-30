#pragma once

#include <filesystem>
#include <string>
#include "Interfaces/ISaveService.h"

namespace Elysium::Services {

// The save as a file, Save.xml in `folder`.
class SaveService : public ISaveService {
   public:
    explicit SaveService(const std::string& folder) : folder_(folder) {}

    void Initialize() override {}
    void Shutdown() override {}
    void Update(float) override {}

    std::optional<std::string> Load() override;
    bool Store(const std::string& text) override;
    void SetAside() override;

   private:
    std::filesystem::path folder_;
};

// The folder for `gameName`'s save among the user's application data (%APPDATA% on Windows).
std::string UserSaveFolder(const std::string& gameName);

}  // namespace Elysium::Services
