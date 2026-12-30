#define SOL_HEADER_ONLY 1
#define SOL_ALL_SAFETIES_ON 1
#include "Services/ScriptService.h"
#include <algorithm>
#include <filesystem>
#include <memory>
#include <optional>
#include <tuple>
#include "Core/Common.h"
#include "Core/ComponentRegistry.h"
#include "Core/FileSystem.h"
#include "Core/Graphics.h"
#include "Core/Input.h"
#include "Core/Path.h"
#include "Core/Script.h"
#include "Core/Xml.h"
#include "Interfaces/IAssetService.h"
#include "Interfaces/IAudioService.h"
#include "Interfaces/ISaveService.h"
#include "Interfaces/ISceneService.h"
#include "Services/LogService.h"

namespace Elysium::Services {

namespace {

// A package searcher: the compiled chunk, or a string saying where it looked.
sol::object SearchProjectFiles(const std::string& module, sol::this_state state) {
    sol::state_view lua(state);
    std::string name = module;
    std::replace(name.begin(), name.end(), '.', '/');

    std::string tried;
    for (PathRoot root : {PathRoot::Assets, PathRoot::Engine}) {
        for (const char* suffix : {".lua", "/init.lua"}) {
            const Path file(name + suffix, root);
            auto source = ReadFile(file);
            if (!source) {
                tried += "\n\tno file '" + file.GetFullPath() + "'";
                continue;
            }
            sol::load_result chunk = lua.load(*source, "@" + file.GetFullPath());
            if (!chunk.valid()) {
                sol::error error = chunk;
                luaL_error(state, "error loading module '%s': %s", module.c_str(), error.what());
            }
            return chunk.get<sol::object>();
        }
    }
    return sol::make_object(lua, tried);
}

}  // namespace

ScriptService::ScriptService(ServiceLocator& registry) : services_(registry), module_(registry) {
}

ScriptService::~ScriptService() {
}

void ScriptService::Initialize() {
    InitLuaContext();
    module_.Initialize();
    BindComponents();
    BindEntityAPI();
    BindInputConstants();
    BindNetwork();
    BindData();
    BindSave();
    LOG_INFO("ScriptService", "Lua VM Initialized with sol2 and component usertypes");
}

void ScriptService::BindNetwork() {
    lua.set_function("NetHost", [this](sol::optional<int> port) { return module_.NetHost(port.value_or(7777)); });
    lua.set_function("NetJoin", [this](const std::string& address, sol::optional<int> port) {
        return module_.NetJoin(address, port.value_or(7777));
    });
    lua.set_function("NetStop", [this]() { module_.NetStop(); });
    lua.set_function("NetMode", [this]() { return module_.NetMode(); });
    lua.set_function("NetPeers", [this]() { return module_.NetPeers(); });
    lua.set_function("NetSend", [this](const std::string& data) { module_.NetSend(data); });
    lua.set_function("NetPoll", [this]() {
        sol::table events = lua.create_table();
        int i = 1;
        for (auto& e : module_.NetPoll()) {
            sol::table t = lua.create_table();
            t["type"] = e.type;
            if (e.type == "message") t["data"] = e.data;
            events[i++] = t;
        }
        return events;
    });
}

// Data: what the project's Data folder holds, Data/Cards.xml as Data.Cards.
void ScriptService::BindData() {
    sol::table data = lua.create_table();
    for (const Path& file : ListFiles(Path("Data"))) {
        tinyxml2::XMLDocument doc;
        if (file.GetExtension() != ".xml" || !LoadXml(file, doc) || !doc.RootElement())
            continue;
        const std::string name = std::filesystem::path(file.GetRelativePath()).stem().string();
        data[name] = TableFromDataXml(lua, *doc.RootElement(), file.GetRelativePath());
    }
    lua["Data"] = ReadOnlyTable(lua, data, "Data");
}

// Save: the player's saved table, which scripts change freely; SaveCommit() stores it.
void ScriptService::BindSave() {
    lua["Save"] = LoadSave();

    // SaveCommit() -> true, or false and what went wrong.
    lua.set_function("SaveCommit", [this]() -> std::tuple<bool, sol::object> {
        std::string error;
        if (CommitSave(error))
            return {true, sol::nil};
        LOG_ERRORF("ScriptService", "Save not committed: %s", error.c_str());
        return {false, sol::make_object(lua, error)};
    });
}

sol::table ScriptService::LoadSave() {
    if (!services_.Has<ISaveService>())
        return lua.create_table();
    auto& service = services_.Get<ISaveService>();
    const auto text = service.Load();
    if (!text)
        return lua.create_table();

    tinyxml2::XMLDocument doc;
    if (doc.Parse(text->data(), text->size()) == tinyxml2::XML_SUCCESS && doc.RootElement()) {
        if (auto save = TableFromSaveXml(lua, *doc.RootElement()))
            return *save;
    }
    service.SetAside();
    return lua.create_table();
}

bool ScriptService::CommitSave(std::string& error) {
    if (!services_.Has<ISaveService>()) {
        error = "saving isn't available on this platform";
        return false;
    }
    const sol::object save = lua["Save"];
    if (save.get_type() != sol::type::table) {
        error = "Save isn't a table";
        return false;
    }
    tinyxml2::XMLDocument doc;
    tinyxml2::XMLElement* root = doc.NewElement("Save");
    doc.InsertEndChild(root);
    if (!TableToSaveXml(save.as<sol::table>(), *root, "Save", error))
        return false;

    tinyxml2::XMLPrinter printer;
    doc.Print(&printer);
    if (!services_.Get<ISaveService>().Store(printer.CStr())) {
        error = "the save can't be written";
        return false;
    }
    return true;
}

void ScriptService::Shutdown() {
    // The app can be restarted on another project in-process.
    module_.Shutdown();
    LOG_INFO("ScriptService", "Lua VM Shutdown");
}

void ScriptService::Update(float deltaTime) {
}

Elysium::ScriptResult ScriptService::ExecuteString(const std::string& scriptString) {
    ProfileN("ScriptService ExecuteString");
    auto result = lua.safe_script(scriptString, sol::script_pass_on_error);
    if (!result.valid()) {
        sol::error err = result;
        LOG_ERRORF("ScriptService", "Lua Error: %s", err.what());
        return Elysium::ScriptResult{false, err.what()};
    }

    return Elysium::ScriptResult{true, {}};
}

std::vector<Entity> ScriptService::FilterEntities(const std::string& filterFunctionBody) {
    ProfileN("ScriptService FilterEntities");

    // Wraps the user's `function filter(e) -> bool` to collect matching entities.
    const char* driverTemplate = R"(
        %s

        local entities = GetEntities()
        local result = {}
        for i, e in ipairs(entities) do
            if filter(e) then
                table.insert(result, e)
            end
        end

        return result
    )";

