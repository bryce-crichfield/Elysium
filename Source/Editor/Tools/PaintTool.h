#pragma once

#include <string>
#include "Editor/Tools/PrefabPainter.h"
#include "Editor/Tools/ViewportTool.h"

namespace Elysium {

// Stamps prefab placements into a group (see PrefabPainter). A whole drag is one undo step.
class PaintTool : public ViewportTool {
   public:
    const char* Name() const override { return "Paint"; }
    const char* Icon() const override;
    const char* Tooltip() const override { return "Paint prefabs (6) - drag to place, right-click erases"; }

    const char* Unavailable(EditorApplication& editor, bool isScene) const override;

    ToolParameters Parameters() override {
        return {this, {
            Field("Prefab", &PaintTool::brushPrefab_, "prefab").Asset(AssetKind::Prefab),
            Field("Shape", &PaintTool::shape_, "shape").Choices({"Brush", "Fill", "Line"}),
            Field("Tile Size", &PaintTool::tile_, "tile"),
            Field("Line Up", &PaintTool::lineUp_, "lineUp"),
        }};
    }

    void OnDeactivate(EditorApplication& editor) override;
    ToolStatus Status(EditorApplication& editor) const override;

    void DrawOverlay(ToolContext& context, OverlayPainter& painter) override;
    bool HandleInput(ToolContext& context) override;

   private:
    // Project-relative path of the prefab each click stamps; empty until one is picked.
    std::string brushPrefab_;
    int shape_ = 0;
    Vector2 tile_{128.0f, 64.0f};
    bool lineUp_ = true;
    PaintBrush Brush() const { return {brushPrefab_, (PaintShape)shape_, tile_, lineUp_}; }

    PrefabPainter painter_;
    // Whether a stroke's undo gesture is currently open.
    bool stroking_ = false;
};

}  // namespace Elysium
