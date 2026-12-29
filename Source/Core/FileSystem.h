#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>
#include "Core/Path.h"

namespace Elysium {

// A read-only tree of files addressed by project-relative, forward-slash paths
// ("Scenes/Town.xml"): a folder, or a pack (Core/Packaging.h).
class IFileSystem {
   public:
    virtual ~IFileSystem() = default;

    virtual std::optional<std::string> Read(const std::string& path) const = 0;
    virtual bool Exists(const std::string& path) const = 0;
    // The files directly in `folder` (not its subfolders), as paths from the root.
    virtual std::vector<std::string> List(const std::string& folder) const = 0;
};

class DirectoryFileSystem final : public IFileSystem {
   public:
    // `root` ends in '/'.
    explicit DirectoryFileSystem(std::string root) : root_(std::move(root)) {}

    std::optional<std::string> Read(const std::string& path) const override;
    bool Exists(const std::string& path) const override;
    std::vector<std::string> List(const std::string& folder) const override;

   private:
    std::string root_;
};

// The project's files. Mounted once per project before anything loads; asset workers read
// it concurrently.
void MountProjectFiles(std::shared_ptr<const IFileSystem> files);

// The engine's own files. Unmounted (null), they're read from the folder at Path::GetEngineRoot().
void MountEngineFiles(std::shared_ptr<const IFileSystem> files);

// A file's bytes, from whatever is mounted for its root.
std::optional<std::string> ReadFile(const Path& path);
bool FileExists(const Path& path);
std::vector<Path> ListFiles(const Path& folder);

// Routes raylib's own file loads (LoadFontEx and friends) through ReadFile.
void InstallRaylibFileCallbacks();

}  // namespace Elysium