    char finalScript[2048];
    snprintf(finalScript, sizeof(finalScript), driverTemplate, filterFunctionBody.c_str());

    std::vector<Entity> matches;

    auto result = lua.safe_script(finalScript, sol::script_pass_on_error);
    if (!result.valid()) {
        sol::error err = result;
        LOG_ERRORF("ScriptService", "Lua Error in filter script: %s", err.what());
        return matches;
    }

    sol::table entityTable = result;
    for (auto& kv : entityTable) {
        sol::object val = kv.second;
        if (val.is<Entity>()) {
            matches.push_back(val.as<Entity>());
        }
    }

    return matches;
}

void ScriptService::InitLuaContext() {
    lua.open_libraries(sol::lib::base, sol::lib::package, sol::lib::table, sol::lib::string, sol::lib::math, sol::lib::coroutine, sol::lib::debug);

    // `require` reads through the mounts; slot 2 is Lua's own file searcher, which only knows the disk.
    lua["package"]["searchers"][2] = &SearchProjectFiles;
}

void ScriptService::SetActiveWorld(World* w) {
    module_.SetActiveWorld(w);
}

void ScriptService::BindComponents() {
    // Raylib types (not ECS components)
    auto vec2 = lua.new_usertype<Vector2>("Vector2", sol::constructors<Vector2(), Vector2(float, float)>());
    vec2["x"] = &Vector2::x;
    vec2["y"] = &Vector2::y;

    auto col = lua.new_usertype<Color>("Color", sol::constructors<Color(), Color(float, float, float, float)>());
    col["r"] = &Color::r;
    col["g"] = &Color::g;
    col["b"] = &Color::b;
    col["a"] = &Color::a;

    auto rect = lua.new_usertype<Rectangle>("Rectangle", sol::constructors<Rectangle()>());
    rect["x"] = &Rectangle::x;
    rect["y"] = &Rectangle::y;
    rect["width"] = &Rectangle::width;
    rect["height"] = &Rectangle::height;

    // Bind Global Registry Components
    Elysium::ComponentRegistry::Instance().BindAllScripts(lua);
}


namespace {
sol::table EntityTable(sol::state_view lua, const std::vector<Entity>& entities) {
    sol::table result = lua.create_table();
    int index = 1;
    for (Entity e : entities) result[index++] = e;
    return result;
}

sol::table PointTable(sol::state_view lua, const Vector3& p) {
    sol::table t = lua.create_table();
    t["x"] = p.x; t["y"] = p.y; t["z"] = p.z;
    return t;
}

sol::table PointsTable(sol::state_view lua, const std::vector<Vector3>& points) {
    sol::table result = lua.create_table();
    int i = 1;
    for (const auto& p : points) result[i++] = PointTable(lua, p);
    return result;
}

// Colors are Lua tables: { r=255, g=255, b=255, a=255 }.
Color TableToColor(sol::table t) {
    return Color{
        (unsigned char)t.get_or("r", 255),
        (unsigned char)t.get_or("g", 255),
        (unsigned char)t.get_or("b", 255),
        (unsigned char)t.get_or("a", 255)
    };
}
}  // namespace

