#include "Core/Project.h"
#include "Core/Xml.h"
#include "Core/Log.h"
#include <filesystem>

namespace Elysium {

std::optional<ScriptLanguage> ParseScriptLanguage(const std::string& name) {
    if (name == "Lua") return ScriptLanguage::Lua;
    if (name == "CSharp") return ScriptLanguage::CSharp;
    return std::nullopt;
}

bool ProjectConfig::FromXML(const std::string& projectXmlPath, ProjectConfig& out) {
    tinyxml2::XMLDocument doc;

    // Loaded via the raw filesystem path, not Path/ASSETS_PATH — this file is
    // what determines the asset root, so it can't depend on one existing yet.
    if (!LoadXml(projectXmlPath, doc)) {
        LOG_ERRORF("Project", "Failed to load project file: %s", projectXmlPath.c_str());
        return false;
    }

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

    if (tinyxml2::XMLElement* language = root->FirstChildElement("ScriptLanguage")) {
        const std::string name = language->GetText() ? language->GetText() : "";
        auto parsed = ParseScriptLanguage(name);
        if (!parsed) {
            LOG_ERRORF("Project", "Unknown <ScriptLanguage> '%s' in %s (expected Lua or CSharp)", name.c_str(), projectXmlPath.c_str());
            return false;
        }
        out.scriptLanguage = *parsed;
    }

    if (tinyxml2::XMLElement* config = root->FirstChildElement("Config")) {
        out.configPath = config->GetText() ? config->GetText() : out.configPath;
    }

    std::filesystem::path dir = std::filesystem::path(projectXmlPath).parent_path();
    out.rootDir = dir.empty() ? "./" : dir.generic_string() + "/";

    LOG_INFOF("Project", "Loaded project '%s' from: %s", out.name.c_str(), projectXmlPath.c_str());

    return true;
}

bool ProjectConfig::SetEntryScene(const std::string& projectXmlPath, const std::string& sceneName) {
    tinyxml2::XMLDocument doc;
    if (!LoadXml(projectXmlPath, doc)) return false;
    tinyxml2::XMLElement* root = doc.FirstChildElement("Project");
    if (!root) return false;
    tinyxml2::XMLElement* entry = root->FirstChildElement("EntryScene");
    if (!entry) entry = root->InsertNewChildElement("EntryScene");
    entry->SetText(sceneName.c_str());
    return SaveXml(projectXmlPath, doc);
}

}  // namespace Elysium
