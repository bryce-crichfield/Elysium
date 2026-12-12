#pragma once

#include "Core/ScriptModule.h"
#include "Core/ServiceLocator.h"
#include "Interfaces/IScriptService.h"

#include <cstdint>
#include <map>
#include <string>
#include <utility>

namespace Elysium::Services {

// Runs a project's C# scripts on a hosted .NET runtime, calling into the same ScriptModule as the
// Lua service. The build compiles a project's Scripts/**/*.cs to Dotnet/<Project>/ next to the
// executable (Source/Services/CMakeLists.txt). A script path (Scripts/Ball.cs), on a scene or a
// ScriptComponent, names the Elysium.Script subclass to run (Ball).
class DotnetScriptService : public IScriptService {
public:
    // `projectName` is the project's folder name (Projects/Ball -> Ball), which names its build.
    DotnetScriptService(ServiceLocator& registry, std::string projectName);
    ~DotnetScriptService() override;

    void Initialize() override;
    void Shutdown() override;
    void Update(float) override {}

    Elysium::ScriptResult ExecuteString(const std::string& scriptString) override;
    std::vector<Entity> FilterEntities(const std::string& filterFunctionBody) override;

    std::vector<std::string> GetScenePreloads(Path scriptPath) override;
    bool InitializeScene(Path scriptPath) override;
    bool UpdateScene(Path scriptPath, float deltaTime) override;
    bool RenderScene(Path scriptPath) override;
    void OnSceneEvent(Path scriptPath, Event& event) override;

    bool InitializeEntity(Entity entity, Path scriptPath) override;
    bool UpdateEntity(Entity entity, Path scriptPath, float deltaTime) override;
    void OnEntityEvent(Entity entity, Path scriptPath, Event& event) override;

    void ReloadScript(Path scriptPath) override;

    std::optional<std::vector<ScriptField>> GetScriptFields(Entity entity, Path scriptPath) override;
    bool SetScriptField(Entity entity, Path scriptPath, const std::string& name, const ScriptValue& value) override;

    void SetActiveWorld(World* w) override { module_.SetActiveWorld(w); }
    void SetMousePosition(float x, float y) override { module_.SetMousePosition({x, y}); }

private:
    // Elysium.Host's entry points (Source/Dotnet/Host.cs). Script instances are GCHandles.
    struct ManagedHost {
        int (*initialize)(void* api) = nullptr;
        void* (*createScript)(const char* className, uint64_t entity) = nullptr;
        void (*destroyScript)(void* script) = nullptr;
        int (*initializeScript)(void* script) = nullptr;
        int (*updateScript)(void* script, float deltaTime) = nullptr;
        int (*renderScript)(void* script) = nullptr;
        int (*eventScript)(void* script, const ScriptEvent* event) = nullptr;
    };

    // Scene scripts are keyed by kNoEntity (Entity.None in C#).
    using InstanceKey = std::pair<uint64_t, std::string>;
    static constexpr uint64_t kNoEntity = UINT64_MAX;

    bool StartRuntime();
    void* GetInstance(uint64_t entity, const Path& scriptPath, bool create);
    void SendEvent(void* instance, Event& event);

    std::string projectName_;
    ScriptModule module_;
    void* hostContext_ = nullptr;
    ManagedHost host_;
    bool running_ = false;
    std::map<InstanceKey, void*> instances_;
};

}  // namespace Elysium::Services