void ScriptService::BindEntityAPI() {
    auto& m = module_;

    lua.set_function("Log", [&m](const std::string& msg) { m.Log(msg); });
    lua.set_function("GetEntities", [&m](sol::this_state s) { return EntityTable(s, m.GetEntities()); });
    lua.set_function("CreateEntity", [&m]() { return m.CreateEntity(); });
    // GetChildren(entity) -> { child, ... }: its direct children, in order.
    lua.set_function("GetChildren", [&m](Entity entity, sol::this_state s) { return EntityTable(s, m.GetChildren(entity)); });
    lua.set_function("DestroyEntity", [&m](Entity entity) { m.DestroyEntity(entity); });
    lua.set_function("CloneEntity", [&m](Entity entity) { return m.CloneEntity(entity); });
    // SpawnPrefab(path [, x, y, z]): spawns a project-relative prefab, its root placed at
    // (x, y, z). Returns the root entity, or nil.
    lua.set_function("SpawnPrefab", [this](const std::string& path, sol::optional<float> x, sol::optional<float> y,
                                           sol::optional<float> z) -> sol::object {
        auto opt = [](const sol::optional<float>& v) { return v ? std::optional<float>(*v) : std::nullopt; };
        auto root = module_.SpawnPrefab(path, opt(x), opt(y), opt(z));
        return root ? sol::make_object(lua, *root) : sol::object(sol::nil);
    });
    lua.set_function("Random", [&m](int min, int max) { return m.Random(min, max); });

    // Scene
    lua.set_function("SceneClear", [&m]() { m.SceneClear(); });
    lua.set_function("SceneReplace", [&m](const std::string& sceneName) { m.SceneReplace(sceneName); });
    lua.set_function("ScenePush", [&m](const std::string& sceneName) { m.ScenePush(sceneName); });
    lua.set_function("ScenePop", [&m]() { m.ScenePop(); });
    // The scene change the loading scene is up for: { scene, asset, loaded, total, progress },
    // or nil when nothing is loading.
    lua.set_function("SceneLoading", [&m](sol::this_state ts) -> sol::object {
        const auto state = m.SceneLoading();
        if (!state) return sol::nil;
        sol::state_view view(ts);
        sol::table t = view.create_table();
        t["scene"] = state->scene;
        t["asset"] = state->asset;
        t["loaded"] = state->loaded;
        t["total"] = state->total;
        t["progress"] = state->Progress();
        return t;
    });

    // Input Polling
    lua.set_function("IsKeyDown", [&m](int key) { return m.IsKeyDown(key); });
    lua.set_function("IsKeyPressed", [&m](int key) { return m.IsKeyPressed(key); });
    lua.set_function("IsMouseButtonDown", [&m](int button) { return m.IsMouseButtonDown(button); });
    lua.set_function("IsMouseButtonPressed", [&m](int button) { return m.IsMouseButtonPressed(button); });
    lua.set_function("IsMouseButtonReleased", [&m](int button) { return m.IsMouseButtonReleased(button); });
    lua.set_function("GetMouseWheelMove", [&m]() { return m.GetMouseWheelMove(); });
    // Cached by SceneService from Input polling each frame.
    lua.set_function("GetMousePosition", [&m]() { return m.GetMousePosition(); });

    // GetScreenSize() -> width, height: the game screen in its pixels, the space Screen2D
    // layers, GetMousePosition and ViewProject use. The configured size, extended along
    // whichever axis the window has room to spare, so it changes with the window.
    lua.set_function("GetScreenSize", [&m]() {
        const Vector2 size = m.GetScreenSize();
        return std::make_tuple(size.x, size.y);
    });
    // GetLayoutSize() -> width, height: the configured screen size (Config <Screen>), the size
    // scenes and prefabs lay Screen2D layers out for. GetScreenSize is never smaller.
    lua.set_function("GetLayoutSize", [&m]() {
        const Vector2 size = m.GetLayoutSize();
        return std::make_tuple(size.x, size.y);
    });
    lua.set_function("WorldToScreen", [&m](const Vector2& worldPos) { return m.WorldToScreen(worldPos); });
    lua.set_function("ScreenToWorld", [&m](const Vector2& screenPos) { return m.ScreenToWorld(screenPos); });
    // ViewLift(x, y, z) -> x, y: where ground layers ("overlay", "fx") draw the point (x, y) at
    // height z under the current camera, so overlays at a height line up as it turns.
    lua.set_function("ViewLift", [&m](float x, float y, float z) {
        const Vector2 p = m.ViewLift(x, y, z);
        return std::make_tuple(p.x, p.y);
    });
    // ViewProject(x, y, z) -> x, y: the screen pixel of that point, for Screen2D ("ui") drawing.
    lua.set_function("ViewProject", [&m](float x, float y, float z) {
        const Vector2 p = m.ViewProject(x, y, z);
        return std::make_tuple(p.x, p.y);
    });

    // Components, by registered name. Lua-shaped, so they go through the registry's Lua access.
    lua.set_function("GetComponent", [this](Entity entity, const std::string& name) -> sol::object {
        auto* world = module_.GetActiveWorld();
        if (!world) return sol::nil;
        if (auto* access = Elysium::ComponentRegistry::Instance().GetLuaAccess(name)) {
            return access->get(world, entity, lua);
        }
        return sol::nil;
    });
    lua.set_function("SetComponent", [&m](Entity entity, const std::string& name, sol::object value) {
        auto* world = m.GetActiveWorld();
        if (!world) return;
        if (auto* access = Elysium::ComponentRegistry::Instance().GetLuaAccess(name)) access->set(world, entity, value);
    });
    lua.set_function("AddComponent", [&m](Entity entity, const std::string& name) {
        auto* world = m.GetActiveWorld();
        if (!world) return;
        if (auto* access = Elysium::ComponentRegistry::Instance().GetLuaAccess(name)) access->add(world, entity);
    });
    lua.set_function("HasComponent", [&m](Entity entity, const std::string& name) -> bool {
        auto* world = m.GetActiveWorld();
        if (!world) return false;
        if (auto* access = Elysium::ComponentRegistry::Instance().GetLuaAccess(name)) return access->has(world, entity);
        return false;
    });
    lua.set_function("RemoveComponent", [&m](Entity entity, const std::string& name) {
        auto* world = m.GetActiveWorld();
        if (!world) return;
        if (auto* access = Elysium::ComponentRegistry::Instance().GetLuaAccess(name)) access->remove(world, entity);
    });

    // GetEntityByName: nil when there is no such entity. Not 0: ids start at 0, and 0 is truthy
    // in Lua, so `if e then` guards would pass on a miss.
    lua.set_function("GetEntityByName", [this](const std::string& name) -> sol::object {
        auto entity = module_.GetEntityByName(name);
        return entity ? sol::make_object(lua, *entity) : sol::object(sol::nil);
    });
    lua.set_function("FindEntitiesWithComponent", [&m](const std::string& componentName, sol::this_state s) {
        return EntityTable(s, m.FindEntitiesWithComponent(componentName));
    });
    lua.set_function("FindNearestEntity", [&m](float x, float y, const std::string& componentName) {
        return m.FindNearestEntity(x, y, componentName);
    });
    lua.set_function("Distance", [&m](float x1, float y1, float x2, float y2) { return m.Distance(x1, y1, x2, y2); });

    // Collision and movement
    lua.set_function("AreColliding", [&m](Entity a, Entity b) { return m.AreColliding(a, b); });
    lua.set_function("IssueMoveCommand", [&m](Entity entity, float x, float y) { m.IssueMoveCommand(entity, x, y); });
    lua.set_function("GetCollisions", [&m](Entity entity, sol::this_state s) { return EntityTable(s, m.GetCollisions(entity)); });

    // Navmesh queries: the scene-level walkability layer (NavigationSystem).
    lua.set_function("NavIsWalkable", [&m](float x, float y) { return m.NavIsWalkable(x, y); });
    lua.set_function("NavSetDebugDraw", [&m](bool enabled) { m.NavSetDebugDraw(enabled); });
    // NavFloorHeight(x, y [, z]): the walkable floor's height there (nearest `z`), or nil.
    lua.set_function("NavFloorHeight", [this](float x, float y, sol::optional<float> z) -> sol::object {
        if (auto h = module_.NavFloorHeight(x, y, z.value_or(0.0f))) return sol::make_object(lua, *h);
        return sol::nil;
    });
    // NavSlide(x, y, z, dx, dy) -> x, y, z: a unit at (x, y, z) stepped by (dx, dy) on the
    // ground, stopped or slid along walls by the navmesh; z is the floor's height there.
    lua.set_function("NavSlide", [&m](float x, float y, float z, float dx, float dy) {
        const Vector3 p = m.NavSlide(x, y, z, dx, dy);
        return std::make_tuple(p.x, p.y, p.z);
    });
    // NavCanWalk(x1, y1, x2, y2 [, z]): whether a unit at height z walks straight from 1 to 2.
    lua.set_function("NavCanWalk", [&m](float x1, float y1, float x2, float y2, sol::optional<float> z) {
        return m.NavCanWalk(x1, y1, x2, y2, z.value_or(0.0f));
    });
    // NavPick(x, y): the walkable floor drawn at picture point (x, y), as {x, y, z}, or nil.
    lua.set_function("NavPick", [this](float x, float y) -> sol::object {
        auto p = module_.NavPick(x, y);
        if (!p) return sol::nil;
        return PointTable(lua, *p);
    });
    // NavFindPath(x1, y1, x2, y2 [, z1]): waypoints {x, y, z}; empty if there's no way.
    lua.set_function("NavFindPath", [this](float x1, float y1, float x2, float y2, sol::optional<float> z1) {
        return PointsTable(lua, module_.NavFindPath(x1, y1, x2, y2, z1.value_or(0.0f)));
    });

    // NavReach(x, y, z, budget [, blockers]): everywhere a unit at (x, y, z) walks within
    // `budget` ground units, kept out of `blockers` ({ {x, y, r}, ... }). Returns a reach map:
    //   reach:Cost(x, y, z)   -> the walking cost to that ground point, or nil
    //   reach:PathTo(x, y, z) -> waypoints {x, y, z} to it (start excluded), empty if unreached
    //   reach:Runs()          -> { {x0, x1, y, z, cost}, ... } row runs of reached ground, to draw
    using Reach = ScriptModule::NavReachMap;
    auto reachType = lua.new_usertype<Reach>("NavReachMap", sol::no_constructor);
    reachType["budget"] = sol::readonly(&Reach::budget);
    reachType["Cost"] = [&m](const Reach& r, float x, float y, sol::optional<float> z) -> sol::optional<float> {
        if (auto c = m.NavReachCost(r, x, y, z.value_or(0.0f))) return *c;
        return sol::nullopt;
    };
    reachType["PathTo"] = [this](const Reach& r, float x, float y, sol::optional<float> z) {
        return PointsTable(lua, module_.NavReachPath(r, x, y, z.value_or(0.0f)));
    };
    reachType["Runs"] = [this](const Reach& r) {
        sol::table result = lua.create_table();
        int i = 1;
        for (const auto& run : module_.NavReachRuns(r)) {
            sol::table t = lua.create_table();
            t["x0"] = run.x0; t["x1"] = run.x1; t["y"] = run.y; t["z"] = run.z; t["cost"] = run.cost;
            result[i++] = t;
        }
        return result;
    };
    lua.set_function("NavReach", [&m](float x, float y, float z, float budget, sol::optional<sol::table> blockers) {
        std::vector<Vector3> circles;
        if (blockers) {
            for (auto& [_, v] : *blockers) {
                if (!v.is<sol::table>()) continue;
                sol::table b = v.as<sol::table>();
                circles.push_back({b.get_or("x", 0.0f), b.get_or("y", 0.0f), b.get_or("r", 0.0f)});
            }
        }
        return m.NavReach(x, y, z, budget, circles);
    });
    // NavCanSee(x1, y1, z1, x2, y2, z2): whether the sight line between the two points (z is
    // the eye height, not the floor's) is clear of terrain and static colliders.
    lua.set_function("NavCanSee", [&m](float x1, float y1, float z1, float x2, float y2, float z2) {
        return m.NavCanSee(x1, y1, z1, x2, y2, z2);
    });
    // NavGroundDistance(x1, y1, x2, y2): distance on the ground (the metric NavReach budgets use).
    lua.set_function("NavGroundDistance", [&m](float x1, float y1, float x2, float y2) {
        return m.NavGroundDistance(x1, y1, x2, y2);
    });

    // Deferred draw commands, fulfilled by RenderSystem at the correct time.
    lua.set_function("DrawCircle", [&m](float x, float y, float radius, sol::table color, const std::string& layer) {
        m.DrawCircle(x, y, radius, TableToColor(color), layer);
    });
    lua.set_function("DrawEllipse", [&m](float x, float y, float radiusH, float radiusV, sol::table color, const std::string& layer) {
        m.DrawEllipse(x, y, radiusH, radiusV, TableToColor(color), layer);
    });
    lua.set_function("DrawLine", [&m](float x1, float y1, float x2, float y2, sol::table color, const std::string& layer) {
        m.DrawLine(x1, y1, x2, y2, TableToColor(color), layer);
    });
    // DrawPolygon(points, color, layer)
    // points is an array of {x, y} tables — pass outline verts in order, no need for a center point.
    lua.set_function("DrawPolygon", [&m](sol::table points, sol::table color, const std::string& layer) {
        std::vector<Vector2> verts;
        points.for_each([&](sol::object /*key*/, sol::object val) {
            if (val.is<sol::table>()) {
                sol::table pt = val.as<sol::table>();
                verts.push_back({pt.get_or("x", 0.0f), pt.get_or("y", 0.0f)});
            }
        });
        m.DrawPolygon(std::move(verts), TableToColor(color), layer);
    });
    // DrawText(text, x, y, size, color, layer [, font]): font names a file in Assets/Fonts.
    lua.set_function("DrawText", [&m](const std::string& text, float x, float y, int fontSize, sol::table color,
                                      const std::string& layer, sol::optional<std::string> font) {
        m.DrawText(text, x, y, fontSize, TableToColor(color), layer, font.value_or(""));
    });
    // MeasureText(text, size [, font]): the drawn width, for centering.
    lua.set_function("MeasureText", [&m](const std::string& text, int fontSize, sol::optional<std::string> font) {
        return m.MeasureText(text, fontSize, font.value_or(""));
    });
    lua.set_function("FillRect", [&m](float x, float y, float width, float height, sol::table color, const std::string& layer) {
        m.FillRect(x, y, width, height, TableToColor(color), layer);
    });

    // SetMsaaEnabled(on) / IsMsaaEnabled(): the antialiasing setting, for every scene.
    lua.set_function("SetMsaaEnabled", [&m](bool enabled) { m.SetMsaaEnabled(enabled); });
    lua.set_function("IsMsaaEnabled", [&m]() { return m.IsMsaaEnabled(); });

    // PlaySound(asset [, volume [, loop [, channel]]]) -> id: plays "Sounds/Hit.wav"
    // (project-relative) on a CHANNEL_* (default CHANNEL_MASTER), loading it first if it has to.
    // StopSound(id) ends one early (a loop), StopAllSounds() all.
    lua.set_function("PlaySound", [&m](const std::string& asset, sol::optional<float> volume, sol::optional<bool> loop,
                                       sol::optional<int> channel) {
        return m.PlaySound(asset, volume.value_or(1.0f), loop.value_or(false),
                           (ChannelId)channel.value_or(AudioChannel::Master));
    });
    lua.set_function("StopSound", [&m](SoundId id) { m.StopSound(id); });
    lua.set_function("StopAllSounds", [&m]() { m.StopAllSounds(); });
    // IsSoundPlaying(id): false once it finished or was stopped (also by StopAllSounds, or the
    // engine stopping everything when switching between Play and the editor).
    lua.set_function("IsSoundPlaying", [&m](SoundId id) { return m.IsSoundPlaying(id); });
    // SetChannelVolume(channel, 0..1) / GetChannelVolume(channel): a mixer channel's volume;
    // CHANNEL_MASTER's scales everything.
    lua["CHANNEL_MASTER"] = (int)AudioChannel::Master;
    lua["CHANNEL_MUSIC"] = (int)AudioChannel::Music;
    lua["CHANNEL_EFFECTS"] = (int)AudioChannel::Effects;
    lua["CHANNEL_AMBIENT"] = (int)AudioChannel::Ambient;
    lua["CHANNEL_DIALOGUE"] = (int)AudioChannel::Dialogue;
    lua.set_function("SetChannelVolume", [&m](int channel, float volume) { m.SetChannelVolume((ChannelId)channel, volume); });
    lua.set_function("GetChannelVolume", [&m](int channel) { return m.GetChannelVolume((ChannelId)channel); });

    // LoadTexture(path): starts loading a texture (project-relative) so a material layer can
    // be pointed at it (layer.texture = path); a no-op once it's loaded or loading.
    lua.set_function("LoadTexture", [&m](const std::string& path) { m.LoadTexture(path); });

    // local id = TimelinePlay(entity, "Timelines/CardCast.xml", { StartX = 10 })
    // TimelineFired(entity, id, "Released"), TimelineDone(entity, id), TimelineStop(entity, id)
    lua.set_function("TimelinePlay", [&m](Entity entity, const std::string& timeline, sol::optional<sol::table> parameters) {
        TimelineValues values;
        if (parameters) {
            for (const auto& [key, value] : *parameters) {
                if (!key.is<std::string>()) continue;
                if (std::optional<Value> v = ValueFromLua(value)) values[key.as<std::string>()] = *v;
            }
        }
        return m.TimelinePlay(entity, timeline, std::move(values));
    });
    lua.set_function("TimelineDone", [&m](Entity entity, int id) { return m.TimelineDone(entity, id); });
    lua.set_function("TimelineFired", [&m](Entity entity, int id, const std::string& event) {
        return m.TimelineFired(entity, id, event);
    });
    lua.set_function("TimelineStop", [&m](Entity entity, int id) { m.TimelineStop(entity, id); });

    // Quit(): closes the game after this frame.
    lua.set_function("Quit", [&m]() { m.Quit(); });
}

