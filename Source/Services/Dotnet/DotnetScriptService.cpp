#include "Services/Dotnet/DotnetScriptService.h"
#include "Core/ComponentRegistry.h"
#include "Core/Log.h"

#include <coreclr_delegates.h>
#include <hostfxr.h>
#include <nethost.h>
#include <filesystem>
#include <string>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace Elysium::Services {

namespace {

// hostfxr stays loaded for the life of the process: the runtime it starts can't be unloaded.
struct Hostfxr {
    hostfxr_initialize_for_runtime_config_fn initialize = nullptr;
    hostfxr_get_runtime_delegate_fn getDelegate = nullptr;
    hostfxr_close_fn close = nullptr;
};

void* Symbol(void* library, const char* name) {
#ifdef _WIN32
    return reinterpret_cast<void*>(GetProcAddress(static_cast<HMODULE>(library), name));
#else
    return dlsym(library, name);
#endif
}

const Hostfxr* LoadHostfxr() {
    static Hostfxr hostfxr;
    if (hostfxr.initialize) return &hostfxr;

    char_t path[1024];
    size_t size = sizeof(path) / sizeof(char_t);
    if (get_hostfxr_path(path, &size, nullptr) != 0) {
        LOG_ERROR("DotnetScriptService", "No .NET runtime found (get_hostfxr_path failed)");
        return nullptr;
    }
    const std::string printable = std::filesystem::path(path).string();
#ifdef _WIN32
    void* library = LoadLibraryW(path);
#else
    void* library = dlopen(path, RTLD_NOW | RTLD_LOCAL);
#endif
    if (!library) {
        LOG_ERRORF("DotnetScriptService", "Failed to load hostfxr from %s", printable.c_str());
        return nullptr;
    }
    hostfxr.initialize = reinterpret_cast<hostfxr_initialize_for_runtime_config_fn>(
        Symbol(library, "hostfxr_initialize_for_runtime_config"));
    hostfxr.getDelegate = reinterpret_cast<hostfxr_get_runtime_delegate_fn>(Symbol(library, "hostfxr_get_runtime_delegate"));
    hostfxr.close = reinterpret_cast<hostfxr_close_fn>(Symbol(library, "hostfxr_close"));
    if (!hostfxr.initialize || !hostfxr.getDelegate || !hostfxr.close) {
        LOG_ERRORF("DotnetScriptService", "hostfxr at %s is missing its hosting exports", printable.c_str());
        hostfxr = {};
        return nullptr;
    }
    LOG_INFOF("DotnetScriptService", "Loaded hostfxr from %s", printable.c_str());
    return &hostfxr;
}

// The table Elysium.Engine calls through; it must match NativeApi in Source/Dotnet/Engine.cs.
// Its functions reach the running service's module through s_module (one script service runs).
// Components are named to C# by their index in s_components.
ScriptModule* s_module = nullptr;
std::vector<std::string> s_components;

struct NativeApi {
    void (*log)(const char* message);
    void (*screenSize)(float* width, float* height);
    void (*drawCircle)(float x, float y, float radius, uint8_t r, uint8_t g, uint8_t b, uint8_t a, const char* layer);
    int (*componentId)(const char* name);
    void* (*componentField)(uint64_t entity, int component, int field);
    const char* (*getString)(void* field);
    void (*setString)(void* field, const char* value);
};

int ComponentId(const char* name) {
    for (size_t i = 0; i < s_components.size(); ++i) {
        if (s_components[i] == name) return static_cast<int>(i);
    }
    return -1;
}

// The address of `entity`'s component (field -1) or of one of its fields; null if it has none.
void* ComponentField(uint64_t entity, int component, int field) {
    World* world = s_module->GetActiveWorld();
    if (!world || component < 0 || component >= static_cast<int>(s_components.size())) return nullptr;
    const std::string& name = s_components[component];
    auto& registry = ComponentRegistry::Instance();
    void* address = registry.GetComponent(name, *world, static_cast<Entity>(entity));
    if (!address || field < 0) return address;
    const FieldList* fields = registry.GetFields(name);
    if (!fields || field >= static_cast<int>(fields->size())) return nullptr;
    return (*fields)[field].address(address);
}

const NativeApi kNativeApi = {
    [](const char* message) { s_module->Log(message); },
    [](float* width, float* height) {
        Vector2 size = s_module->GetScreenSize();
        *width = size.x;
        *height = size.y;
    },
    [](float x, float y, float radius, uint8_t r, uint8_t g, uint8_t b, uint8_t a, const char* layer) {
        s_module->DrawCircle(x, y, radius, Elysium::Color{r, g, b, a}, layer);
    },
    ComponentId,
    ComponentField,
    [](void* field) { return static_cast<std::string*>(field)->c_str(); },
    [](void* field, const char* value) { *static_cast<std::string*>(field) = value; },
};

std::filesystem::path ExecutableDirectory() {
#ifdef _WIN32
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    return std::filesystem::path(path).parent_path();
#else
    return std::filesystem::read_symlink("/proc/self/exe").parent_path();
#endif
}

}  // namespace

