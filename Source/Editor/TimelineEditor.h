#pragma once

#include <optional>
#include <set>
#include <string>
#include <vector>
#include "Core/Timeline.h"
#include "Editor/Editor.h"

namespace Elysium {

struct EditorDocument;

// Previews the active timeline tab's own copy every frame, shown or not. Recording diffs the
// subject against how the last preview left it, so any editing path records without knowing
// about timelines.
class TimelineEditor : public Editor {
   public:
    static constexpr const char* Title = "Timeline";

    explicit TimelineEditor(EditorApplication& editor) : Editor(editor, Title) {}

    void Draw() override;

   private:
    void Advance(EditorDocument& document, const Timeline& timeline);
    void Preview(EditorDocument& document, const Timeline& timeline);
    // Only while the mouse or a widget is in use, so an undo isn't recorded as a key.
    void Record(EditorDocument& document);

    void DrawTransport(EditorDocument& document, const Timeline& timeline);
    void DrawDopesheet(EditorDocument& document, const Timeline& timeline);
    void DrawAddTrackMenu(EditorDocument& document, const Timeline& timeline, const std::string& target);
    void DrawKeyStrip(EditorDocument& document, const Timeline& timeline);

    // Edits a copy, committed after drawing so nothing changes under the draw loop.
    Timeline& Edit(const Timeline& timeline, const char* label);
    void Commit();
    void GestureForLastItem(EditorDocument& document, const char* label);

    std::string error_;
    const EditorDocument* shown_ = nullptr;

    std::optional<Timeline> pending_;
    std::string pendingLabel_;

    std::vector<TimelineKeyRef> selected_;
    std::set<std::string> collapsed_;
    std::string addTrackTarget_;
    bool draggingKeys_ = false;
    bool scrubbing_ = false;
    float dragStartX_ = 0.0f;
    Timeline dragOrigin_;
    std::vector<TimelineKeyRef> dragKeys_;

    bool recording_ = false;
    bool recordGesture_ = false;
    std::vector<TimelineField> applied_;
    const EditorDocument* appliedFor_ = nullptr;
};

}  // namespace Elysium