void ScriptService::BindInputConstants() {
    // Keyboard Keys — pulled from Elysium::Key so this table can never drift from
    // what Input::IsKeyDown/IsKeyPressed above actually accept.
    lua["KEY_SPACE"] = static_cast<int>(Key::Space);
    lua["KEY_ENTER"] = static_cast<int>(Key::Enter);
    lua["KEY_TAB"] = static_cast<int>(Key::Tab);
    lua["KEY_ESCAPE"] = static_cast<int>(Key::Escape);
    lua["KEY_BACKSPACE"] = static_cast<int>(Key::Backspace);
    lua["KEY_LEFT"] = static_cast<int>(Key::Left);
    lua["KEY_RIGHT"] = static_cast<int>(Key::Right);
    lua["KEY_UP"] = static_cast<int>(Key::Up);
    lua["KEY_DOWN"] = static_cast<int>(Key::Down);

    for (int i = 0; i < 26; ++i) {
        char name[8];
        snprintf(name, sizeof(name), "KEY_%c", 'A' + i);
        lua[name] = static_cast<int>(Key::A) + i;
    }

    for (int i = 0; i < 10; ++i) {
        char name[8];
        snprintf(name, sizeof(name), "KEY_%d", i);
        lua[name] = static_cast<int>(Key::Zero) + i;
    }

    // Mouse Buttons
    lua["MOUSE_LEFT"] = static_cast<int>(MouseButton::Left);
    lua["MOUSE_RIGHT"] = static_cast<int>(MouseButton::Right);
    lua["MOUSE_MIDDLE"] = static_cast<int>(MouseButton::Middle);
}

