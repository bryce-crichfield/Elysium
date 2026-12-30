#include "Core/Project.h"
#include <filesystem>
#include "Core/Log.h"
#include "Core/Packaging.h"
#include "Core/Path.h"
#include "Core/Xml.h"

namespace Elysium {

namespace {

bool ReadConfig(tinyxml2::XMLDocument& doc, const std::string& projectXmlPath, ProjectConfig& out) {
    tinyxml2::XMLElement* root = doc.FirstChildElement("Project");
    if (!root) {
        LOG_ERROR("Project", "Invalid project file format. Missing root tag <Project>.");
        return false;
    }

    out.name = root->Attribute("name") ? root->Attribute("name") : "";

    if (tinyxml2::XMLElement* entryScene = root->FirstChildElement("EntryScene")) {
        out.entryScene = entryScene->GetText() ? entryScene->GetText() : "";
    }
    if (out.entryScene.empty()) {
        LOG_ERRORF("Project", "Project file missing <EntryScene>: %s", projectXmlPath.c_str());
        return false;
    }

    if (tinyxml2::XMLElement* loading = root->FirstChildElement("LoadingScene")) {
        out.loadingScene = loading->GetText() ? loading->GetText() : "";
    }

    if (tinyxml2::XMLElement* config = root->FirstChildElement("Config")) {
        out.configPath = config->GetText() ? config->GetText() : out.configPath;
    }

    LOG_INFOF("Project", "Loaded project '%s' from: %s", out.name.c_str(), projectXmlPath.c_str());

    return true;
}

}  // namespace

bool ProjectConfig::FromXML(const std::string& projectXmlPath, ProjectConfig& out) {
    tinyxml2::XMLDocument doc;

    // Loaded via the raw filesystem path, not Path/ASSETS_PATH: this file is
    // what determines the asset root, so it can't depend on one existing yet.
    if (doc.LoadFile(projectXmlPath.c_str()) != tinyxml2::XML_SUCCESS) {
        LOG_ERRORF("Project", "Failed to load project file: %s", projectXmlPath.c_str());
        return false;
    }
    if (!ReadConfig(doc, projectXmlPath, out))
        return false;

    std::filesystem::path dir = std::filesystem::path(projectXmlPath).parent_path();
    out.rootDir = dir.empty() ? "./" : dir.generic_string() + "/";
    return true;
}

bool ProjectConfig::SetEntryScene(const std::string& projectXmlPath, const std::string& sceneName) {
    tinyxml2::XMLDocument doc;
    if (doc.LoadFile(projectXmlPath.c_str()) != tinyxml2::XML_SUCCESS)
        return false;
    tinyxml2::XMLElement* root = doc.FirstChildElement("Project");
    if (!root) return false;
    tinyxml2::XMLElement* entry = root->FirstChildElement("EntryScene");
    if (!entry) entry = root->InsertNewChildElement("EntryScene");
    entry->SetText(sceneName.c_str());
    return SaveXml(projectXmlPath, doc);
}

bool OpenProject(const std::string& path, ProjectConfig& out) {
    if (!IsPack(path)) {
        if (!ProjectConfig::FromXML(path, out))
            return false;
        Path::SetAssetsRoot(out.rootDir);
        MountProjectFiles(std::make_shared<DirectoryFileSystem>(out.rootDir));
        return true;
    }

    std::string error;
    auto pack = PackFileSystem::Open(path, error);
    if (!pack) {
        LOG_ERRORF("Project", "%s", error.c_str());
        return false;
    }
    const std::string xml = pack->Read("Project.xml").value_or(std::string());
    tinyxml2::XMLDocument doc;
    if (doc.Parse(xml.data(), xml.size()) != tinyxml2::XML_SUCCESS) {
        LOG_ERRORF("Project", "No readable Project.xml in %s", path.c_str());
        return false;
    }
    if (!ReadConfig(doc, path, out))
        return false;

    // Project files are addressed as if the pack were their folder.
    out.rootDir = std::filesystem::path(path).generic_string() + "/";
    Path::SetAssetsRoot(out.rootDir);
    MountProjectFiles(std::make_shared<PackedProjectFileSystem>(std::move(pack), path));
    return true;
}

}  // namespace Elysium
