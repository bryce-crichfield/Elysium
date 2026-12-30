#include "Core/Packaging.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <filesystem>
#include <fstream>
#include "raylib.h"

namespace Elysium {

namespace fs = std::filesystem;

namespace {

constexpr std::array<char, 4> kMagic{'E', 'P', 'A', 'K'};
constexpr std::uint32_t kVersion = 1;

// Little-endian, so a pack reads the same wherever it was written.
void WriteInt(std::ostream& out, std::uint64_t value, int bytes) {
    for (int i = 0; i < bytes; ++i)
        out.put(static_cast<char>((value >> (8 * i)) & 0xFF));
}

bool ReadInt(std::istream& in, std::uint64_t& value, int bytes) {
    value = 0;
    for (int i = 0; i < bytes; ++i) {
        const int byte = in.get();
        if (byte < 0)
            return false;
        value |= static_cast<std::uint64_t>(byte) << (8 * i);
    }
    return true;
}

// The files under `root` that `keep` accepts, as sorted paths from it. Skips hidden ones.
template <typename Keep>
std::vector<std::string> FilesUnder(const fs::path& root, Keep keep, std::error_code& ec) {
    std::vector<std::string> files;
    for (fs::recursive_directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code ignored;
        if (it->path().filename().generic_string().front() == '.') {
            it.disable_recursion_pending();
            continue;
        }
        const std::string file = it->path().lexically_relative(root).generic_string();
        if (it->is_regular_file(ignored) && keep(file))
            files.push_back(file);
    }
    std::sort(files.begin(), files.end());
    return files;
}

bool WriteFiles(const fs::path& root, const std::vector<std::string>& files, const std::string& packPath, std::string& error) {
    std::error_code ec;
    std::vector<std::uint64_t> sizes;
    std::uint64_t offset = kMagic.size() + 4 + 4;
    for (const std::string& file : files) {
        sizes.push_back(fs::file_size(root / file, ec));
        if (ec) {
            error = "can't read " + file + ": " + ec.message();
            return false;
        }
        offset += 4 + file.size() + 8 + 8;
    }

    // Written beside the target and renamed over it, so a failed pack never replaces a good one.
    const fs::path target(packPath);
    const fs::path partial(packPath + ".tmp");
    if (target.has_parent_path())
        fs::create_directories(target.parent_path(), ec);
    std::ofstream out(partial, std::ios::binary | std::ios::trunc);
    if (!out) {
        error = "can't write " + packPath;
        return false;
    }

    out.write(kMagic.data(), kMagic.size());
    WriteInt(out, kVersion, 4);
    WriteInt(out, files.size(), 4);
    for (size_t i = 0; i < files.size(); ++i) {
        WriteInt(out, files[i].size(), 4);
        out.write(files[i].data(), static_cast<std::streamsize>(files[i].size()));
        WriteInt(out, offset, 8);
        WriteInt(out, sizes[i], 8);
        offset += sizes[i];
    }

    std::vector<char> buffer(1 << 16);
    for (size_t i = 0; i < files.size() && error.empty(); ++i) {
        std::ifstream in(root / files[i], std::ios::binary);
        std::uint64_t left = sizes[i];
        while (in && left > 0) {
            in.read(buffer.data(), static_cast<std::streamsize>(std::min<std::uint64_t>(left, buffer.size())));
            out.write(buffer.data(), in.gcount());
            left -= static_cast<std::uint64_t>(in.gcount());
        }
        if (left > 0)
            error = "can't read " + files[i];
    }

    out.close();
    if (error.empty() && !out)
        error = "can't write " + packPath;
    if (error.empty()) {
        fs::rename(partial, target, ec);
        if (ec)
            error = "can't replace " + packPath + ": " + ec.message();
    }
    if (!error.empty())
        fs::remove(partial, ec);
    return error.empty();
}

// Without a trailing slash, so its last part is the folder's name.
fs::path AbsoluteFolder(const fs::path& folder) {
    const fs::path absolute = fs::absolute(folder.empty() ? fs::path(".") : folder).lexically_normal();
    return absolute.has_filename() ? absolute : absolute.parent_path();
}

bool SameIgnoringCase(const std::string& a, const std::string& b) {
    return !CaseInsensitiveLess()(a, b) && !CaseInsensitiveLess()(b, a);
}

// The part of `path` under the project's Data folder, or nothing if it's elsewhere.
std::optional<std::string> DataPath(const std::string& path) {
    static const std::string kPrefix = "Data/";
    if (!SameIgnoringCase(path.substr(0, kPrefix.size()), kPrefix))
        return std::nullopt;
    return path.substr(kPrefix.size());
}

bool IsEnginePackName(const std::string& packPath) {
    return SameIgnoringCase(fs::path(packPath).filename().string(), kEnginePackName);
}

bool CopyFiles(const fs::path& from, const fs::path& to, std::string& error) {
    std::error_code ec;
    for (const std::string& file : FilesUnder(from, [](const std::string&) { return true; }, ec)) {
        fs::create_directories((to / file).parent_path(), ec);
        fs::copy_file(from / file, to / file, fs::copy_options::overwrite_existing, ec);
        if (ec)
            break;
    }
    if (ec)
        error = "can't copy " + from.generic_string() + " to " + to.generic_string() + ": " + ec.message();
    return !ec;
}

}  // namespace

bool CaseInsensitiveLess::operator()(const std::string& a, const std::string& b) const {
    return std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end(), [](unsigned char x, unsigned char y) {
        return std::tolower(x) < std::tolower(y);
    });
}