sol::table ScriptService::GetOrLoadScript(Path path) {
    ProfileN("ScriptService GetOrLoadScript");
    ProfileText(path.c_str());
    auto it = scriptRegistry.find(path);
    if (it != scriptRegistry.end()) {
        return it->second;
    }

    auto& assetService = services_.Get<IAssetService>();
    auto* script = assetService.Get<Script>(path);
    if (!script) {
        LOG_ERRORF("ScriptService", "Failed to load script: %s. Error: Asset not found", path.c_str());
        return sol::nil;
    }

    if (script->source.empty()) {
        LOG_ERRORF("ScriptService", "Failed to load script: %s. Error: Script is empty", path.c_str());
        return sol::nil;
    }

    auto result = lua.load(script->source);
    if (!result.valid()) {
        sol::error err = result;
        LOG_ERRORF("ScriptService", "Failed to load script: %s. Error: %s", path.c_str(), err.what());
        return sol::nil;
    }

    sol::table scriptTable = result();
    if (scriptTable == sol::nil || !scriptTable.is<sol::table>()) {
        LOG_WARNINGF("ScriptService", "Script %s did not return a table.", path.c_str());
        return sol::nil;
    }

    scriptRegistry[path] = scriptTable;
    return scriptTable;
}

sol::table ScriptService::GetEntityInstance(Entity entity, Path scriptPath, bool create) {
    auto entityIt = entityScriptInstances.find(entity);
    if (entityIt != entityScriptInstances.end()) {
        auto scriptIt = entityIt->second.find(scriptPath);
        if (scriptIt != entityIt->second.end()) {
            return scriptIt->second;
        }
    }

    if (!create) return sol::nil;

    sol::table proto = GetOrLoadScript(scriptPath);
    if (!proto.valid()) return sol::nil;

    sol::table instance = lua.create_table();
    sol::table mt = lua.create_table();
    mt["__index"] = proto;
    instance[sol::metatable_key] = mt;

    entityScriptInstances[entity][scriptPath] = instance;
    return instance;
}

