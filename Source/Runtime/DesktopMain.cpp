#include <filesystem>
#include "Core/CommandLine.h"
#include "Core/Common.h"
#include "Core/FileSystem.h"
#include "Core/Log.h"
#include "Core/Packaging.h"
#include "Core/Path.h"
#include "Core/Project.h"
#include "Editor/EditorApplication.h"
#include "Interfaces/ISceneService.h"
#include "Runtime/Application.h"
#include "Runtime/ApplicationService.h"
#include "Services/Services.h"
#include "raylib.h"

namespace {

using namespace Elysium;
using namespace Elysium::Services;

// An export carries the engine's assets as a pack beside the exe; a checkout, as loose files.
bool MountEnginePack() {
    const std::string path = std::string(GetApplicationDirectory()) + kEnginePackName;
    if (!std::filesystem::exists(path))
        return true;

    std::string error;
    auto pack = PackFileSystem::Open(path, error);
    if (!pack) {
        LOG_ERRORF("Application", "%s", error.c_str());
        return false;
    }
    MountEngineFiles(std::move(pack));
    return true;
}

void RegisterServices(Application& app, const ProjectConfig& project) {
    ServiceLocator& services = app.GetServiceLocator();
    services.Register<ApplicationService, IApplicationService>(std::make_unique<ApplicationService>(services, app));
    services.Register<LogService, ILogService>(std::make_unique<LogService>(services));
    services.Register<MessageService, IMessageService>(std::make_unique<MessageService>(services));
    services.Register<NetworkService, INetworkService>(std::make_unique<NetworkService>(services));
    services.Register<InvokeService, IInvokeService>(std::make_unique<InvokeService>(services));
    services.Register<TaskService, ITaskService>(std::make_unique<TaskService>(services));
    services.Register<AssetService, IAssetService>(std::make_unique<AssetService>(services));
    services.Register<AudioService, IAudioService>(std::make_unique<AudioService>(services));
    services.Register<SceneService, ISceneService>(std::make_unique<SceneService>(services));
    services.Register<SaveService, ISaveService>(std::make_unique<SaveService>(UserSaveFolder(project.name)));
    services.Register<ScriptService, IScriptService>(std::make_unique<ScriptService>(services));
}

// One run of the app on one project; `next` is set when the app asked to switch projects.
// Each run gets a fresh Application, so nothing carries over between projects.
bool RunProject(const std::string& projectPath, bool editor, std::optional<std::string>& next) {
    // A pack is played only: the editor works on a project's folder.
    const bool packed = Elysium::IsPack(projectPath);
    if (packed && editor) {
        LOG_ERRORF("Application", "Can't edit a pack, open the project folder instead: %s", projectPath.c_str());
        return false;
    }

    Elysium::ProjectConfig project;
    if (!MountEnginePack() || !Elysium::OpenProject(projectPath, project)) {
        return false;
    }

    Elysium::Application app;
    RegisterServices(app, project);
    if (!app.Initialize(project.configPath)) {
        return false;
    }
    if (!packed)
        app.SetEditor(std::make_unique<EditorApplication>(app.GetServiceLocator()));

    if (editor) {
        app.SetMode(Elysium::AppMode::Editor);
    }

    auto& sceneService = app.GetServiceLocator().Get<Elysium::Services::ISceneService>();
    sceneService.SetEntryScene(project.entryScene);
    sceneService.SetLoadingScene(project.loadingScene);
    sceneService.Push(project.entryScene);

    next = app.Run();

    app.Shutdown();

    return true;
}

// --pack and --export, which open no window.
bool PackOrExport(const std::string& projectPath, const CommandLineArgs& args) {
    ProjectConfig project;
    if (IsPack(projectPath) || !ProjectConfig::FromXML(projectPath, project)) {
        LOG_ERRORF("Pack", "Packing needs a Project.xml, not %s", projectPath.c_str());
        return false;
    }

    std::string error, output;
    bool ok = false;
    if (args.exportPath) {
        output = args.exportPath->empty() ? DefaultExportPath(project.rootDir) : *args.exportPath;
        ok = ExportGame(project.rootDir, ExecutablePath(), Path::GetEngineRoot(), output, error);
    } else {
        output = args.packPath->empty() ? DefaultPackPath(project.rootDir) : *args.packPath;
        ok = WritePacks(project.rootDir, Path::GetEngineRoot(), output, error);
    }
    if (!ok) {
        LOG_ERRORF("Pack", "Packing failed: %s", error.c_str());
        return false;
    }
    LOG_INFOF("Pack", "Wrote %s", output.c_str());
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    Profile;

    Elysium::CommandLineArgs args = Elysium::CommandLine::Parse(argc, argv);

    std::string project = args.projectPath;
    if (project.empty()) {
        project = Elysium::FindProjectPack(GetApplicationDirectory()).value_or("Projects/HelloWorld/Project.xml");
    }
    if (args.packPath || args.exportPath)
        return PackOrExport(project, args) ? 0 : -1;

    bool editor = args.editor;
    while (true) {
        std::optional<std::string> next;
        if (!RunProject(project, editor, next)) {
            return -1;
        }
        if (!next) break;
        // Projects are only switched from the editor, so the next one opens in it too.
        project = *next;
        editor = true;
    }

    return 0;
}
