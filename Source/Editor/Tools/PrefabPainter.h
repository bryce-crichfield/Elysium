#pragma once

#include <string>
#include <vector>
#include "Core/Entity.h"
#include "Core/Math/Lattice.h"
#include "Core/Math/MathTypes.h"
#include "Editor/Tools/ViewportTool.h"  // ViewportInput

namespace Elysium {
class World;
class OverlayPainter;
class EditorApplication;

enum class PaintShape { Brush, Fill, Line };

struct PaintBrush {
    std::string prefab;
    PaintShape shape = PaintShape::Brush;
    Vector2 tile;
    bool lineUp = true;
};

// Paints prefab placements under one parent, a tile at a time. Right-click erases.
class PrefabPainter {
public:
    // Returns true when it consumed the input, so the viewport doesn't also pick or pan.
    bool HandleInput(World& world, EditorApplication& editor, const ViewportInput& input, const PaintBrush& brush);

    void DrawOverlay(World& world, EditorApplication& editor, const ViewportInput& input, const PaintBrush& brush,
                     OverlayPainter& painter);

    void Reset();

    bool IsStroking() const { return stroking_; }

private:
    struct Tiles {
        std::vector<Vector2> at;
        bool turned = false;
    };

    static void EnterSelectedParent(World& world, EditorApplication& editor);
    static Lattice TileLattice(const EditorApplication& editor, const PaintBrush& brush);
    Vector2 StartTile(World& world, EditorApplication& editor, const PaintBrush& brush, Vector2 at);
    Tiles StrokeTiles(const EditorApplication& editor, const PaintBrush& brush, Vector2 to) const;
    void Place(World& world, EditorApplication& editor, const PaintBrush& brush, const Tiles& tiles);
    void Erase(World& world, EditorApplication& editor, Vector2 at, const PaintBrush& brush) const;
    static void Turn(World& world, EditorApplication& editor, Entity placement);
    static std::vector<Vector2> PlacedAt(World& world, EditorApplication& editor, const std::string& prefab);

    bool stroking_ = false;
    Vector2 start_{};
    std::vector<Vector2> taken_;

    // Cached: comparing prefab paths reads the disk.
    std::string phasePrefab_;
    std::vector<Vector2> phase_;
};

}  // namespace Elysium