bool ScriptService::InitializeEntity(Entity entity, Path scriptName) {
    ProfileN("ScriptService InitializeEntity");
    ProfileText(scriptName.c_str());
    sol::table instance = GetEntityInstance(entity, scriptName, true);
    if (!instance.valid()) return false;

    sol::function initFunc = instance["Initialize"];
    if (initFunc.valid()) {
        auto result = initFunc(instance, entity);
        if (!result.valid()) {
            sol::error err = result;
            LOG_ERRORF("ScriptService", "Error in %s:init: %s", scriptName.c_str(), err.what());
            return false;
        }
    }
    return true;
}

bool ScriptService::UpdateEntity(Entity entity, Path scriptName, float deltaTime) {
    ProfileN("ScriptService UpdateEntity");
    ProfileText(scriptName.c_str());
    sol::table instance = GetEntityInstance(entity, scriptName, false);
    if (!instance.valid()) return false;

    sol::function updateFunc = instance["Update"];
    if (updateFunc.valid()) {
        // Lua collects garbage in steps run by whichever call allocates, so a slow update may be
        // the collector's: the zone carries the bytes it freed, the plot the heap over time.
        [[maybe_unused]] const size_t heapBefore = lua.memory_used();
        auto result = updateFunc(instance, entity, deltaTime);
        [[maybe_unused]] const size_t heapAfter = lua.memory_used();
        ProfileZoneValue(heapAfter < heapBefore ? heapBefore - heapAfter : 0);
        ProfileValue("Lua heap KB", heapAfter / 1024);
        if (!result.valid()) {
            sol::error err = result;
            LOG_ERRORF("ScriptService", "Error in %s:update: %s", scriptName.c_str(), err.what());
            return false;
        }
    }
    return true;
}