DotnetScriptService::DotnetScriptService(ServiceLocator& registry, std::string projectName)
    : projectName_(std::move(projectName)), module_(registry) {}

DotnetScriptService::~DotnetScriptService() = default;

void DotnetScriptService::Initialize() {
    s_module = &module_;
    s_components.clear();
    for (const auto& [name, type] : ComponentRegistry::Instance().GetComponentTypes()) s_components.push_back(name);
    module_.Initialize();
    running_ = StartRuntime();
}

void DotnetScriptService::Shutdown() {
    for (auto& [key, instance] : instances_) {
        if (instance) host_.destroyScript(instance);
    }
    instances_.clear();
    running_ = false;
    module_.Shutdown();
    s_module = nullptr;
    if (hostContext_) LoadHostfxr()->close(hostContext_);
    hostContext_ = nullptr;
}

bool DotnetScriptService::StartRuntime() {
    const Hostfxr* hostfxr = LoadHostfxr();
    if (!hostfxr) return false;

    const std::filesystem::path dir = ExecutableDirectory() / "Dotnet" / projectName_;
    const std::filesystem::path config = dir / "Scripts.runtimeconfig.json";
    const std::filesystem::path assembly = dir / "Scripts.dll";
    if (!std::filesystem::exists(config) || !std::filesystem::exists(assembly)) {
        LOG_ERRORF("DotnetScriptService", "No built scripts at %s (run a build: it compiles the project's Scripts/*.cs)",
                   assembly.string().c_str());
        return false;
    }

    // A runtime started by an earlier project in this process is reused (a non-zero success code).
    hostfxr_handle context = nullptr;
    int32_t rc = hostfxr->initialize(config.c_str(), nullptr, &context);
    if (rc < 0 || !context) {
        LOG_ERRORF("DotnetScriptService", "Failed to start the .NET runtime from %s (0x%08x)",
                   config.string().c_str(), static_cast<unsigned>(rc));
        if (context) hostfxr->close(context);
        return false;
    }
    hostContext_ = context;

    load_assembly_and_get_function_pointer_fn loadAssembly = nullptr;
    rc = hostfxr->getDelegate(context, hdt_load_assembly_and_get_function_pointer, reinterpret_cast<void**>(&loadAssembly));
    if (rc != 0 || !loadAssembly) {
        LOG_ERRORF("DotnetScriptService", "Failed to get the runtime's assembly loader (0x%08x)", static_cast<unsigned>(rc));
        return false;
    }

    struct Entry {
        const char* method;
        void** target;
    };
    const Entry entries[] = {
        {"Initialize", reinterpret_cast<void**>(&host_.initialize)},
        {"CreateScript", reinterpret_cast<void**>(&host_.createScript)},
        {"DestroyScript", reinterpret_cast<void**>(&host_.destroyScript)},
        {"InitializeScript", reinterpret_cast<void**>(&host_.initializeScript)},
        {"UpdateScript", reinterpret_cast<void**>(&host_.updateScript)},
        {"RenderScript", reinterpret_cast<void**>(&host_.renderScript)},
        {"EventScript", reinterpret_cast<void**>(&host_.eventScript)},
    };
    // Loading through the game's Scripts.dll puts the engine's Elysium.dll (a dependency of it)
    // and the game's scripts in one load context, where the Host can find the scripts.
    const std::filesystem::path typeName = "Elysium.Host, Elysium";
    for (const Entry& entry : entries) {
        const std::filesystem::path method = entry.method;
        rc = loadAssembly(assembly.c_str(), typeName.c_str(), method.c_str(), UNMANAGEDCALLERSONLY_METHOD, nullptr,
                          entry.target);
        if (rc != 0 || !*entry.target) {
            LOG_ERRORF("DotnetScriptService", "Failed to load Elysium.Host.%s through %s (0x%08x)", entry.method,
                       assembly.string().c_str(), static_cast<unsigned>(rc));
            return false;
        }
    }

    if (!host_.initialize(const_cast<NativeApi*>(&kNativeApi))) {
        LOG_ERRORF("DotnetScriptService", "Elysium.Host couldn't load the scripts in %s", assembly.string().c_str());
        return false;
    }
    LOG_INFO("DotnetScriptService", ".NET runtime started");
    return true;
}