bool IsPack(const std::string& path) {
    return fs::path(path).extension() == ".pack";
}

std::string ProjectFolderName(const std::string& projectDir) {
    return AbsoluteFolder(projectDir).filename().string();
}

std::string DefaultPackPath(const std::string& projectDir) {
    return "Packs/" + ProjectFolderName(projectDir) + ".pack";
}

bool WriteProjectPack(const std::string& projectDir, const std::string& packPath, std::string& error) {
    const fs::path root(projectDir);
    std::error_code ec;
    if (IsEnginePackName(packPath)) {
        error = packPath + " is the engine's pack; name the project's something else";
        return false;
    }
    if (!fs::is_regular_file(root / "Project.xml", ec)) {
        error = "no Project.xml in " + projectDir;
        return false;
    }
    const std::vector<std::string> files = FilesUnder(
        root, [](const std::string& file) { return file.rfind("Docs/", 0) != 0 && !DataPath(file) && !IsPack(file); }, ec);
    if (ec) {
        error = "can't list " + projectDir + ": " + ec.message();
        return false;
    }
    if (!WriteFiles(root, files, packPath, error))
        return false;

    const fs::path data = root / "Data";
    return !fs::is_directory(data, ec) || CopyFiles(data, DataFolder(packPath), error);
}

bool WriteEnginePack(const std::string& assetsDir, const std::string& packPath, std::string& error) {
    const fs::path root(assetsDir);
    std::error_code ec;
    if (IsEnginePackName(packPath) && AbsoluteFolder(fs::path(packPath).parent_path()) == AbsoluteFolder(root).parent_path()) {
        error = packPath + " would hide the engine's own Assets beside it; pack to another folder";
        return false;
    }
    const std::vector<std::string> files =
        FilesUnder(root, [](const std::string& file) { return file.rfind("Editor/", 0) != 0; }, ec);
    if (ec) {
        error = "can't list " + assetsDir + ": " + ec.message();
        return false;
    }
    return WriteFiles(root, files, packPath, error);
}

bool WritePacks(const std::string& projectDir, const std::string& engineAssetsDir, const std::string& packPath, std::string& error) {
    // The engine's first: it refuses the exe's own folder, before a project pack lands there.
    const fs::path enginePack = fs::path(packPath).parent_path() / kEnginePackName;
    return WriteEnginePack(engineAssetsDir, enginePack.generic_string(), error) && WriteProjectPack(projectDir, packPath, error);
}

std::shared_ptr<PackFileSystem> PackFileSystem::Open(const std::string& packPath, std::string& error) {
    std::error_code ec;
    const std::uint64_t packSize = fs::file_size(packPath, ec);
    std::ifstream in(packPath, std::ios::binary);
    if (ec || !in) {
        error = "can't open " + packPath;
        return nullptr;
    }

    std::array<char, 4> magic{};
    std::uint64_t version = 0, count = 0;
    in.read(magic.data(), magic.size());
    if (!in || magic != kMagic || !ReadInt(in, version, 4) || !ReadInt(in, count, 4)) {
        error = packPath + " isn't a pack";
        return nullptr;
    }
    if (version != kVersion) {
        error = packPath + " is pack version " + std::to_string(version) + ", not " + std::to_string(kVersion);
        return nullptr;
    }

    auto pack = std::make_shared<PackFileSystem>();
    pack->packPath_ = packPath;
    for (std::uint64_t i = 0; i < count; ++i) {
        std::uint64_t length = 0;
        Entry entry;
        std::string path;
        bool ok = ReadInt(in, length, 4) && length <= packSize;
        if (ok) {
            path.resize(length);
            in.read(path.data(), static_cast<std::streamsize>(length));
            ok = in && ReadInt(in, entry.offset, 8) && ReadInt(in, entry.size, 8) && entry.offset <= packSize &&
                 entry.size <= packSize - entry.offset;
        }
        if (!ok) {
            error = packPath + " is cut short or damaged";
            return nullptr;
        }
        pack->entries_[path] = entry;
    }
    return pack;
}

