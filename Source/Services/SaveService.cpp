#include "Services/SaveService.h"

#include <cstdlib>
#include <fstream>
#include <sstream>
#include "Core/Log.h"

namespace Elysium::Services {

namespace fs = std::filesystem;

std::optional<std::string> SaveService::Load() {
    std::ifstream file(folder_ / "Save.xml", std::ios::binary);
    if (!file)
        return std::nullopt;
    std::ostringstream text;
    text << file.rdbuf();
    return text.str();
}

bool SaveService::Store(const std::string& text) {
    // Written beside the save and renamed over it, so a crash midway leaves the old one whole.
    const fs::path partial = folder_ / "Save.xml.tmp";
    std::error_code ec;
    fs::create_directories(folder_, ec);
    std::ofstream file(partial, std::ios::binary | std::ios::trunc);
    file << text;
    file.close();
    if (file)
        fs::rename(partial, folder_ / "Save.xml", ec);
    if (!file || ec) {
        LOG_ERRORF("SaveService", "Can't write the save in %s", folder_.generic_string().c_str());
        fs::remove(partial, ec);
        return false;
    }
    return true;
}

void SaveService::SetAside() {
    std::error_code ec;
    fs::rename(folder_ / "Save.xml", folder_ / "Save.broken.xml", ec);
    if (ec)
        LOG_ERRORF("SaveService", "The save in %s is damaged, and can't be set aside: %s", folder_.generic_string().c_str(), ec.message().c_str());
    else
        LOG_WARNINGF("SaveService", "The save in %s is damaged; kept as Save.broken.xml", folder_.generic_string().c_str());
}

std::string UserSaveFolder(const std::string& gameName) {
    std::string name = gameName;
    for (char& c : name) {
        if (static_cast<unsigned char>(c) < 0x20 || std::string("<>:\"/\\|?*").find(c) != std::string::npos)
            c = '_';
    }
    name.erase(name.find_last_not_of(". ") + 1);  // Windows drops these from a folder's name
    if (name.empty())
        name = "Elysium";

    const auto variable = [](const char* key) {
        const char* value = std::getenv(key);
        return fs::path(value ? value : "");
    };
#if defined(_WIN32)
    const fs::path base = variable("APPDATA");
#elif defined(__APPLE__)
    const fs::path base = variable("HOME") / "Library/Application Support";
#else
    const fs::path base = variable("XDG_DATA_HOME").empty() ? variable("HOME") / ".local/share" : variable("XDG_DATA_HOME");
#endif
    return (base / name).generic_string();
}

}  // namespace Elysium::Services