Elysium::ScriptResult DotnetScriptService::ExecuteString(const std::string&) {
    return {false, "C# scripts can't be run from a string"};
}

std::vector<Entity> DotnetScriptService::FilterEntities(const std::string&) { return {}; }

std::vector<std::string> DotnetScriptService::GetScenePreloads(Path) { return {}; }
void* DotnetScriptService::GetInstance(uint64_t entity, const Path& scriptPath, bool create) {
    if (!running_) return nullptr;
    InstanceKey key{entity, scriptPath.GetFullPath()};
    if (auto it = instances_.find(key); it != instances_.end()) return it->second;
    if (!create) return nullptr;
    // A class that isn't there is remembered as missing, so it's reported once, not every frame.
    const std::string className = std::filesystem::path(scriptPath.GetRelativePath()).stem().string();
    void* instance = host_.createScript(className.c_str(), entity);
    instances_[std::move(key)] = instance;
    return instance;
}

bool DotnetScriptService::InitializeScene(Path scriptPath) {
    void* instance = GetInstance(kNoEntity, scriptPath, true);
    if (!instance || !host_.initializeScript(instance)) return false;
    LOG_INFOF("DotnetScriptService", "Scene script %s initialized", scriptPath.c_str());
    return true;
}

bool DotnetScriptService::UpdateScene(Path scriptPath, float deltaTime) {
    void* instance = GetInstance(kNoEntity, scriptPath, false);
    return instance && host_.updateScript(instance, deltaTime);
}

bool DotnetScriptService::RenderScene(Path scriptPath) {
    void* instance = GetInstance(kNoEntity, scriptPath, false);
    return instance && host_.renderScript(instance);
}

void DotnetScriptService::OnSceneEvent(Path scriptPath, Event& event) {
    if (void* instance = GetInstance(kNoEntity, scriptPath, false)) SendEvent(instance, event);
}

void DotnetScriptService::SendEvent(void* instance, Event& event) {
    std::optional<ScriptEvent> described = module_.DescribeEvent(event);
    if (described && host_.eventScript(instance, &*described)) event.handled = true;
}

bool DotnetScriptService::InitializeEntity(Entity entity, Path scriptPath) {
    void* instance = GetInstance(entity, scriptPath, true);
    return instance && host_.initializeScript(instance);
}

bool DotnetScriptService::UpdateEntity(Entity entity, Path scriptPath, float deltaTime) {
    void* instance = GetInstance(entity, scriptPath, false);
    return instance && host_.updateScript(instance, deltaTime);
}
void DotnetScriptService::OnEntityEvent(Entity entity, Path scriptPath, Event& event) {
    if (void* instance = GetInstance(entity, scriptPath, false)) SendEvent(instance, event);
}

void DotnetScriptService::ReloadScript(Path) {}

std::optional<std::vector<ScriptField>> DotnetScriptService::GetScriptFields(Entity, Path) { return std::nullopt; }
bool DotnetScriptService::SetScriptField(Entity, Path, const std::string&, const ScriptValue&) { return false; }

}  // namespace Elysium::Services
