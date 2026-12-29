#pragma once

#include <string>

namespace Elysium {

// Describes a game as data: which scene to open first, and where its config
// lives. Everything else (Scenes/, Scripts/, Sprites/, etc.) is resolved
// relative to rootDir once OpenProject has made it the asset root.
struct ProjectConfig {
    std::string name;
    std::string entryScene;
    std::string loadingScene = "Loading";  // shown while a scene's preloads load; "" for none
    std::string configPath = "Config/ApplicationConfig.xml";  // relative to rootDir
    std::string rootDir;                                       // directory containing Project.xml, trailing '/'

    static bool FromXML(const std::string& projectXmlPath, ProjectConfig& out);
    // Rewrites the <EntryScene> of the project file at `projectXmlPath`.
    static bool SetEntryScene(const std::string& projectXmlPath, const std::string& sceneName);
};

// Makes the project at `path`, a Project.xml or a .pack, the one that project paths resolve in:
// sets the asset root and mounts its files. Changes nothing if it can't be read.
bool OpenProject(const std::string& path, ProjectConfig& out);

}  // namespace Elysium
