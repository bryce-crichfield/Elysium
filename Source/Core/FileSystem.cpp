#include "Core/FileSystem.h"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>
#include "raylib.h"

namespace Elysium {

namespace {

std::optional<std::string> ReadDiskFile(const std::string& fullPath) {
    std::ifstream file(fullPath, std::ios::binary);
    if (!file)
        return std::nullopt;
    std::ostringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

std::string Normalize(const std::string& path) {
    std::string generic = path;
    std::replace(generic.begin(), generic.end(), '\\', '/');
    std::string normal = std::filesystem::path(generic).lexically_normal().generic_string();
    if (!normal.empty() && normal.back() == '/')
        normal.pop_back();
    return normal;
}

std::mutex mountMutex;
std::shared_ptr<const IFileSystem> mountedProject;
std::shared_ptr<const IFileSystem> mountedEngine;

std::shared_ptr<const IFileSystem> Mounted(PathRoot root) {
    std::lock_guard lock(mountMutex);
    if (root == PathRoot::Assets)
        return mountedProject;
    if (mountedEngine)
        return mountedEngine;
    static const auto folder = std::make_shared<const DirectoryFileSystem>(Path::GetEngineRoot());
    return folder;
}

// raylib is handed full paths (Path::c_str()): ones under a root map back into its mount. The
// engine's is tried first because the assets root defaults to it.
std::optional<std::string> ReadForRaylib(const char* fileName) {
    const std::string full = fileName;
    for (PathRoot root : {PathRoot::Engine, PathRoot::Assets}) {
        const std::string& prefix = root == PathRoot::Engine ? Path::GetEngineRoot() : Path::GetAssetsRoot();
        if (full.rfind(prefix, 0) == 0)
            return ReadFile(Path(full.substr(prefix.size()), root));
    }
    return ReadDiskFile(full);
}

unsigned char* LoadFileDataCallback(const char* fileName, int* dataSize) {
    *dataSize = 0;
    auto bytes = ReadForRaylib(fileName);
    if (!bytes)
        return nullptr;
    auto* data = static_cast<unsigned char*>(MemAlloc(static_cast<unsigned int>(bytes->size())));
    std::memcpy(data, bytes->data(), bytes->size());
    *dataSize = static_cast<int>(bytes->size());
    return data;
}

char* LoadFileTextCallback(const char* fileName) {
    auto text = ReadForRaylib(fileName);
    if (!text)
        return nullptr;
    auto* data = static_cast<char*>(MemAlloc(static_cast<unsigned int>(text->size() + 1)));
    std::memcpy(data, text->c_str(), text->size() + 1);
    return data;
}

}  // namespace

std::optional<std::string> DirectoryFileSystem::Read(const std::string& path) const {
    return ReadDiskFile(root_ + path);
}

bool DirectoryFileSystem::Exists(const std::string& path) const {
    std::error_code ec;
    return std::filesystem::is_regular_file(root_ + path, ec);
}

std::vector<std::string> DirectoryFileSystem::List(const std::string& folder) const {
    namespace fs = std::filesystem;
    std::vector<std::string> files;
    std::error_code ec;
    const fs::path base = folder.empty() || folder == "." ? fs::path() : fs::path(folder);
    for (fs::directory_iterator it(root_ + folder, ec), end; !ec && it != end; it.increment(ec)) {
        if (it->is_regular_file(ec))
            files.push_back((base / it->path().filename()).generic_string());
    }
    return files;
}

void MountEngineFiles(std::shared_ptr<const IFileSystem> files) {
    std::lock_guard lock(mountMutex);
    mountedEngine = std::move(files);
}

void MountProjectFiles(std::shared_ptr<const IFileSystem> files) {
    std::lock_guard lock(mountMutex);
    mountedProject = std::move(files);
}

std::optional<std::string> ReadFile(const Path& path) {
    auto files = Mounted(path.GetRoot());
    return files ? files->Read(Normalize(path.GetRelativePath())) : std::nullopt;
}

bool FileExists(const Path& path) {
    auto files = Mounted(path.GetRoot());
    return files && files->Exists(Normalize(path.GetRelativePath()));
}

std::vector<Path> ListFiles(const Path& folder) {
    std::vector<Path> files;
    auto mounted = Mounted(folder.GetRoot());
    if (!mounted)
        return files;
    for (auto& file : mounted->List(Normalize(folder.GetRelativePath())))
        files.emplace_back(file, folder.GetRoot());
    return files;
}

void InstallRaylibFileCallbacks() {
    SetLoadFileDataCallback(LoadFileDataCallback);
    SetLoadFileTextCallback(LoadFileTextCallback);
}

}  // namespace Elysium
