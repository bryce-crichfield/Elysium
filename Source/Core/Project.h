#pragma once

#include <optional>
#include <string>

namespace Elysium {

// The language a project's scripts are written in; it picks the IScriptService the app runs.
enum class ScriptLanguage { Lua, CSharp };

// The name a Project.xml's <ScriptLanguage> uses ("Lua", "CSharp"); nothing for any other.
std::optional<ScriptLanguage> ParseScriptLanguage(const std::string& name);

// Describes a game as data: which scene to open first, and where its config
// lives. Everything else (Scenes/, Scripts/, Sprites/, etc.) is resolved
// relative to rootDir once it's installed as the asset root via Path::SetAssetsRoot.
struct ProjectConfig {
    std::string name;
    std::string entryScene;
    std::string loadingScene = "Loading";  // shown while a scene's preloads load; "" for none
    ScriptLanguage scriptLanguage = ScriptLanguage::Lua;
    std::string configPath = "Config/ApplicationConfig.xml";  // relative to rootDir
    std::string rootDir;                                       // directory containing Project.xml, trailing '/'

    static bool FromXML(const std::string& projectXmlPath, ProjectConfig& out);
    // Rewrites the <EntryScene> of the project file at `projectXmlPath`.
    static bool SetEntryScene(const std::string& projectXmlPath, const std::string& sceneName);
};

}  // namespace Elysium
