#include "Core/ScriptModule.h"
#include "Core/Event.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>
#include "Core/ComponentRegistry.h"
#include "Core/Components/CameraComponent.h"
#include "Core/Components/TransformComponent.h"
#include "Core/Input.h"
#include "Core/Log.h"
#include "Core/Prefab.h"
#include "Core/RenderContext.h"
#include "Core/Scene.h"
#include "Core/Systems/CollisionSystem.h"
#include "Core/Systems/MovementSystem.h"
#include "Core/Systems/RenderSystem.h"
#include "Interfaces/IApplicationService.h"
#include "Interfaces/IAssetService.h"
#include "Interfaces/IMessageService.h"
#include "Interfaces/INetworkService.h"
#include "Interfaces/ISceneService.h"

namespace Elysium {

using Systems::RenderProjector;

namespace {

// The first visible camera's view (orbit included), or nothing.
std::optional<Systems::CameraView> ActiveCameraView(World* world, ServiceLocator& services) {
    if (!world) return std::nullopt;
    std::optional<Systems::CameraView> view;
    world->Query<CameraComponent>([&](Entity camEnt, auto& cameraComp) {
        if (view || !cameraComp.isVisible) return;
        Vector2 position = {0, 0};
        if (world->HasComponent<TransformComponent>(camEnt)) {
            auto& transform = world->GetComponent<TransformComponent>(camEnt);
            position = {transform.worldX, transform.worldY};
        }
        Systems::CameraView v{position, cameraComp.zoom != 0.0f ? cameraComp.zoom : 1.0f, cameraComp.viewport};
        v.yaw = cameraComp.yaw;
        v.pitch = std::clamp(cameraComp.pitch, 5.0f, 89.0f);
        v.perspective = cameraComp.fov > 0.0f;
        v.fov = cameraComp.fov;
        RenderProjector::FitScreen(v, services.Get<Services::ISceneService>().GetScreenFit());
        view = v;
    });
    return view;
}

Scene* TopScene(ServiceLocator& services) {
    return services.Get<Services::ISceneService>().GetTopScene();
}

template <typename T>
T* TopSystem(ServiceLocator& services) {
    auto* scene = TopScene(services);
    return scene ? scene->GetSystem<T>() : nullptr;
}

}  // namespace

ScriptModule::ScriptModule(ServiceLocator& services) : services_(services) {}

void ScriptModule::Initialize() {
    auto& messages = services_.Get<Services::IMessageService>();
    messages.Subscribe<NetworkDataMessage>(this, [this](const NetworkDataMessage& msg) {
        if (msg.data.size() < PacketHeader::SIZE) return;
        if (msg.data[0] != static_cast<uint8_t>(PacketType::ScriptMessage)) return;
        netInbox_.push_back({"message", std::string(msg.data.begin() + PacketHeader::SIZE, msg.data.end())});
    });
    messages.Subscribe<NetworkConnectedMessage>(this, [this](const NetworkConnectedMessage&) {
        netInbox_.push_back({"connected", {}});
    });
    messages.Subscribe<NetworkDisconnectedMessage>(this, [this](const NetworkDisconnectedMessage&) {
        netInbox_.push_back({"disconnected", {}});
    });
    messages.Subscribe<NetworkStoppedMessage>(this, [this](const NetworkStoppedMessage&) {
        netInbox_.push_back({"stopped", {}});
    });
}

void ScriptModule::Shutdown() {
    services_.Get<Services::IMessageService>().UnsubscribeAll(this);
    netInbox_.clear();
    activeWorld_ = nullptr;
}

World* ScriptModule::GetActiveWorld() const {
    if (activeWorld_) return activeWorld_;
    // Scripts run outside ScriptSystem (the editor's Lua filter) act on the top scene.
    auto* scene = TopScene(services_);
    return scene ? scene->GetWorld() : nullptr;
}

std::optional<ScriptEvent> ScriptModule::DescribeEvent(const Event& event) {
    ScriptEvent out;
    auto at = [&](Vector2 position) {
        out.x = position.x;
        out.y = position.y;
        Vector2 world = ScreenToWorld(position);
        out.wx = world.x;
        out.wy = world.y;
    };
    if (auto* e = event.As<KeyPressedEvent>()) {
        out.type = ScriptEventType::KeyPressed;
        out.key = e->GetKey();
    } else if (auto* e = event.As<KeyReleasedEvent>()) {
        out.type = ScriptEventType::KeyReleased;
        out.key = e->GetKey();
    } else if (auto* e = event.As<MouseButtonPressedEvent>()) {
        out.type = ScriptEventType::MouseButtonPressed;
        out.button = e->GetButton();
        at(e->GetPosition());
    } else if (auto* e = event.As<MouseButtonReleasedEvent>()) {
        out.type = ScriptEventType::MouseButtonReleased;
        out.button = e->GetButton();
        at(e->GetPosition());
    } else if (auto* e = event.As<MouseMovedEvent>()) {
        out.type = ScriptEventType::MouseMoved;
        at(e->GetPosition());
        out.dx = e->GetDelta().x;
        out.dy = e->GetDelta().y;
    } else if (auto* e = event.As<MouseWheelEvent>()) {
        out.type = ScriptEventType::MouseWheel;
        out.wheel = e->GetWheelMove();
        at(e->GetPosition());
    } else {
        return std::nullopt;
    }
    return out;
}

void ScriptModule::Log(const std::string& message) {
    LOG_INFO("Lua", message.c_str());
}

int ScriptModule::Random(int min, int max) {
    return min + (std::rand() % (max - min + 1));
}

float ScriptModule::Distance(float x1, float y1, float x2, float y2) {
    float dx = x2 - x1;
    float dy = y2 - y1;
    return std::sqrt(dx * dx + dy * dy);
}

void ScriptModule::Quit() {
    services_.Get<Services::IApplicationService>().RequestClose();
}

// Entities

std::vector<Entity> ScriptModule::GetEntities() {
    auto* world = GetActiveWorld();
    if (!world) return {};
    const auto& living = world->GetLivingEntities();
    return std::vector<Entity>(living.begin(), living.end());
}

Entity ScriptModule::CreateEntity() {
    auto* world = GetActiveWorld();
    return world ? world->CreateEntity() : 0;
}

std::vector<Entity> ScriptModule::GetChildren(Entity entity) {
    auto* world = GetActiveWorld();
    return world ? world->GetChildren(entity) : std::vector<Entity>{};
}

void ScriptModule::DestroyEntity(Entity entity) {
    if (auto* world = GetActiveWorld()) world->DestroyEntity(entity);
}

Entity ScriptModule::CloneEntity(Entity entity) {
    auto* world = GetActiveWorld();
    return world ? world->CloneEntity(entity) : 0;
}

std::optional<Entity> ScriptModule::SpawnPrefab(const std::string& path, std::optional<float> x,
                                                std::optional<float> y, std::optional<float> z) {
    auto* world = GetActiveWorld();
    if (!world) return std::nullopt;
    const Prefab* prefab = Prefab::Get(services_, Path(path).GetFullPath());
    if (!prefab) return std::nullopt;
    static int spawnCount = 0;
    PrefabSpawnResult result = prefab->Spawn(world, "Spawn" + std::to_string(++spawnCount), services_);
    if (result.spawned.empty()) return std::nullopt;
    const Entity root = result.ids.count(0) ? result.ids.at(0) : result.spawned.front();
    if (world->HasComponent<TransformComponent>(root)) {
        auto& t = world->GetComponent<TransformComponent>(root);
        t.localX = x.value_or(t.localX);
        t.localY = y.value_or(t.localY);
        t.localZ = z.value_or(t.localZ);
    }
    return root;
}

std::optional<Entity> ScriptModule::GetEntityByName(const std::string& name) {
    auto* world = GetActiveWorld();
    if (!world) return std::nullopt;
    Entity entity = INVALID_ENTITY;
    if (!world->GetEntityByName(name, &entity)) return std::nullopt;
    return entity;
}

std::vector<Entity> ScriptModule::FindEntitiesWithComponent(const std::string& componentName) {
    std::vector<Entity> result;
    auto* world = GetActiveWorld();
    if (!world) return result;
    auto* access = ComponentRegistry::Instance().GetLuaAccess(componentName);
    if (!access) return result;
    for (Entity e : world->GetLivingEntities()) {
        if (access->has(world, e)) result.push_back(e);
    }
    return result;
}

Entity ScriptModule::FindNearestEntity(float x, float y, const std::string& componentName) {
    auto* world = GetActiveWorld();
    if (!world) return 0;
    auto* access = ComponentRegistry::Instance().GetLuaAccess(componentName);
    if (!access) return 0;

    Entity nearest = 0;
    float nearestDist = std::numeric_limits<float>::max();
    for (Entity e : world->GetLivingEntities()) {
        if (!access->has(world, e)) continue;
        if (!world->HasComponent<TransformComponent>(e)) continue;
        auto& transform = world->GetComponent<TransformComponent>(e);
        float dx = transform.worldX - x;
        float dy = transform.worldY - y;
        float dist = dx * dx + dy * dy;
        if (dist < nearestDist) {
            nearestDist = dist;
            nearest = e;
        }
    }
    return nearest;
}

// Scenes

void ScriptModule::SceneClear() { services_.Get<Services::ISceneService>().Clear(); }
void ScriptModule::SceneReplace(const std::string& scene) { services_.Get<Services::ISceneService>().Replace(scene); }
void ScriptModule::ScenePush(const std::string& scene) { services_.Get<Services::ISceneService>().Push(scene); }
void ScriptModule::ScenePop() { services_.Get<Services::ISceneService>().Pop(); }

std::optional<Services::LoadingState> ScriptModule::SceneLoading() {
    return services_.Get<Services::ISceneService>().GetLoadingState();
}

// Input

bool ScriptModule::IsKeyDown(int key) { return Input::IsKeyDown(static_cast<Key>(key)); }
bool ScriptModule::IsKeyPressed(int key) { return Input::IsKeyPressed(static_cast<Key>(key)); }
bool ScriptModule::IsMouseButtonDown(int button) { return Input::IsMouseButtonDown(static_cast<MouseButton>(button)); }
bool ScriptModule::IsMouseButtonPressed(int button) { return Input::IsMouseButtonPressed(static_cast<MouseButton>(button)); }
bool ScriptModule::IsMouseButtonReleased(int button) { return Input::IsMouseButtonReleased(static_cast<MouseButton>(button)); }
float ScriptModule::GetMouseWheelMove() { return Input::GetMouseWheelMove(); }

// Screen and camera

Vector2 ScriptModule::GetScreenSize() { return services_.Get<Services::ISceneService>().GetScreenFit().screen; }
Vector2 ScriptModule::GetLayoutSize() { return services_.Get<Services::ISceneService>().GetScreenFit().layout; }

Vector2 ScriptModule::WorldToScreen(Vector2 world) {
    auto view = ActiveCameraView(GetActiveWorld(), services_);
    return view ? RenderProjector::FramebufferToScreen(RenderProjector::WorldToFramebuffer(world, *view), *view) : world;
}

Vector2 ScriptModule::ScreenToWorld(Vector2 screen) {
    auto view = ActiveCameraView(GetActiveWorld(), services_);
    return view ? RenderProjector::FramebufferToWorld(RenderProjector::ScreenToFramebuffer(screen, *view), *view) : screen;
}

// The ground-plane point on the same view ray; the default camera's is (x, y - z cos 30).
Vector2 ScriptModule::ViewLift(float x, float y, float z) {
    auto view = ActiveCameraView(GetActiveWorld(), services_);
    if (!view || view->IsDefaultOrientation()) return {x, y - z * World3D::kPitchCos};
    const World3D::View v = RenderProjector::View3D(*view);
    return v.FramebufferToGround(v.WorldToFramebuffer(x, y, z));
}

Vector2 ScriptModule::ViewProject(float x, float y, float z) {
    auto view = ActiveCameraView(GetActiveWorld(), services_);
    if (!view) return {x, y - z * World3D::kPitchCos};
    return RenderProjector::FramebufferToScreen(RenderProjector::View3D(*view).WorldToFramebuffer(x, y, z), *view);
}

// Collision and movement

bool ScriptModule::AreColliding(Entity a, Entity b) {
    auto* collision = TopSystem<Systems::CollisionSystem>(services_);
    return collision && collision->AreColliding(a, b);
}

std::vector<Entity> ScriptModule::GetCollisions(Entity entity) {
    auto* collision = TopSystem<Systems::CollisionSystem>(services_);
    if (!collision) return {};
    auto collisions = collision->GetCollisionsWith(entity);
    return std::vector<Entity>(collisions.begin(), collisions.end());
}

void ScriptModule::IssueMoveCommand(Entity entity, float x, float y) {
    if (auto* movement = TopSystem<Systems::MovementSystem>(services_)) movement->IssueMoveCommand(entity, {x, y});
}

// Navigation

Systems::NavigationSystem* ScriptModule::TopNavigation() const {
    return TopSystem<Systems::NavigationSystem>(services_);
}

bool ScriptModule::NavIsWalkable(float x, float y) {
    auto* nav = TopNavigation();
    return nav && nav->IsWalkable({x, y});
}

void ScriptModule::NavSetDebugDraw(bool enabled) {
    if (auto* nav = TopNavigation()) nav->SetParameter("debugDraw", Value{enabled});
}

std::optional<float> ScriptModule::NavFloorHeight(float x, float y, float z) {
    auto* nav = TopNavigation();
    return nav ? nav->FloorHeight({x, y}, z) : std::nullopt;
}

Vector3 ScriptModule::NavSlide(float x, float y, float z, float dx, float dy) {
    auto* nav = TopNavigation();
    return nav ? nav->Slide({x, y, z}, {dx, dy}) : Vector3{x + dx, y + dy, z};
}

bool ScriptModule::NavCanWalk(float x1, float y1, float x2, float y2, float z) {
    auto* nav = TopNavigation();
    return nav && nav->HasLineOfSight({x1, y1}, {x2, y2}, z);
}

std::optional<Vector3> ScriptModule::NavPick(float x, float y) {
    auto* nav = TopNavigation();
    if (!nav) return std::nullopt;
    // The view ray through the ground point (x, y): what the camera sees there.
    if (auto view = ActiveCameraView(GetActiveWorld(), services_); view && !view->IsDefaultOrientation()) {
        const auto v = RenderProjector::View3D(*view);
        return nav->PickFloor(v.RayAt(v.WorldToFramebuffer(x, y, 0.0f)));
    }
    return nav->PickFloor({x, y});
}

std::vector<Vector3> ScriptModule::NavFindPath(float x1, float y1, float x2, float y2, float z1) {
    auto* nav = TopNavigation();
    return nav ? nav->FindPath({x1, y1}, {x2, y2}, z1) : std::vector<Vector3>{};
}

std::shared_ptr<ScriptModule::NavReachMap> ScriptModule::NavReach(float x, float y, float z, float budget,
                                                                  const std::vector<Vector3>& blockers) {
    auto* nav = TopNavigation();
    if (!nav) return nullptr;
    auto reach = std::make_shared<NavReachMap>(nav->ComputeReach({x, y}, z, budget, blockers));
    if (reach->start < 0) return nullptr;
    return reach;
}

std::optional<float> ScriptModule::NavReachCost(const NavReachMap& reach, float x, float y, float z) {
    auto* nav = TopNavigation();
    return nav ? nav->ReachCost(reach, {x, y}, z) : std::nullopt;
}

std::vector<Vector3> ScriptModule::NavReachPath(const NavReachMap& reach, float x, float y, float z) {
    auto* nav = TopNavigation();
    return nav ? nav->ReachPath(reach, {x, y}, z) : std::vector<Vector3>{};
}

std::vector<ScriptModule::NavReachRun> ScriptModule::NavReachRuns(const NavReachMap& reach) {
    auto* nav = TopNavigation();
    return nav ? nav->ReachRuns(reach) : std::vector<NavReachRun>{};
}

// Sight lines (z is eye height) blocked by terrain and static colliders; clear with no navmesh.
bool ScriptModule::NavCanSee(float x1, float y1, float z1, float x2, float y2, float z2) {
    auto* nav = TopNavigation();
    return !nav || nav->CanSee({x1, y1, z1}, {x2, y2, z2});
}

// The metric NavReach budgets use.
float ScriptModule::NavGroundDistance(float x1, float y1, float x2, float y2) {
    auto* nav = TopNavigation();
    if (!nav) {
        const float dx = x2 - x1, dy = (y2 - y1) * 2.0f;
        return std::sqrt(dx * dx + dy * dy);
    }
    return nav->GroundDistance({x1, y1}, {x2, y2});
}

// Drawing

namespace {
void IssueDraw(ServiceLocator& services, Systems::DrawCommand cmd) {
    if (auto* rs = TopSystem<Systems::RenderSystem>(services)) rs->IssueDrawCommand(std::move(cmd));
}
}  // namespace

void ScriptModule::DrawCircle(float x, float y, float radius, Color color, const std::string& layer) {
    IssueDraw(services_, Systems::DrawCircleCmd{layer, x, y, radius, color});
}

void ScriptModule::DrawEllipse(float x, float y, float radiusH, float radiusV, Color color, const std::string& layer) {
    IssueDraw(services_, Systems::DrawEllipseCmd{layer, x, y, radiusH, radiusV, color});
}

void ScriptModule::DrawLine(float x1, float y1, float x2, float y2, Color color, const std::string& layer) {
    IssueDraw(services_, Systems::DrawLineCmd{layer, x1, y1, x2, y2, color});
}

void ScriptModule::DrawPolygon(std::vector<Vector2> points, Color color, const std::string& layer) {
    IssueDraw(services_, Systems::DrawPolygonCmd{layer, std::move(points), color});
}

void ScriptModule::DrawText(const std::string& text, float x, float y, int fontSize, Color color,
                            const std::string& layer, const std::string& font) {
    IssueDraw(services_, Systems::DrawTextCmd{layer, text, x, y, fontSize, color, font});
}

void ScriptModule::FillRect(float x, float y, float width, float height, Color color, const std::string& layer) {
    IssueDraw(services_, Systems::DrawRectCmd{layer, x, y, width, height, color});
}

float ScriptModule::MeasureText(const std::string& text, int fontSize, const std::string& font) {
    return RenderContext::MeasureText(text.c_str(), fontSize, font);
}

void ScriptModule::SetMsaaEnabled(bool enabled) { Systems::RenderCompositor::SetMsaaEnabled(enabled); }
bool ScriptModule::IsMsaaEnabled() { return Systems::RenderCompositor::IsMsaaEnabled(); }

// Audio and assets

Services::SoundId ScriptModule::PlaySound(const std::string& asset, float volume, bool loop, Services::ChannelId channel) {
    return services_.Get<Services::IAudioService>().Play(Path(asset), volume, loop, channel);
}

void ScriptModule::StopSound(Services::SoundId id) { services_.Get<Services::IAudioService>().Stop(id); }
void ScriptModule::StopAllSounds() { services_.Get<Services::IAudioService>().StopAll(); }

// False once it finished or was stopped (also when the engine stops everything between Play
// and the editor).
bool ScriptModule::IsSoundPlaying(Services::SoundId id) {
    return services_.Get<Services::IAudioService>().GetPlayback(id).has_value();
}

void ScriptModule::SetChannelVolume(Services::ChannelId channel, float volume) {
    services_.Get<Services::IAudioService>().SetChannelVolume(channel, volume);
}

float ScriptModule::GetChannelVolume(Services::ChannelId channel) {
    return services_.Get<Services::IAudioService>().GetChannelVolume(channel);
}

// A no-op once it's loaded or loading.
void ScriptModule::LoadTexture(const std::string& path) {
    auto& assets = services_.Get<Services::IAssetService>();
    if (!assets.GetAsset(Path(path))) assets.LoadAsset<Texture>(Path(path));
}

// Network

bool ScriptModule::NetStart(NetworkMode mode, const std::string& address, int port) {
    auto& net = services_.Get<Services::INetworkService>();
    if (net.IsRunning()) net.Stop();
    netInbox_.clear();
    NetworkConfig config;
    config.mode = mode;
    config.address = address;
    config.port = static_cast<uint16_t>(port);
    return net.Start(config);
}

bool ScriptModule::NetHost(int port) { return NetStart(NetworkMode::Server, "", port); }
bool ScriptModule::NetJoin(const std::string& address, int port) { return NetStart(NetworkMode::Client, address, port); }
void ScriptModule::NetStop() { services_.Get<Services::INetworkService>().Stop(); }

std::string ScriptModule::NetMode() {
    auto& net = services_.Get<Services::INetworkService>();
    if (!net.IsRunning()) return "none";
    return net.GetMode() == NetworkMode::Server ? "server" : "client";
}

int ScriptModule::NetPeers() {
    return static_cast<int>(services_.Get<Services::INetworkService>().GetConnectedPeers());
}

void ScriptModule::NetSend(const std::string& data) {
    auto& net = services_.Get<Services::INetworkService>();
    if (!net.IsRunning()) return;
    PacketWriter writer;
    writer.BeginPacket(PacketType::ScriptMessage).WriteBytes(data.data(), data.size());
    SerialBuffer packet = writer.Build();
    if (net.GetMode() == NetworkMode::Client) net.SendToServer(packet.Data(), packet.Size());
    else net.BroadcastToClients(packet.Data(), packet.Size());
}

std::vector<NetScriptEvent> ScriptModule::NetPoll() {
    std::vector<NetScriptEvent> events(netInbox_.begin(), netInbox_.end());
    netInbox_.clear();
    return events;
}

}  // namespace Elysium