std::optional<std::string> PackFileSystem::Read(const std::string& path) const {
    auto it = entries_.find(path);
    if (it == entries_.end())
        return std::nullopt;

    // A stream of its own per read: asset workers read concurrently.
    std::ifstream in(packPath_, std::ios::binary);
    std::string bytes(it->second.size, '\0');
    in.seekg(static_cast<std::streamoff>(it->second.offset));
    in.read(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    if (!in)
        return std::nullopt;
    return bytes;
}

bool PackFileSystem::Exists(const std::string& path) const {
    return entries_.count(path) > 0;
}

std::vector<std::string> PackFileSystem::List(const std::string& folder) const {
    std::vector<std::string> files;
    const std::string prefix = folder.empty() || folder == "." ? "" : folder + "/";
    for (auto it = entries_.lower_bound(prefix); it != entries_.end(); ++it) {
        if (CaseInsensitiveLess()(prefix, it->first.substr(0, prefix.size())))
            break;
        if (it->first.find('/', prefix.size()) == std::string::npos)
            files.push_back(prefix + it->first.substr(prefix.size()));
    }
    return files;
}

std::string DataFolder(const std::string& packPath) {
    const fs::path pack(packPath);
    return (pack.parent_path() / (pack.stem().string() + "Data")).generic_string();
}

PackedProjectFileSystem::PackedProjectFileSystem(std::shared_ptr<const PackFileSystem> pack, const std::string& packPath)
    : pack_(std::move(pack)), data_(DataFolder(packPath) + "/") {}

std::optional<std::string> PackedProjectFileSystem::Read(const std::string& path) const {
    const auto data = DataPath(path);
    return data ? data_.Read(*data) : pack_->Read(path);
}

bool PackedProjectFileSystem::Exists(const std::string& path) const {
    const auto data = DataPath(path);
    return data ? data_.Exists(*data) : pack_->Exists(path);
}

std::vector<std::string> PackedProjectFileSystem::List(const std::string& folder) const {
    const auto data = DataPath(folder + "/");
    if (!data)
        return pack_->List(folder);
    std::vector<std::string> files = data_.List(*data);
    for (std::string& file : files)
        file = "Data/" + file;
    return files;
}

std::string DefaultExportPath(const std::string& projectDir) {
    return "Dist/" + ProjectFolderName(projectDir);
}

bool ExportGame(const std::string& projectDir, const std::string& exePath, const std::string& engineAssetsDir, const std::string& outDir, std::string& error) {
    std::error_code ec;
    if (!fs::is_regular_file(exePath, ec)) {
        error = "no executable at " + exePath;
        return false;
    }
    const std::string name = ProjectFolderName(projectDir);
    const fs::path out(outDir);
    const fs::path fromProject = fs::relative(out, projectDir, ec);
    if (!fromProject.empty() && *fromProject.begin() != "..") {
        error = outDir + " is inside the project, whose next pack would include it; export to another folder";
        return false;
    }
    fs::create_directories(out, ec);
    const auto copy = [&ec](const fs::path& from, const fs::path& to) {
        if (!ec)
            fs::copy_file(from, to, fs::copy_options::overwrite_existing, ec);
    };

    // The exe goes first: it can't be replaced while the exported game runs, and then the packs
    // must stay the ones made for it.
    copy(exePath, out / (name + fs::path(exePath).extension().string()));
    // Beside the exe after a Tracy build, which links it dynamically (elysium.ps1).
    const fs::path runtime = fs::path(exePath).parent_path() / "libwinpthread-1.dll";
    if (fs::exists(runtime))
        copy(runtime, out / runtime.filename());
    if (ec) {
        error = "can't write " + outDir + ": " + ec.message();
        return false;
    }
    return WritePacks(projectDir, engineAssetsDir, (out / (name + ".pack")).generic_string(), error);
}

std::string ExecutablePath() {
#ifdef _WIN32
    constexpr const char* kName = "Elysium.exe";
#else
    constexpr const char* kName = "Elysium";
#endif
    return (fs::path(::GetApplicationDirectory()) / kName).generic_string();
}

std::optional<std::string> FindProjectPack(const std::string& dir) {
    std::error_code ec;
    std::optional<std::string> found;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        if (!IsPack(it->path().filename().string()) || IsEnginePackName(it->path().string()) || !it->is_regular_file(ec))
            continue;
        if (found)
            return std::nullopt;
        found = (fs::path(dir) / it->path().filename()).generic_string();
    }
    return found;
}

}  // namespace Elysium
