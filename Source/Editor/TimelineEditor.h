#pragma once

#include <imgui.h>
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
// about timelines. The dopesheet only drives playback; keys are edited in the curve view.
class TimelineEditor : public Editor {
   public:
    static constexpr const char* Title = "Timeline";

    explicit TimelineEditor(EditorApplication& editor) : Editor(editor, Title) {}

    void Draw() override;

    // Maps the visible span of time onto a strip of the window, shared by every view so their rulers agree.
    struct TimeAxis {
        float left, width, start, span, duration;
        float extent;  // the duration, or further if keys or events lie past it
        float X(float time) const { return left + (time - start) / span * width; }
        float Time(float x) const;  // never negative
    };

   private:
    enum class View {
        Dopesheet,
        Curves,
        Parameters,
    };

    void Advance(EditorDocument& document, const Timeline& timeline);
    void Preview(EditorDocument& document, const Timeline& timeline);
    // Only while the mouse or a widget is in use, so an undo isn't recorded as a key.
    void Record(EditorDocument& document);
    // What the preview plays the parameters as: the tab's values, else defaults, else zero.
    TimelineValues PreviewParameters(const EditorDocument& document, const Timeline& timeline) const;
    // Where looped preview playback repeats: the loop region, else the whole timeline.
    std::pair<float, float> LoopRegion(const Timeline& timeline) const;

    TimeAxis Axis(const Timeline& timeline, float left, float width) const;
    // Ctrl+wheel zooms about the mouse, Shift+wheel or middle-drag scrolls, F frames the whole timeline.
    void HandleViewInput(const TimeAxis& axis);

    void DrawTransport(EditorDocument& document, const Timeline& timeline);
    void DrawDopesheet(EditorDocument& document, const Timeline& timeline);
    void DrawAddTrackMenu(EditorDocument& document, const Timeline& timeline);
    void DrawLoopRegion(const Timeline& timeline, const TimeAxis& axis, float top, float bottom);
    // Under the dopesheet and curve views: the visible span within the whole timeline, dragged to scroll.
    void DrawScrollbar();
    void DrawCurves(EditorDocument& document, const Timeline& timeline);
    void DrawCurveKey(EditorDocument& document, const Timeline& timeline);
    void DrawCurveGraph(EditorDocument& document, const Timeline& timeline);
    void DrawParameters(EditorDocument& document, const Timeline& timeline);

    // Edits a copy, committed after drawing so nothing changes under the draw loop.
    Timeline& Edit(const Timeline& timeline, const char* label);
    void Commit();
    void GestureForLastItem(EditorDocument& document, const char* label);
    std::string TrackName(const EditorDocument& document, const TimelineTrack& track) const;

    std::string error_;
    const EditorDocument* shown_ = nullptr;

    std::optional<Timeline> pending_;
    std::string pendingLabel_;

    std::optional<View> showView_;
    std::set<std::string> collapsed_;
    bool scrubbing_ = false;

    float viewStart_ = 0.0f;
    std::optional<float> viewSpan_;  // the whole timeline until zoomed
    bool panning_ = false;
    std::optional<TimeAxis> shownAxis_;  // the last view drawn, for the scrollbar under it
    float scrollGrab_ = 0.0f;

    bool looping_ = false;
    std::optional<std::pair<float, float>> loopRegion_;
    float loopGrab_ = 0.0f;  // where in the region the bar was grabbed

    int curveTrack_ = -1;
    std::optional<size_t> curveKey_;
    bool draggingKey_ = false;
    size_t dragKey_ = 0;
    size_t dragComponent_ = 0;
    ImVec2 dragStart_;
    Timeline dragOrigin_;
    // Held while dragging so the auto-fit range doesn't chase the key.
    std::optional<std::pair<float, float>> dragRange_;

    bool recording_ = false;
    bool recordGesture_ = false;
    std::vector<TimelineField> applied_;
    const EditorDocument* appliedFor_ = nullptr;
};

}  // namespace Elysium