void ScriptService::OnEntityEvent(Entity entity, Path scriptPath, Event& event) {
    ProfileN("ScriptService OnEntityEvent");
    ProfileText(scriptPath.c_str());
    sol::table instance = GetEntityInstance(entity, scriptPath, false);
    if (!instance.valid()) return;

    sol::function onEventFunc = instance["OnEvent"];
    if (!onEventFunc.valid()) return;

    sol::table eventData = lua.create_table();

    auto AddWorldCoords = [&](float screenX, float screenY) {
        Vector2 worldPos = module_.ScreenToWorld({screenX, screenY});
        eventData["wx"] = worldPos.x;
        eventData["wy"] = worldPos.y;
    };

    if (auto* e = event.As<KeyPressedEvent>()) {
        eventData["type"] = "KeyPressed";
        eventData["key"] = e->GetKey();
    }
    else if (auto* e = event.As<KeyReleasedEvent>()) {
        eventData["type"] = "KeyReleased";
        eventData["key"] = e->GetKey();
    }
    else if (auto* e = event.As<MouseButtonPressedEvent>()) {
        eventData["type"] = "MouseButtonPressed";
        eventData["button"] = e->GetButton();
        eventData["x"] = e->GetPosition().x;
        eventData["y"] = e->GetPosition().y;
        AddWorldCoords(e->GetPosition().x, e->GetPosition().y);
    }
    else if (auto* e = event.As<MouseButtonReleasedEvent>()) {
        eventData["type"] = "MouseButtonReleased";
        eventData["button"] = e->GetButton();
        eventData["x"] = e->GetPosition().x;
        eventData["y"] = e->GetPosition().y;
        AddWorldCoords(e->GetPosition().x, e->GetPosition().y);
    }
    else if (auto* e = event.As<MouseMovedEvent>()) {
        eventData["type"] = "MouseMoved";
        eventData["x"] = e->GetPosition().x;
        eventData["y"] = e->GetPosition().y;
        eventData["dx"] = e->GetDelta().x;
        eventData["dy"] = e->GetDelta().y;
        AddWorldCoords(e->GetPosition().x, e->GetPosition().y);
    }

    auto result = onEventFunc(instance, entity, eventData);
    if (!result.valid()) {
        sol::error err = result;
        LOG_ERRORF("ScriptService", "Error in %s:onEvent: %s", scriptPath.c_str(), err.what());
    }
}

sol::table ScriptService::GetSceneInstance(Path scriptPath, bool create) {
    auto it = sceneScriptInstances.find(scriptPath);
    if (it != sceneScriptInstances.end()) return it->second;
    if (!create) return sol::nil;

    sol::table proto = GetOrLoadScript(scriptPath);
    if (!proto.valid()) return sol::nil;

    sol::table instance = lua.create_table();
    sol::table mt = lua.create_table();
    mt["__index"] = proto;
    instance[sol::metatable_key] = mt;

    sceneScriptInstances[scriptPath] = instance;
    return instance;
}

bool ScriptService::WarnMissingSceneHook(const Path& scriptPath, const char* hook) {
    // Once per script/hook: these are called every frame, so an unconditional warning would bury
    // the log. Silence here is what hid a scene script that was loading and initializing but
    // never ticking.
    if (warnedMissingHooks_.insert(std::string(scriptPath.c_str()) + ":" + hook).second) {
        LOG_WARNINGF("ScriptService", "Scene script %s has no %s", scriptPath.c_str(), hook);
    }
    return false;
}

std::vector<std::string> ScriptService::GetScenePreloads(Path scriptPath) {
    std::vector<std::string> paths;
    // The script's own table (no instance yet): Preload runs before its scene exists.
    sol::table proto = GetOrLoadScript(scriptPath);
    if (!proto.valid()) return paths;
    sol::function preload = proto["Preload"];
    if (!preload.valid()) return paths;

    auto result = preload(proto);
    if (!result.valid()) {
        sol::error err = result;
        LOG_ERRORF("ScriptService", "Error in scene %s:Preload: %s", scriptPath.c_str(), err.what());
        return paths;
    }
    sol::object list = result;
    if (!list.is<sol::table>()) return paths;
    for (const auto& [key, value] : list.as<sol::table>()) {
        if (value.is<std::string>()) paths.push_back(value.as<std::string>());
    }
    return paths;
}

bool ScriptService::InitializeScene(Path scriptPath) {
    ProfileN("ScriptService InitializeScene");
    ProfileText(scriptPath.c_str());
    sol::table instance = GetSceneInstance(scriptPath, true);
    if (!instance.valid()) return false;

    sol::function initFunc = instance["Initialize"];
    if (!initFunc.valid()) {
        // A scene script with no Initialize is legal but almost always a mistake (a chunk that
        // returned the wrong table, or a typo'd method name), and it used to succeed silently.
        WarnMissingSceneHook(scriptPath, "Initialize");
        return true;
    }
    auto result = initFunc(instance);
    if (!result.valid()) {
        sol::error err = result;
        LOG_ERRORF("ScriptService", "Error in scene %s:Initialize: %s", scriptPath.c_str(), err.what());
        return false;
    }
    LOG_INFOF("ScriptService", "Scene script %s initialized", scriptPath.c_str());
    return true;
}

bool ScriptService::UpdateScene(Path scriptPath, float deltaTime) {
    ProfileN("ScriptService UpdateScene");
    ProfileText(scriptPath.c_str());
    sol::table instance = GetSceneInstance(scriptPath, false);
    if (!instance.valid()) return WarnMissingSceneHook(scriptPath, "instance (not initialized)");

    sol::function updateFunc = instance["Update"];
    if (!updateFunc.valid()) return WarnMissingSceneHook(scriptPath, "Update");
    {
        auto result = updateFunc(instance, deltaTime);
        if (!result.valid()) {
            sol::error err = result;
            LOG_ERRORF("ScriptService", "Error in scene %s:Update: %s", scriptPath.c_str(), err.what());
            return false;
        }
    }
    return true;
}

