#include "Editor/Tools/PaintTool.h"

#include <string>

#include "extras/IconsFontAwesome6.h"
#include "Editor/EditorApplication.h"
#include "imgui.h"

namespace Elysium {

const char* PaintTool::Icon() const { return ICON_FA_PAINT_ROLLER; }

const char* PaintTool::Unavailable(EditorApplication& editor, bool isScene) const {
    (void)isScene;  // a prefab can be painted too
    // Only what you cannot fix from inside the tool belongs here, because Unavailable both
    // disables the button and steps away from an active tool. The brush lives in this tool's own
    // settings panel, which only shows while the tool is active -- gating on it made the tool
    // impossible to select and its brush impossible to set. A missing brush or an unfocused
    // layer leaves the tool selectable but inert, and says so in the toolbar instead.
    const EditorDocument* document = editor.GetActiveDocumentInfo();
    return document && (document->IsScene() || document->IsPrefab()) ? nullptr : "Open a scene or prefab to paint in";
}

void PaintTool::OnDeactivate(EditorApplication& editor) {
    painter_.Reset();
    if (stroking_) {
        editor.EndGesture();
        stroking_ = false;
    }
}

ToolStatus PaintTool::Status(EditorApplication& editor) const {
    // Everything that stops a stroke landing is said here rather than by disabling the tool, so the
    // tool stays selectable while you go and fix it. Most specific thing first.
    const std::string& layer = editor.GetActiveLayer();

    if (brushPrefab_.empty()) return {"Pick a prefab in the tool settings " ICON_FA_WRENCH};
    const EditorDocument* document = editor.GetActiveDocumentInfo();
    if (document && document->IsScene()) {
        if (layer.empty()) return {"Focus a layer in the layer drawer to paint onto"};
        if (editor.IsLayerLocked(layer)) return {layer + " is locked", ToolStatusLevel::Warning};
    }
    std::string text = editor.GetActiveParent() != INVALID_ENTITY ? "Painting in here" : "Painting starts a new group";
    if ((PaintShape)shape_ == PaintShape::Brush && !editor.GetGrid().snapEnabled) text += " (snap off - freehand)";
    return {text, ToolStatusLevel::Working};
}

bool PaintTool::HandleInput(ToolContext& context) {
    // One gesture per stroke, so dragging across forty cells is one Ctrl+Z rather than forty.
    // Opened on the press and closed once the stroke ends, independently of whether any cell was actually
    // painted -- an empty gesture leaves no entry behind.
    if (context.input.clicked && context.input.hovered && !stroking_) {
        context.editor.BeginGesture("Paint Prefabs");
        stroking_ = true;
    }
    const bool consumed = painter_.HandleInput(context.world, context.editor, context.input, Brush());
    // After the painter, which lays a fill or line down on release.
    if (stroking_ && !painter_.IsStroking()) {
        context.editor.EndGesture();
        stroking_ = false;
    }
    return consumed;
}

void PaintTool::DrawOverlay(ToolContext& context, OverlayPainter& painter) {
    painter_.DrawOverlay(context.world, context.editor, context.input, Brush(), painter);
}

}  // namespace Elysium
