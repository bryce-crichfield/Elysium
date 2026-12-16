#pragma once

#include <optional>
#include <set>
#include <string>
#include <vector>
#include "Core/Timeline.h"
#include "Editor/Editor.h"

namespace Elysium {

struct EditorDocument;

// The Timeline tab, along the bottom: for the timeline open in the Viewport, play, rewind and
// reload, the preview's parameter values, and a dopesheet of its tracks and events with a
// playhead to scrub. Every frame, shown or not, it plays the timeline onto the tab's subject at
// the playhead. It works on the tab's own copy of the timeline (EditorDocument::timeline);
// Reload reverts that copy to the file.
//
// Recording: with it on and play paused, whatever you change on the subject (the gizmo, the
// Inspector) becomes a key at the playhead. It finds the change by comparing the subject with
// how the timeline left it last frame, so every way of editing records without knowing about
// timelines.
class TimelineEditor : public Editor {
public:
    static constexpr const char* Title = "Timeline";

    explicit TimelineEditor(EditorApplication& editor) : Editor(editor, Title) {}

    void Draw() override;

private:
    void Advance(EditorDocument& document, const Timeline& timeline);
    // Keys what was changed on the subject since the last preview. Only while you're working
    // the mouse or a widget, so an undo (which also changes the subject) isn't recorded.
    void Record(EditorDocument& document);
    void Preview(EditorDocument& document, const Timeline& timeline);
    void DrawTransport(EditorDocument& document, const Timeline& timeline);
    // Track list (grouped by entity, [+] to add, right-click to delete) beside the keys (click to
    // select, Shift-click for more, drag to move, Delete to remove) and the ruler to scrub.
    void DrawDopesheet(EditorDocument& document, const Timeline& timeline);
    // The fields of the subject a track could be added for, under `target` (all when empty).
    void DrawAddTrackMenu(EditorDocument& document, const Timeline& timeline, const std::string& target);
    // The selected keys' time, value and ease, and delete.
    void DrawKeyStrip(EditorDocument& document, const Timeline& timeline);

    // Edits are made on a copy and committed once the frame's drawing is done, so nothing the
    // draw loop is walking changes under it.
    Timeline& Edit(const Timeline& timeline, const char* label);
    void Commit();
    // Brackets the active widget's edits as one undo step.
    void GestureForLastItem(EditorDocument& document, const char* label);

    std::string error_;  // why the preview can't play, shown over the dopesheet

    std::optional<Timeline> pending_;
    std::string pendingLabel_;

    // Selection and dragging
    std::vector<TimelineKeyRef> selected_;
    std::set<std::string> collapsed_;  // entity groups folded shut
    std::string addTrackTarget_;       // the group the Add Track menu was opened for
    bool draggingKeys_ = false;
    bool scrubbing_ = false;
    float dragStartX_ = 0.0f;
    Timeline dragOrigin_;
    std::vector<TimelineKeyRef> dragKeys_;

    // Recording
    bool recording_ = false;
    bool recordGesture_ = false;  // a drag's keys are one undo step
    std::vector<TimelineField> applied_;  // the subject as the last preview left it
    const EditorDocument* appliedFor_ = nullptr;
    const EditorDocument* shown_ = nullptr;  // brings the tab forward when a timeline opens
};

}  // namespace Elysium
