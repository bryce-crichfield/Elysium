#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>
#include "Core/FileSystem.h"

namespace Elysium::Tests {

class MemoryFileSystem : public IFileSystem {
   public:
    std::map<std::string, std::string> files;

    std::optional<std::string> Read(const std::string& path) const override {
        auto it = files.find(path);
        if (it == files.end())
            return std::nullopt;
        return it->second;
    }
    bool Exists(const std::string& path) const override { return files.count(path) > 0; }
    std::vector<std::string> List(const std::string& folder) const override {
        std::vector<std::string> listed;
        const std::string prefix = folder + "/";
        for (const auto& [path, bytes] : files) {
            if (path.rfind(prefix, 0) == 0 && path.find('/', prefix.size()) == std::string::npos)
                listed.push_back(path);
        }
        return listed;
    }
};

// Mounts an in-memory project for one test and unmounts it after.
struct MountedProject {
    std::shared_ptr<MemoryFileSystem> files = std::make_shared<MemoryFileSystem>();
    MountedProject() { MountProjectFiles(files); }
    ~MountedProject() { MountProjectFiles(nullptr); }
};

// The same for the engine's files.
struct MountedEngine {
    std::shared_ptr<MemoryFileSystem> files = std::make_shared<MemoryFileSystem>();
    MountedEngine() { MountEngineFiles(files); }
    ~MountedEngine() { MountEngineFiles(nullptr); }
};

}  // namespace Elysium::Tests
