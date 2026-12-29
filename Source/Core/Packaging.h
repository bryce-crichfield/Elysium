#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include "Core/FileSystem.h"

namespace Elysium {

// A pack is a tree of files in one: "EPAK", a version, a table of (path, offset, size), then the
// files' bytes. A packed game reads two: its project's, and the engine's assets beside the exe.

inline constexpr const char* kEnginePackName = "Engine.pack";

// Whether `path` names a pack rather than a Project.xml.
bool IsPack(const std::string& path);

// Orders paths ignoring case, so a path that works from a folder on Windows works from a pack.
struct CaseInsensitiveLess {
    bool operator()(const std::string& a, const std::string& b) const;
};

class PackFileSystem final : public IFileSystem {
   public:
    static std::shared_ptr<PackFileSystem> Open(const std::string& packPath, std::string& error);

    std::optional<std::string> Read(const std::string& path) const override;
    bool Exists(const std::string& path) const override;
    std::vector<std::string> List(const std::string& folder) const override;

   private:
    struct Entry {
        std::uint64_t offset = 0;
        std::uint64_t size = 0;
    };

    std::string packPath_;
    std::map<std::string, Entry, CaseInsensitiveLess> entries_;
};

// Packing

// Writes everything in `projectDir` but Docs/, hidden files and packs. Refuses the engine pack's
// name. A write that fails leaves any pack already at `packPath` alone.
bool WriteProjectPack(const std::string& projectDir, const std::string& packPath, std::string& error);

// Writes the engine's assets, leaving out the editor's. Refuses to put an Engine.pack beside
// `assetsDir`: the exe there would read it in place of the loose files.
bool WriteEnginePack(const std::string& assetsDir, const std::string& packPath, std::string& error);

// Writes the project's pack to `packPath` and the engine's beside it.
bool WritePacks(const std::string& projectDir, const std::string& engineAssetsDir, const std::string& packPath, std::string& error);

// What a project's pack and export are named after.
std::string ProjectFolderName(const std::string& projectDir);

// Where a project's pack goes unless told otherwise: Packs/<project folder>.pack.
std::string DefaultPackPath(const std::string& projectDir);

// Exporting

// Writes a folder that runs the project on a machine without this checkout: the exe (named after
// the project) with any runtime DLL it needs, and both packs. Refuses an `outDir` inside the project.
bool ExportGame(const std::string& projectDir, const std::string& exePath, const std::string& engineAssetsDir, const std::string& outDir, std::string& error);

// Where a project's export goes unless told otherwise: Dist/<project folder>.
std::string DefaultExportPath(const std::string& projectDir);

// The Elysium executable in the running program's folder.
std::string ExecutablePath();

// The project's pack in `dir`, if there is exactly one: what an exported game runs.
std::optional<std::string> FindProjectPack(const std::string& dir);

}  // namespace Elysium
