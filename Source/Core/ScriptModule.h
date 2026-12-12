#pragma once

#include <cstdint>
#include <deque>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include "Core/Entity.h"
#include "Core/Graphics.h"
#include "Core/Math/MathTypes.h"
#include "Core/Network.h"
#include "Core/ServiceLocator.h"
#include "Core/Systems/NavigationSystem.h"
#include "Interfaces/IAudioService.h"

namespace Elysium {

class Event;

namespace Services {
struct LoadingState;
}

// What the network did since a script last called NetPoll, in arrival order.
struct NetScriptEvent {
    std::string type;  // "connected" | "disconnected" | "stopped" | "message"
    std::string data;
};

// An input event as scripts see it. Plain data (it crosses to C# as is: Source/Dotnet/Events.cs
// mirrors it), with only the fields its type uses set. Mouse positions are game screen pixels,
// w* the same point on the ground under the active camera.
enum class ScriptEventType : int32_t { KeyPressed, KeyReleased, MouseButtonPressed, MouseButtonReleased, MouseMoved, MouseWheel };

struct ScriptEvent {
    ScriptEventType type = ScriptEventType::KeyPressed;
    int32_t key = 0;
    int32_t button = 0;
    float x = 0, y = 0;
    float wx = 0, wy = 0;
    float dx = 0, dy = 0;
    float wheel = 0;
};

// The engine as scripts see it: every function a script runtime exposes, in plain C++ types.
// A runtime's service only marshals these into its language (ScriptService: Lua globals).
class ScriptModule {
   public:
    using NavReachMap = Systems::NavigationSystem::Reach;
    using NavReachRun = Systems::NavigationSystem::ReachRun;

    explicit ScriptModule(ServiceLocator& services);

    // Lifecycle
    void Initialize();
    void Shutdown();

    // Context: the world scripts act on (the top scene's when unset) and the cached mouse.
    void SetActiveWorld(World* world) { activeWorld_ = world; }
    World* GetActiveWorld() const;
    void SetMousePosition(Vector2 position) { mousePosition_ = position; }
    Vector2 GetMousePosition() const { return mousePosition_; }

    // `event` as scripts see it; nothing for the events they don't get (mouse enter/exit).
    std::optional<ScriptEvent> DescribeEvent(const Event& event);

    void Log(const std::string& message);
    int Random(int min, int max);
    float Distance(float x1, float y1, float x2, float y2);
    void Quit();

    // Entities
    std::vector<Entity> GetEntities();
    Entity CreateEntity();
    std::vector<Entity> GetChildren(Entity entity);
    void DestroyEntity(Entity entity);
    Entity CloneEntity(Entity entity);
    // A project-relative prefab, its root placed at (x, y, z). The root, or nothing.
    std::optional<Entity> SpawnPrefab(const std::string& path, std::optional<float> x, std::optional<float> y,
                                      std::optional<float> z);
    // Nothing when there is no such entity (ids start at 0, so 0 can't mean "not found").
    std::optional<Entity> GetEntityByName(const std::string& name);
    std::vector<Entity> FindEntitiesWithComponent(const std::string& componentName);
    Entity FindNearestEntity(float x, float y, const std::string& componentName);

    // Scenes
    void SceneClear();
    void SceneReplace(const std::string& scene);
    void ScenePush(const std::string& scene);
    void ScenePop();
    std::optional<Services::LoadingState> SceneLoading();

    // Input
    bool IsKeyDown(int key);
    bool IsKeyPressed(int key);
    bool IsMouseButtonDown(int button);
    bool IsMouseButtonPressed(int button);
    bool IsMouseButtonReleased(int button);
    float GetMouseWheelMove();

    // Screen and camera. Scripts speak game screen pixels (GetScreenSize); GetLayoutSize is the
    // configured size scenes lay Screen2D layers out for.
    Vector2 GetScreenSize();
    Vector2 GetLayoutSize();
    Vector2 WorldToScreen(Vector2 world);
    Vector2 ScreenToWorld(Vector2 screen);
    // Where ground layers draw the 3D point (x, y) at height z.
    Vector2 ViewLift(float x, float y, float z);
    // The screen pixel of the 3D point (x, y) at height z.
    Vector2 ViewProject(float x, float y, float z);

    // Collision and movement
    bool AreColliding(Entity a, Entity b);
    std::vector<Entity> GetCollisions(Entity entity);
    void IssueMoveCommand(Entity entity, float x, float y);

    // Navigation
    bool NavIsWalkable(float x, float y);
    void NavSetDebugDraw(bool enabled);
    std::optional<float> NavFloorHeight(float x, float y, float z);
    Vector3 NavSlide(float x, float y, float z, float dx, float dy);
    bool NavCanWalk(float x1, float y1, float x2, float y2, float z);
    // The walkable floor drawn at picture point (x, y).
    std::optional<Vector3> NavPick(float x, float y);
    std::vector<Vector3> NavFindPath(float x1, float y1, float x2, float y2, float z1);
    // Blockers are circles {x, y, radius}. Null when there's no navmesh or no start.
    std::shared_ptr<NavReachMap> NavReach(float x, float y, float z, float budget, const std::vector<Vector3>& blockers);
    std::optional<float> NavReachCost(const NavReachMap& reach, float x, float y, float z);
    std::vector<Vector3> NavReachPath(const NavReachMap& reach, float x, float y, float z);
    std::vector<NavReachRun> NavReachRuns(const NavReachMap& reach);
    bool NavCanSee(float x1, float y1, float z1, float x2, float y2, float z2);
    float NavGroundDistance(float x1, float y1, float x2, float y2);

    // Drawing: queued for the top scene's RenderSystem.
    void DrawCircle(float x, float y, float radius, Color color, const std::string& layer);
    void DrawEllipse(float x, float y, float radiusH, float radiusV, Color color, const std::string& layer);
    void DrawLine(float x1, float y1, float x2, float y2, Color color, const std::string& layer);
    void DrawPolygon(std::vector<Vector2> points, Color color, const std::string& layer);
    void DrawText(const std::string& text, float x, float y, int fontSize, Color color, const std::string& layer,
                  const std::string& font);
    void FillRect(float x, float y, float width, float height, Color color, const std::string& layer);
    float MeasureText(const std::string& text, int fontSize, const std::string& font);
    void SetMsaaEnabled(bool enabled);
    bool IsMsaaEnabled();

    // Audio and assets
    Services::SoundId PlaySound(const std::string& asset, float volume, bool loop, Services::ChannelId channel);
    void StopSound(Services::SoundId id);
    void StopAllSounds();
    bool IsSoundPlaying(Services::SoundId id);
    void SetChannelVolume(Services::ChannelId channel, float volume);
    float GetChannelVolume(Services::ChannelId channel);
    void LoadTexture(const std::string& path);

    // Network: a client sends to the server, the server to every client.
    bool NetHost(int port);
    bool NetJoin(const std::string& address, int port);
    void NetStop();
    std::string NetMode();
    int NetPeers();
    void NetSend(const std::string& data);
    std::vector<NetScriptEvent> NetPoll();

   private:
    Systems::NavigationSystem* TopNavigation() const;
    bool NetStart(NetworkMode mode, const std::string& address, int port);

    ServiceLocator& services_;
    World* activeWorld_ = nullptr;
    Vector2 mousePosition_{0.0f, 0.0f};
    // Kept here rather than in a scene so it survives scene changes (a lobby hands its
    // connection to the battle).
    std::deque<NetScriptEvent> netInbox_;
};

}  // namespace Elysium
