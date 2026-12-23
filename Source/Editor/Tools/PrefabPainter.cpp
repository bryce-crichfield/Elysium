#include "Editor/Tools/PrefabPainter.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <unordered_map>

#include "Core/Components/ColliderComponent.h"
#include "Core/Components/LayerComponent.h"
#include "Core/Components/ModelComponent.h"
#include "Core/Components/PrefabInstanceComponent.h"
#include "Core/Components/TransformComponent.h"
#include "Core/Math/Polygon.h"
#include "Core/Math/World3D.h"
#include "Core/Path.h"
#include "Core/PrefabInstance.h"
#include "Core/World.h"
#include "Editor/Editor.h"
#include "Editor/EditorApplication.h"
#include "Editor/Style/Theme.h"
#include "Editor/Viewport/OverlayPainter.h"
#include "imgui.h"

namespace Elysium {

namespace {

std::string Number(float value) {
    char text[32];
    snprintf(text, sizeof(text), "%g", value);
    return text;
}

// A quarter turn on the ground, where a y counts twice an x.
Vector2 QuarterTurn(Vector2 p) { return {p.y * World3D::kGroundDepth, -p.x / World3D::kGroundDepth}; }

bool Near(Vector2 a, Vector2 b, Vector2 tolerance) {
    return std::fabs(a.x - b.x) <= tolerance.x && std::fabs(a.y - b.y) <= tolerance.y;
}

// Only a scene paints onto a focused layer; in a prefab each placement keeps its own.
bool CanPaint(const EditorApplication& editor) {
    const EditorDocument* document = editor.GetActiveDocumentInfo();
    if (document && document->IsPrefab()) return true;
    const std::string& layer = editor.GetActiveLayer();
    return !layer.empty() && !editor.IsLayerLocked(layer);
}

}  // namespace

void PrefabPainter::Reset() {
    stroking_ = false;
    taken_.clear();
    phasePrefab_.clear();
    phase_.clear();
}

void PrefabPainter::EnterSelectedParent(World& world, EditorApplication& editor) {
    const auto& selected = editor.GetSelectedEntities();
    // Things hung under a placement don't make it a group.
    if (selected.size() == 1 && editor.IsParent(selected.front()) && !world.HasComponent<PrefabInstanceComponent>(selected.front())) {
        editor.EnterParent(selected.front());
    }
}

Lattice PrefabPainter::TileLattice(const EditorApplication& editor, const PaintBrush& brush) {
    return editor.GetGrid().lattice == GridLattice::Isometric ? Lattice::Isometric(brush.tile.x, brush.tile.y)
                                                              : Lattice::Square(brush.tile.x, brush.tile.y);
}

std::vector<Vector2> PrefabPainter::PlacedAt(World& world, EditorApplication& editor, const std::string& prefab) {
    const std::string wanted = Path(prefab).GetFullPath();
    const std::string& layer = editor.GetActiveLayer();
    std::unordered_map<std::string, bool> matches;
    std::vector<Vector2> positions;
    world.Query<TransformComponent, PrefabInstanceComponent>([&](Entity e, auto& transform, auto& instance) {
        if (!PrefabInstances::IsRoot(world, e)) return;
        if (!layer.empty() && editor.GetEntityLayer(e) != layer) return;
        const std::string path = instance.FullPath();
        auto it = matches.find(path);
        if (it == matches.end()) it = matches.emplace(path, SamePath(path, wanted)).first;
        if (it->second) positions.push_back({transform.worldX, transform.worldY});
    });
    return positions;
}

Vector2 PrefabPainter::StartTile(World& world, EditorApplication& editor, const PaintBrush& brush, Vector2 at) {
    const bool snaps = editor.GetGrid().snapEnabled || brush.shape != PaintShape::Brush;
    if (!snaps) return at;
    if (brush.lineUp && brush.shape != PaintShape::Line) {
        if (phasePrefab_ != brush.prefab) {
            phasePrefab_ = brush.prefab;
            phase_ = PlacedAt(world, editor, brush.prefab);
            if (phase_.size() > 1) phase_.resize(1);
        }
        if (!phase_.empty()) return TileLattice(editor, brush).Nearest(at, phase_.front());
    }
    return editor.GetGrid().CellLattice().Nearest(at, {0.0f, 0.0f});
}

PrefabPainter::Tiles PrefabPainter::StrokeTiles(const EditorApplication& editor, const PaintBrush& brush, Vector2 to) const {
    const Lattice lattice = TileLattice(editor, brush);
    if (brush.shape == PaintShape::Fill) return {lattice.Block(start_, to), false};
    if (brush.shape == PaintShape::Line) {
        Lattice::Row row = lattice.Line(start_, to);
        return {std::move(row.points), row.alongB};
    }
    return {{editor.GetGrid().snapEnabled ? lattice.Nearest(to, start_) : to}, false};
}

bool PrefabPainter::HandleInput(World& world, EditorApplication& editor, const ViewportInput& in, const PaintBrush& brush) {
    if (brush.prefab.empty() || !CanPaint(editor)) {
        stroking_ = false;
        return false;
    }

    if (stroking_ && !ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        stroking_ = false;
        if (brush.shape != PaintShape::Brush) Place(world, editor, brush, StrokeTiles(editor, brush, in.mouseWorld));
        phasePrefab_.clear();
        return true;
    }

    if (in.hovered && in.rightClicked && !stroking_) {
        EnterSelectedParent(world, editor);
        Erase(world, editor, in.mouseWorld, brush);
        phasePrefab_.clear();
        return true;
    }

    if (in.hovered && in.clicked) {
        EnterSelectedParent(world, editor);
        stroking_ = true;
        start_ = StartTile(world, editor, brush, in.mouseWorld);
        taken_ = PlacedAt(world, editor, brush.prefab);
    }
    if (!stroking_) return false;
    if (brush.shape == PaintShape::Brush && in.hovered) Place(world, editor, brush, StrokeTiles(editor, brush, in.mouseWorld));
    return true;
}

void PrefabPainter::Place(World& world, EditorApplication& editor, const PaintBrush& brush, const Tiles& tiles) {
    // A quarter tile: neighbours are half a tile apart at the closest. Freehand, any new spot will do.
    const bool freehand = brush.shape == PaintShape::Brush && !editor.GetGrid().snapEnabled;
    const Vector2 tolerance = freehand ? Vector2{1.0f, 1.0f} : Vector2{brush.tile.x * 0.25f, brush.tile.y * 0.25f};
    const std::string& layer = editor.GetActiveLayer();

    for (const Vector2& at : tiles.at) {
        if (std::any_of(taken_.begin(), taken_.end(), [&](Vector2 p) { return Near(p, at, tolerance); })) continue;

        if (editor.GetActiveParent() == INVALID_ENTITY) {
            const std::string name = std::filesystem::path(brush.prefab).stem().string() + " Group";
            editor.EnterParent(editor.CreateParent(name, at, layer));
        }
        const Entity placed = editor.InstantiatePrefab(Path(brush.prefab).GetFullPath());
        if (placed == INVALID_ENTITY || !world.HasComponent<TransformComponent>(placed)) return;
        taken_.push_back(at);

        const Vector2 local = editor.ToLocal(world.GetParent(placed), at);
        auto& transform = world.GetComponent<TransformComponent>(placed);
        transform.localX = local.x;
        transform.localY = local.y;
        transform.worldX = at.x;
        transform.worldY = at.y;
        if (tiles.turned) Turn(world, editor, placed);

        const Entity group = world.GetParent(placed);
        if (!layer.empty()) {
            // LayerComponent is PlacementOwned so that this override can be saved.
            if (world.HasComponent<LayerComponent>(placed)) world.GetComponent<LayerComponent>(placed).name = layer;
            else world.AddComponent<LayerComponent>(placed, LayerComponent(layer));
        } else if (group != INVALID_ENTITY && group == editor.GetActiveParent() && !world.HasComponent<LayerComponent>(group)) {
            world.AddComponent<LayerComponent>(group, LayerComponent(editor.GetEntityLayer(placed)));
        }
    }
}

void PrefabPainter::Turn(World& world, EditorApplication& editor, Entity placement) {
    ServiceLocator& services = editor.GetServices();
    const std::string instanceId = world.GetComponent<PrefabInstanceComponent>(placement).instanceId;
    for (Entity entity : world.GetSubtree(placement)) {
        if (!world.HasComponent<PrefabInstanceComponent>(entity)) continue;
        const auto& tag = world.GetComponent<PrefabInstanceComponent>(entity);
        const int id = tag.localEntityId;
        if (tag.instanceId != instanceId || id < 0) continue;
        auto set = [&](const char* component, const char* field, const std::string& value) {
            PrefabInstances::Override(&world, placement, {id, component, field, value}, services);
        };
        if (world.HasComponent<ModelComponent>(entity)) {
            set("ModelComponent", "yaw", Number(world.GetComponent<ModelComponent>(entity).yaw - 90.0f));
        }
        if (world.HasComponent<ColliderComponent>(entity)) {
            Polygon outline = world.GetComponent<ColliderComponent>(entity).LocalPolygon();
            for (Vector2& p : outline.Points()) p = QuarterTurn(p);
            if (outline.IsValid()) set("ColliderComponent", "points", outline.Format());
        }
        if (entity != placement && world.HasComponent<TransformComponent>(entity)) {
            const auto& t = world.GetComponent<TransformComponent>(entity);
            const Vector2 at = QuarterTurn({t.localX, t.localY});
            set("TransformComponent", "x", Number(at.x));
            set("TransformComponent", "y", Number(at.y));
        }
    }
}

void PrefabPainter::Erase(World& world, EditorApplication& editor, Vector2 at, const PaintBrush& brush) const {
    const std::string& layer = editor.GetActiveLayer();
    const Lattice lattice = TileLattice(editor, brush);
    Entity nearest = INVALID_ENTITY;
    float best = 0.0f;
    world.Query<TransformComponent, PrefabInstanceComponent>([&](Entity e, auto& transform, auto&) {
        if (!PrefabInstances::IsRoot(world, e) || editor.PickTarget(e) != e) return;
        if (!layer.empty() && editor.GetEntityLayer(e) != layer) return;
        const Vector2 steps = lattice.ToSteps(at - Vector2{transform.worldX, transform.worldY});
        const float distance = std::max(std::fabs(steps.x), std::fabs(steps.y));
        if (distance > 0.5f || (nearest != INVALID_ENTITY && distance >= best)) return;
        nearest = e;
        best = distance;
    });
    if (nearest != INVALID_ENTITY) editor.DeleteEntity(nearest);
}

void PrefabPainter::DrawOverlay(World& world, EditorApplication& editor, const ViewportInput& in, const PaintBrush& brush,
                                OverlayPainter& painter) {
    if (brush.prefab.empty() || !CanPaint(editor) || (!in.hovered && !stroking_)) return;

    const Tiles tiles = stroking_ ? StrokeTiles(editor, brush, in.mouseWorld)
                                  : Tiles{{StartTile(world, editor, brush, in.mouseWorld)}, false};
    const Lattice lattice = TileLattice(editor, brush);
    const ImVec4& color = Editor::Palette().Accent;
    for (const Vector2& at : tiles.at) {
        if (brush.shape == PaintShape::Line) {
            const Vector2 half = (tiles.turned ? lattice.b : lattice.a) * 0.5f;
            painter.Line(at - half, at + half, color, painter.LineWidth() + 3.0f);
            painter.Cross(at, color);
            continue;
        }
        const Vector2 a = lattice.a * 0.5f, b = lattice.b * 0.5f;
        painter.Polygon({at - a - b, at + a - b, at + a + b, at - a + b}, color, 0.22f, painter.LineWidth() + 1.0f);
    }
}

}  // namespace Elysium