bool ScriptService::RenderScene(Path scriptPath) {
    ProfileN("ScriptService RenderScene");
    ProfileText(scriptPath.c_str());
    sol::table instance = GetSceneInstance(scriptPath, false);
    if (!instance.valid()) return WarnMissingSceneHook(scriptPath, "instance (not initialized)");

    sol::function renderFunc = instance["Render"];
    if (!renderFunc.valid()) return WarnMissingSceneHook(scriptPath, "Render");
    {
        auto result = renderFunc(instance);
        if (!result.valid()) {
            sol::error err = result;
            LOG_ERRORF("ScriptService", "Error in scene %s:Render: %s", scriptPath.c_str(), err.what());
            return false;
        }
    }
    return true;
}

void ScriptService::OnSceneEvent(Path scriptPath, Event& event) {
    ProfileN("ScriptService OnSceneEvent");
    ProfileText(scriptPath.c_str());
    sol::table instance = GetSceneInstance(scriptPath, false);
    if (!instance.valid()) return;

    sol::function onEventFunc = instance["OnEvent"];
    if (!onEventFunc.valid()) return;

    sol::table eventData = lua.create_table();

    auto AddWorldCoords = [&](float screenX, float screenY) {
        Vector2 worldPos = module_.ScreenToWorld({screenX, screenY});
        eventData["wx"] = worldPos.x;
        eventData["wy"] = worldPos.y;
    };

    if (auto* e = event.As<KeyPressedEvent>()) {
        eventData["type"] = "KeyPressed";
        eventData["key"] = e->GetKey();
    }
    else if (auto* e = event.As<KeyReleasedEvent>()) {
        eventData["type"] = "KeyReleased";
        eventData["key"] = e->GetKey();
    }
    else if (auto* e = event.As<MouseButtonPressedEvent>()) {
        eventData["type"] = "MouseButtonPressed";
        eventData["button"] = e->GetButton();
        eventData["x"] = e->GetPosition().x;
        eventData["y"] = e->GetPosition().y;
        AddWorldCoords(e->GetPosition().x, e->GetPosition().y);
    }
    else if (auto* e = event.As<MouseButtonReleasedEvent>()) {
        eventData["type"] = "MouseButtonReleased";
        eventData["button"] = e->GetButton();
        eventData["x"] = e->GetPosition().x;
        eventData["y"] = e->GetPosition().y;
        AddWorldCoords(e->GetPosition().x, e->GetPosition().y);
    }
    else if (auto* e = event.As<MouseMovedEvent>()) {
        eventData["type"] = "MouseMoved";
        eventData["x"] = e->GetPosition().x;
        eventData["y"] = e->GetPosition().y;
        eventData["dx"] = e->GetDelta().x;
        eventData["dy"] = e->GetDelta().y;
        AddWorldCoords(e->GetPosition().x, e->GetPosition().y);
    }

    auto result = onEventFunc(instance, eventData);
    if (!result.valid()) {
        sol::error err = result;
        LOG_ERRORF("ScriptService", "Error in scene %s:OnEvent: %s", scriptPath.c_str(), err.what());
        return;
    }
    // If the Lua handler returns true, mark the event handled to stop propagation.
    if (result.return_count() > 0) {
        auto retVal = result.get<sol::object>(0);
        if (retVal.is<bool>() && retVal.as<bool>()) {
            event.handled = true;
        }
    }
}

void ScriptService::ReloadScript(Path scriptPath) {
    scriptRegistry.erase(scriptPath);
    LOG_INFOF("ScriptService", "Unloaded script: %s", scriptPath.c_str());
}

namespace {
    // `entity`'s instance table of `scriptPath`, if it has one.
    std::optional<sol::table> FindInstance(
        std::unordered_map<Entity, std::unordered_map<Path, sol::table>>& instances, Entity entity, const Path& scriptPath) {
        auto entityIt = instances.find(entity);
        if (entityIt == instances.end()) return std::nullopt;
        auto scriptIt = entityIt->second.find(scriptPath);
        if (scriptIt == entityIt->second.end()) return std::nullopt;
        return scriptIt->second;
    }
}

std::optional<std::vector<ScriptField>> ScriptService::GetScriptFields(Entity entity, Path scriptPath) {
    auto instance = FindInstance(entityScriptInstances, entity, scriptPath);
    if (!instance) return std::nullopt;

    std::vector<ScriptField> fields;
    for (auto& [key, val] : *instance) {
        if (!key.is<std::string>()) continue;
        std::string name = key.as<std::string>();
        if (name.empty() || name[0] == '_') continue;

        ScriptField field{name, std::nullopt, ""};
        if (val.is<sol::function>()) field.kind = "function";
        else if (val.is<sol::table>()) field.kind = "table";
        else if (val.is<float>() || val.is<double>()) field.value = val.as<float>();
        else if (val.is<int>()) field.value = val.as<int>();
        else if (val.is<bool>()) field.value = val.as<bool>();
        else if (val.is<std::string>()) field.value = val.as<std::string>();
        else field.kind = "unknown type";
        fields.push_back(std::move(field));
    }
    return fields;
}

bool ScriptService::SetScriptField(Entity entity, Path scriptPath, const std::string& name, const ScriptValue& value) {
    auto instance = FindInstance(entityScriptInstances, entity, scriptPath);
    if (!instance) return false;
    std::visit([&](const auto& v) { (*instance)[name] = v; }, value);
    return true;
}

} // namespace Elysium::Services
