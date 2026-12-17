#include "Editor/TimelineEditor.h"

#include <imgui.h>
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>

#include "Core/Path.h"
#include "Core/Scene.h"
#include "Core/Timeline.h"
#include "Editor/Commands/EditorCommands.h"
#include "Editor/Editor.h"
#include "Editor/EditorApplication.h"
#include "Editor/Style/Palette.h"
#include "Editor/Widgets/Widgets.h"
#include "Interfaces/IAssetService.h"
#include "extras/IconsFontAwesome6.h"

namespace Elysium {

namespace {

constexpr float kLabelWidth = 220.0f;
constexpr float kRowHeight = 20.0f;
constexpr float kRulerHeight = 22.0f;
constexpr float kScrollbarHeight = 12.0f;
constexpr float kScrollbarThickness = 8.0f;
constexpr const char* kParameterTypes[] = {"bool", "int", "float", "vec2", "vec3", "vec4"};

std::vector<float> Components(const Value& value) {
    if (value.Is<bool>())
        return {value.As<bool>() ? 1.0f : 0.0f};
    if (value.Is<int>())
        return {(float)value.As<int>()};
    if (value.Is<float>())
        return {value.As<float>()};
    if (value.Is<Vector2>())
        return {value.As<Vector2>().x, value.As<Vector2>().y};
    if (value.Is<Vector3>())
        return {value.As<Vector3>().x, value.As<Vector3>().y, value.As<Vector3>().z};
    const Vector4 v = value.As<Vector4>();
    return {v.x, v.y, v.z, v.w};
}

Value WithComponent(const Value& value, size_t index, float x) {
    if (value.Is<bool>())
        return Value(x >= 0.5f);
    if (value.Is<int>())
        return Value((int)std::lround(x));
    if (value.Is<float>())
        return Value(x);
    if (value.Is<Vector2>()) {
        Vector2 v = value.As<Vector2>();
        (index == 0 ? v.x : v.y) = x;
        return Value(v);
    }
    if (value.Is<Vector3>()) {
        Vector3 v = value.As<Vector3>();
        (index == 0 ? v.x : index == 1 ? v.y
                                       : v.z) = x;
        return Value(v);
    }
    Vector4 v = value.As<Vector4>();
    (index == 0 ? v.x : index == 1 ? v.y
                    : index == 2   ? v.z
                                   : v.w) = x;
    return Value(v);
}

// Duration follows the content out, so a key dragged or recorded past the end still plays.
void GrowToContent(Timeline& timeline) {
    timeline.duration = std::max(timeline.duration, timeline.ContentEnd());
}

bool IsBound(const TimelineKey& key) {
    return !key.value.empty() && key.value[0] == '$';
}

using TimeAxis = TimelineEditor::TimeAxis;

void PushAxisClip(ImDrawList* draw, const TimeAxis& axis, float top, float bottom) {
    draw->PushClipRect(ImVec2(axis.left - 6.0f, top), ImVec2(axis.left + axis.width + 6.0f, bottom), true);
}

// Ticks along `top` at a step that keeps them apart at any zoom, with a grid line down to `gridBottom` every fifth.
void DrawRuler(ImDrawList* draw, const TimeAxis& axis, float top, float gridBottom) {
    const auto& palette = Editor::Palette();
    const ImU32 muted = palette.ToU32(palette.TextMuted);
    const ImU32 faint = palette.ToU32(palette.Border);
    float step = 0.001f;
    for (float s : {0.001f, 0.002f, 0.005f, 0.01f, 0.02f, 0.05f, 0.1f, 0.2f, 0.5f, 1.0f, 2.0f, 5.0f, 10.0f}) {
        step = s;
        if (s / axis.span * axis.width >= 12.0f)
            break;
    }
    const char* format = step < 0.01f ? "%.3f" : step < 0.1f ? "%.2f"
                                             : step < 1.0f   ? "%.1f"
                                                             : "%.0f";

    PushAxisClip(draw, axis, top, gridBottom);
    // Past the end nothing plays, so it's shaded.
    const float end = axis.X(axis.duration);
    if (end < axis.left + axis.width)
        draw->AddRectFilled(ImVec2(end, top), ImVec2(axis.left + axis.width + 6.0f, gridBottom),
                            palette.ToU32(palette.WithAlpha(palette.Crust, 0.5f)));

    const int first = std::max(0, (int)std::floor(axis.start / step));
    for (int i = first; i * step <= axis.start + axis.span + step * 0.01f; ++i) {
        const float x = axis.X(i * step);
        const bool major = i % 5 == 0;
        draw->AddLine(ImVec2(x, top + (major ? 4.0f : 12.0f)), ImVec2(x, top + kRulerHeight), muted);
        if (major) {
            char label[16];
            snprintf(label, sizeof(label), format, i * step);
            draw->AddText(ImVec2(x + 3.0f, top), muted, label);
            draw->AddLine(ImVec2(x, top + kRulerHeight), ImVec2(x, gridBottom), faint);
        }
    }
    draw->PopClipRect();
}

void DrawPlayhead(ImDrawList* draw, const TimeAxis& axis, float time, float top, float bottom) {
    const ImU32 color = Editor::Palette().ToU32(Editor::Palette().Error);
    const float x = axis.X(time);
    PushAxisClip(draw, axis, top, bottom);
    draw->AddLine(ImVec2(x, top), ImVec2(x, bottom), color, 2.0f);
    draw->AddTriangleFilled(ImVec2(x - 5.0f, top), ImVec2(x + 5.0f, top), ImVec2(x, top + 7.0f), color);
    draw->PopClipRect();
}

}  // namespace

void TimelineEditor::Draw() {
    const EditorDocument* active = editor_.GetActiveDocumentInfo();
    EditorDocument* document = active && active->IsTimeline() ? const_cast<EditorDocument*>(active) : nullptr;
    const Timeline* timeline = document ? document->timeline.get() : nullptr;

    if (document != appliedFor_) {
        applied_.clear();
        recording_ = false;
        collapsed_.clear();
        curveTrack_ = -1;
        curveKey_.reset();
        loopRegion_.reset();
        viewSpan_.reset();
        viewStart_ = 0.0f;
    }

    if (timeline) {
        // An undo can take the track or key out from under the curve view.
        if (curveTrack_ >= (int)timeline->tracks.size())
            curveTrack_ = -1;
        if (curveTrack_ < 0 || (curveKey_ && *curveKey_ >= timeline->tracks[curveTrack_].keys.size()))
            curveKey_.reset();

        Advance(*document, *timeline);
        if (recording_ && !document->playing)
            Record(*document);
        Preview(*document, *timeline);

        World* world = document->scene ? document->scene->GetWorld() : nullptr;
        applied_ = world && document->subject != INVALID_ENTITY ? SampleFields(*world, document->subject)
                                                                : std::vector<TimelineField>{};
    }
    appliedFor_ = document;

    if (BeginWindow()) {
        if (document && document != shown_)
            ImGui::SetWindowFocus();
        if (!document)
            EmptyState("Open a timeline from the Assets panel.");
        else {
            DrawTransport(*document, *timeline);
            if (!error_.empty())
                ColoredText(Editor::Palette().Error, error_.c_str());

            const bool previewing = document->subject != INVALID_ENTITY;
            auto tab = [&](const char* label, View view) {
                return ImGui::BeginTabItem(label, nullptr, showView_ == view ? ImGuiTabItemFlags_SetSelected : 0);
            };
            // The theme's tabs match the window behind them, made for dock tabs; these sit inside one.
            const auto& palette = Editor::Palette();
            ImGui::PushStyleColor(ImGuiCol_Tab, palette.WithAlpha(palette.Surface0, 0.0f));
            ImGui::PushStyleColor(ImGuiCol_TabHovered, palette.Surface1);
            ImGui::PushStyleColor(ImGuiCol_TabSelected, palette.Surface0);
            ImGui::PushStyleColor(ImGuiCol_TabDimmed, palette.WithAlpha(palette.Surface0, 0.0f));
            ImGui::PushStyleColor(ImGuiCol_TabDimmedSelected, palette.Surface0);
            ImGui::PushStyleColor(ImGuiCol_TabDimmedSelectedOverline, palette.Accent);
            const bool tabs = ImGui::BeginTabBar("TimelineViews", ImGuiTabBarFlags_DrawSelectedOverline);
            ImGui::PopStyleColor(6);
            if (tabs) {
                if (tab("Dopesheet", View::Dopesheet)) {
                    // Ctrl+wheel zooms time instead of scrolling the rows.
                    ImGui::BeginChild("Dopesheet", ImVec2(0, previewing ? -kScrollbarHeight : 0.0f), 0,
                                      ImGui::GetIO().KeyCtrl ? ImGuiWindowFlags_NoScrollWithMouse : 0);
                    if (previewing)
                        DrawDopesheet(*document, *timeline);
                    ImGui::EndChild();
                    if (previewing)
                        DrawScrollbar();
                    ImGui::EndTabItem();
                }
                if (tab("Curves", View::Curves)) {
                    ImGui::BeginChild("Curves", ImVec2(0, previewing ? -kScrollbarHeight : 0.0f), 0,
                                      ImGuiWindowFlags_NoScrollbar);
                    if (previewing)
                        DrawCurves(*document, *timeline);
                    ImGui::EndChild();
                    if (previewing && curveTrack_ >= 0)
                        DrawScrollbar();
                    ImGui::EndTabItem();
                }
                if (tab("Parameters", View::Parameters)) {
                    DrawParameters(*document, *timeline);
                    ImGui::EndTabItem();
                }
                ImGui::EndTabBar();
            }
            showView_.reset();
        }
    }
    EndWindow();

    Commit();
    shown_ = document;
}

void TimelineEditor::Record(EditorDocument& document) {
    const bool working = ImGui::IsMouseDown(ImGuiMouseButton_Left) || ImGui::IsAnyItemActive();
    if (!working && recordGesture_) {
        document.history.EndGesture();
        recordGesture_ = false;
    }

    World* world = document.scene ? document.scene->GetWorld() : nullptr;
    if (!world || document.subject == INVALID_ENTITY || applied_.empty() || !working)
        return;

    const std::vector<TimelineField> changed = ChangedFields(applied_, SampleFields(*world, document.subject));
    if (changed.empty())
        return;

    Timeline after = *document.timeline;
    const float time = after.LocalTime(document.playhead);
    for (const TimelineField& field : changed)
        after.SetKey(field.target, field.component, field.field, time, ValueText(field.value));
    GrowToContent(after);

    if (!recordGesture_ && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        document.history.BeginGesture("Record keys");
        recordGesture_ = true;
    }
    editor_.Execute(std::make_unique<TimelineEditCommand>(*document.timeline, std::move(after), "Record keys"));
}

void TimelineEditor::Advance(EditorDocument& document, const Timeline& timeline) {
    if (!document.playing)
        return;
    document.playhead += ImGui::GetIO().DeltaTime;

    // Playing in from before the loop region runs on into it, then repeats it.
    const auto [start, end] = LoopRegion(timeline);
    if (looping_ && end > start && document.playhead >= end)
        document.playhead = start + std::fmod(document.playhead - start, end - start);
    else if (timeline.Finished(document.playhead)) {
        document.playhead = timeline.duration;
        document.playing = false;
    }
}

TimelineValues TimelineEditor::PreviewParameters(const EditorDocument& document, const Timeline& timeline) const {
    TimelineValues given;
    for (const TimelineParameter& param : timeline.parameters) {
        const Value zero = Value::FromString(param.type, "");
        auto it = document.previewValues.find(param.name);
        if (it != document.previewValues.end() && it->second.SameType(zero))
            given[param.name] = it->second;
        else if (!param.fallback)
            given[param.name] = zero;
    }
    return given;
}

// Rebinding every frame is cheap and means nothing has to be invalidated on a reload or edit.
void TimelineEditor::Preview(EditorDocument& document, const Timeline& timeline) {
    error_.clear();
    World* world = document.scene ? document.scene->GetWorld() : nullptr;
    if (!world || document.subject == INVALID_ENTITY) {
        error_ = "Nothing to preview on: give the timeline a prefab=\"Prefabs/...\" and reopen it.";
        return;
    }

    std::vector<TimelineChannel> channels;
    if (!BindTimeline(*world, document.subject, timeline, PreviewParameters(document, timeline), channels, error_))
        return;
    ApplyChannels(*world, document.subject, channels, timeline.LocalTime(document.playhead));
}

float TimelineEditor::TimeAxis::Time(float x) const {
    return std::max(0.0f, start + (x - left) / width * span);
}

TimelineEditor::TimeAxis TimelineEditor::Axis(const Timeline& timeline, float left, float width) const {
    const float duration = std::max(timeline.duration, 0.01f);
    const float extent = std::max(duration, timeline.ContentEnd());
    // Zooming out may go a little past the end, so a key can be dragged further out.
    const float span = std::clamp(viewSpan_.value_or(extent), std::min(0.02f, extent), extent * 1.25f);
    const float start = std::clamp(viewStart_, 0.0f, std::max(0.0f, extent - span));
    return {left, std::max(1.0f, width), start, span, duration, extent};
}

void TimelineEditor::HandleViewInput(const TimeAxis& axis) {
    const ImGuiIO& io = ImGui::GetIO();
    const bool hovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows) && io.MousePos.x >= axis.left - 6.0f;
    float start = axis.start, span = axis.span;

    if (hovered && io.KeyCtrl && io.MouseWheel != 0.0f) {
        const float anchor = start + (io.MousePos.x - axis.left) / axis.width * span;
        span *= std::pow(0.85f, io.MouseWheel);
        start = anchor - (io.MousePos.x - axis.left) / axis.width * span;
    }
    const float scroll = io.MouseWheelH + (io.KeyShift && !io.KeyCtrl ? io.MouseWheel : 0.0f);
    if (hovered && scroll != 0.0f)
        start -= scroll * span * 0.1f;

    if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Middle))
        panning_ = true;
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Middle))
        panning_ = false;
    if (panning_)
        start -= io.MouseDelta.x / axis.width * span;

    if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && !ImGui::IsAnyItemActive() &&
        !io.WantTextInput && ImGui::IsKeyPressed(ImGuiKey_F, false)) {
        viewSpan_.reset();
        viewStart_ = 0.0f;
        return;
    }
    if (start != axis.start || span != axis.span) {
        viewStart_ = start;
        viewSpan_ = span;
    }
}

void TimelineEditor::DrawScrollbar() {
    if (!shownAxis_)
        return;
    const TimeAxis& axis = *shownAxis_;
    const auto& palette = Editor::Palette();
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const float top = ImGui::GetCursorScreenPos().y + 2.0f;
    const float total = std::max(axis.extent, axis.start + axis.span);
    const float x0 = axis.left + axis.start / total * axis.width;
    const float x1 = axis.left + (axis.start + axis.span) / total * axis.width;
    const float mouse = ImGui::GetIO().MousePos.x;

    ImGui::SetCursorScreenPos(ImVec2(axis.left, top));
    ImGui::InvisibleButton("##timeScroll", ImVec2(axis.width, kScrollbarThickness));
    // Grabbing off the thumb centres it on the mouse, then drags from there.
    if (ImGui::IsItemActivated())
        scrollGrab_ = mouse >= x0 && mouse <= x1 ? mouse - x0 : (x1 - x0) * 0.5f;
    if (ImGui::IsItemActive()) {
        viewStart_ = (mouse - scrollGrab_ - axis.left) / axis.width * total;
        viewSpan_ = axis.span;
    }

    const bool hot = ImGui::IsItemHovered() || ImGui::IsItemActive();
    const float rounding = kScrollbarThickness * 0.5f;
    draw->AddRectFilled(ImVec2(axis.left, top), ImVec2(axis.left + axis.width, top + kScrollbarThickness),
                        palette.ToU32(palette.Mantle), rounding);
    draw->AddRectFilled(ImVec2(x0, top), ImVec2(std::max(x1, x0 + kScrollbarThickness), top + kScrollbarThickness),
                        palette.ToU32(hot ? palette.Surface2 : palette.Surface1), rounding);
}

void TimelineEditor::DrawTransport(EditorDocument& document, const Timeline& timeline) {
    if (IconButton(document.playing ? ICON_FA_PAUSE : ICON_FA_PLAY, document.playing ? "Pause" : "Play")) {
        if (!document.playing && timeline.Finished(document.playhead))
            document.playhead = 0.0f;
        document.playing = !document.playing;
    }

    ImGui::SameLine();
    if (IconButton(ICON_FA_BACKWARD_STEP, "Back to the start"))
        document.playhead = 0.0f;

    ImGui::SameLine();
    if (ToggleIconButton(ICON_FA_REPEAT, looping_, "Loop the preview"))
        looping_ = !looping_;

    ImGui::SameLine();
    const char* recordTip = recording_ ? "Recording: changes to the preview become keys at the playhead"
                                       : "Record: changes to the preview become keys at the playhead";
    if (recording_)
        ImGui::PushStyleColor(ImGuiCol_Text, Editor::Palette().Error);
    const bool toggled = ToggleIconButton(ICON_FA_CIRCLE, recording_, recordTip);
    if (recording_)
        ImGui::PopStyleColor();
    if (toggled) {
        recording_ = !recording_;
        document.playing = false;
    }

    ImGui::SameLine();
    // Replaced in place, so this frame's `timeline` reference stays valid.
    const char* revertTip = document.history.IsDirty() ? "Revert to the file: drops your unsaved changes" : "Reload the file";
    if (IconButton(ICON_FA_ROTATE_RIGHT, revertTip)) {
        if (const Timeline* file = services_.Get<Services::IAssetService>().ReloadAssetNow<Timeline>(
                Path::FromFullPath(document.fullPath))) {
            *document.timeline = *file;
            document.history.MarkSaved();
        }
    }

    ImGui::SameLine();
    ImGui::AlignTextToFramePadding();
    char readout[48];
    snprintf(readout, sizeof(readout), "%.2f / %.2fs", timeline.LocalTime(document.playhead), timeline.duration);
    ColoredText(Editor::Palette().TextMuted, readout);
    ItemTooltip("Ctrl+wheel zooms, Shift+wheel or middle-drag scrolls, F frames the whole timeline");
}

void TimelineEditor::DrawDopesheet(EditorDocument& document, const Timeline& timeline) {
    World& world = *document.scene->GetWorld();
    const std::string rootName = world.GetEntityName(document.subject);
    const auto& palette = Editor::Palette();
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const float width = ImGui::GetContentRegionAvail().x;
    const float trackLeft = origin.x + kLabelWidth;
    const float trackWidth = std::max(1.0f, width - kLabelWidth - 12.0f);
    HandleViewInput(Axis(timeline, trackLeft, trackWidth));
    const TimeAxis axis = Axis(timeline, trackLeft, trackWidth);
    shownAxis_ = axis;
    auto xOf = [&](float time) { return axis.X(time); };
    auto timeOf = [&](float x) { return axis.Time(x); };

    struct Row {
        std::string target;
        int track = -1;  // group header
    };

    std::vector<std::string> targets;
    for (const auto& track : timeline.tracks) {
        if (std::find(targets.begin(), targets.end(), track.target) == targets.end())
            targets.push_back(track.target);
    }
    std::vector<Row> rows;
    for (const std::string& target : targets) {
        rows.push_back({target, -1});
        if (collapsed_.count(target))
            continue;
        for (size_t i = 0; i < timeline.tracks.size(); ++i) {
            if (timeline.tracks[i].target == target)
                rows.push_back({target, (int)i});
        }
    }

    // The ruler and events row stay put while the rows scroll under them.
    const float stickyTop = origin.y + ImGui::GetScrollY();
    const float visibleBottom = stickyTop + ImGui::GetWindowHeight();
    const float eventTop = stickyTop + kRulerHeight;
    const float rowsTop = origin.y + kRulerHeight + kRowHeight;
    const float height = kRulerHeight + (rows.size() + 1) * kRowHeight;

    ImGui::SetCursorScreenPos(ImVec2(origin.x, stickyTop));
    if (ImGui::SmallButton(ICON_FA_PLUS "  Track"))
        ImGui::OpenPopup("AddTrack");
    ItemTooltip("Add a track for a field of the subject or its children");
    if (ImGui::BeginPopup("AddTrack")) {
        DrawAddTrackMenu(document, timeline);
        ImGui::EndPopup();
    }

    // Channels: 0 the rows, 1 the sticky header over them, 2 what spans everything (loop region, event
    // lines, playhead) over both.
    draw->ChannelsSplit(3);
    draw->ChannelsSetCurrent(1);
    draw->AddRectFilled(ImVec2(origin.x, stickyTop), ImVec2(trackLeft + trackWidth + 12.0f, eventTop + kRowHeight),
                        palette.ToU32(palette.Base));
    draw->ChannelsSetCurrent(2);
    DrawLoopRegion(timeline, axis, stickyTop, visibleBottom);
    draw->ChannelsSetCurrent(1);
    ImGui::SetCursorScreenPos(ImVec2(trackLeft, stickyTop));
    ImGui::InvisibleButton("##ruler", ImVec2(trackWidth, kRulerHeight));
    if (ImGui::IsItemActive()) {
        document.playing = false;
        document.playhead = std::min(timeOf(ImGui::GetIO().MousePos.x), timeline.duration);
    }
    // Keeps clicks on the events row from reaching the rows scrolled under it.
    ImGui::SetCursorScreenPos(ImVec2(origin.x, eventTop));
    ImGui::InvisibleButton("##eventsRow", ImVec2(trackLeft + trackWidth + 12.0f - origin.x, kRowHeight));
    DrawRuler(draw, axis, stickyTop, visibleBottom);
    draw->ChannelsSetCurrent(0);

    const ImU32 muted = palette.ToU32(palette.TextMuted);
    const ImU32 text = palette.ToU32(palette.Text);
    const ImU32 editing = palette.ToU32(palette.Accent);
    for (size_t r = 0; r < rows.size(); ++r) {
        const Row& row = rows[r];
        const float top = rowsTop + r * kRowHeight;
        ImGui::PushID((int)r);

        if (row.track < 0) {
            draw->AddRectFilled(ImVec2(origin.x, top), ImVec2(trackLeft + trackWidth, top + kRowHeight),
                                palette.ToU32(palette.WithAlpha(palette.Surface0, 0.6f)));
            ImGui::SetCursorScreenPos(ImVec2(origin.x, top));
            if (ImGui::InvisibleButton("##group", ImVec2(kLabelWidth - 4.0f, kRowHeight))) {
                if (!collapsed_.erase(row.target))
                    collapsed_.insert(row.target);
            }

            const char* arrow = collapsed_.count(row.target) ? ICON_FA_CARET_RIGHT : ICON_FA_CARET_DOWN;
            draw->AddText(ImVec2(origin.x + 4.0f, top + 3.0f), muted, arrow);
            draw->AddText(ImVec2(origin.x + 18.0f, top + 3.0f), text, (row.target == "." ? rootName : row.target).c_str());
        } else {
            const TimelineTrack& track = timeline.tracks[row.track];
            ImGui::SetCursorScreenPos(ImVec2(origin.x, top));
            ImGui::InvisibleButton("##track", ImVec2(kLabelWidth - 4.0f, kRowHeight));
            if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                curveTrack_ = row.track;
                curveKey_.reset();
                showView_ = View::Curves;
            }
            ItemTooltip("Double-click to edit its keys in the curve view");
            if (ImGui::BeginPopupContextItem("##trackMenu")) {
                if (ImGui::MenuItem(ICON_FA_TRASH "  Delete track")) {
                    Timeline& edit = Edit(timeline, "Delete track");
                    edit.tracks.erase(edit.tracks.begin() + row.track);
                    if (curveTrack_ == row.track)
                        curveTrack_ = -1;
                    else if (curveTrack_ > row.track)
                        --curveTrack_;
                    curveKey_.reset();
                }
                ImGui::EndPopup();
            }

            draw->PushClipRect(ImVec2(origin.x, top), ImVec2(trackLeft - 4.0f, top + kRowHeight), true);
            draw->AddText(ImVec2(origin.x + 18.0f, top + 3.0f), row.track == curveTrack_ ? editing : text,
                          (track.component + "." + track.field).c_str());
            draw->PopClipRect();
        }

        ImGui::PopID();
    }

    draw->ChannelsSetCurrent(1);
    draw->AddText(ImVec2(origin.x + 4.0f, eventTop + 3.0f), muted, "Events");
    draw->ChannelsSetCurrent(0);

    ImGui::SetCursorScreenPos(ImVec2(trackLeft - 6.0f, rowsTop));
    ImGui::InvisibleButton("##keys", ImVec2(trackWidth + 12.0f, std::max(kRowHeight, rows.size() * kRowHeight)));
    const bool keysHovered = ImGui::IsItemHovered();
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    auto keyAt = [&](ImVec2 at) -> std::optional<TimelineKeyRef> {
        const int r = (int)std::floor((at.y - rowsTop) / kRowHeight);
        if (r < 0 || r >= (int)rows.size() || rows[r].track < 0)
            return std::nullopt;
        const auto& keys = timeline.tracks[rows[r].track].keys;
        for (size_t k = 0; k < keys.size(); ++k) {
            if (std::abs(at.x - xOf(keys[k].time)) <= 6.0f)
                return TimelineKeyRef{(size_t)rows[r].track, k};
        }
        return std::nullopt;
    };

    // Clicking a key jumps to it; anywhere else scrubs. Double-clicking a track opens its curve.
    if (ImGui::IsItemActivated()) {
        document.playing = false;
        const int r = (int)std::floor((mouse.y - rowsTop) / kRowHeight);
        if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && r >= 0 && r < (int)rows.size() && rows[r].track >= 0) {
            curveTrack_ = rows[r].track;
            curveKey_.reset();
            if (std::optional<TimelineKeyRef> hit = keyAt(mouse))
                curveKey_ = hit->key;
            showView_ = View::Curves;
        }
        if (std::optional<TimelineKeyRef> hit = keyAt(mouse))
            document.playhead = timeline.tracks[hit->track].keys[hit->key].time;
        else
            scrubbing_ = true;
    }
    if (ImGui::IsItemActive() && scrubbing_)
        document.playhead = std::min(timeOf(mouse.x), timeline.duration);
    if (ImGui::IsItemDeactivated())
        scrubbing_ = false;

    const ImU32 keyColor = palette.ToU32(palette.AssetAnimation);
    const ImU32 keyHover = palette.ToU32(palette.AccentHover);
    const ImU32 span = palette.ToU32(palette.WithAlpha(palette.AssetAnimation, 0.5f));
    const std::optional<TimelineKeyRef> hovered = keysHovered ? keyAt(mouse) : std::nullopt;

    PushAxisClip(draw, axis, stickyTop, visibleBottom);
    for (size_t r = 0; r < rows.size(); ++r) {
        if (rows[r].track < 0)
            continue;
        const size_t t = rows[r].track;
        const auto& keys = timeline.tracks[t].keys;
        const float mid = rowsTop + r * kRowHeight + kRowHeight * 0.5f;
        for (size_t k = 0; k < keys.size(); ++k) {
            const float x = xOf(keys[k].time), rad = 5.0f;
            if (k + 1 < keys.size())
                draw->AddLine(ImVec2(x, mid), ImVec2(xOf(keys[k + 1].time), mid), span, 2.0f);
            const ImU32 fill = hovered == TimelineKeyRef{t, k} ? keyHover : keyColor;
            draw->AddQuadFilled(ImVec2(x, mid - rad), ImVec2(x + rad, mid), ImVec2(x, mid + rad), ImVec2(x - rad, mid), fill);
        }
    }

    if (hovered) {
        const TimelineKey& key = timeline.tracks[hovered->track].keys[hovered->key];
        ImGui::SetTooltip("%.3fs  %s  (%s)", key.time, key.value.c_str(), EaseName(key.ease));
    }

    const ImU32 eventColor = palette.ToU32(palette.Warning);
    const ImU32 eventLine = palette.ToU32(palette.WithAlpha(palette.Warning, 0.5f));
    for (const TimelineEvent& event : timeline.events) {
        const float x = xOf(event.time);
        draw->ChannelsSetCurrent(1);
        draw->AddTriangleFilled(ImVec2(x, eventTop + 3.0f), ImVec2(x + 8.0f, eventTop + 7.0f), ImVec2(x, eventTop + 11.0f),
                                eventColor);
        draw->AddText(ImVec2(x + 10.0f, eventTop + 3.0f), eventColor, event.name.c_str());
        draw->ChannelsSetCurrent(2);
        draw->AddLine(ImVec2(x, eventTop + 3.0f), ImVec2(x, visibleBottom), eventLine);
    }
    draw->ChannelsSetCurrent(0);
    draw->PopClipRect();

    draw->ChannelsSetCurrent(2);
    DrawPlayhead(draw, axis, timeline.LocalTime(document.playhead), stickyTop, visibleBottom);
    draw->ChannelsMerge();

    ImGui::SetCursorScreenPos(ImVec2(origin.x, origin.y + height));
    ImGui::Dummy(ImVec2(0.0f, 0.0f));
}

std::pair<float, float> TimelineEditor::LoopRegion(const Timeline& timeline) const {
    if (!loopRegion_)
        return {0.0f, timeline.duration};
    const float end = std::min(loopRegion_->second, timeline.duration);
    return {std::min(loopRegion_->first, end), end};
}

// Submitted before the ruler and graph so its handles take the click instead of scrubbing. Edited like
// keys: double-click the ruler to add it, drag a flag or the bar between them, right-click to remove it.
void TimelineEditor::DrawLoopRegion(const Timeline& timeline, const TimeAxis& axis, float top, float bottom) {
    const auto& palette = Editor::Palette();
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const float duration = axis.duration;
    auto xOf = [&](float time) { return axis.X(time); };
    auto timeOf = [&](float x) { return axis.Time(x); };
    const ImVec2 mouse = ImGui::GetIO().MousePos;

    if (!loopRegion_) {
        const bool onRuler = mouse.x >= axis.left && mouse.x <= axis.left + axis.width && mouse.y >= top &&
                             mouse.y <= top + kRulerHeight;
        if (onRuler && ImGui::IsWindowHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
            const float length = std::min(duration, axis.span) * 0.25f;
            const float start = std::clamp(timeOf(mouse.x) - length * 0.5f, 0.0f, duration - length);
            loopRegion_ = std::pair{start, start + length};
        }
        return;
    }

    const auto [start, end] = LoopRegion(timeline);
    const float minLength = std::min(0.05f, duration);
    bool remove = false;
    auto grab = [&](const char* id, float x0, float x1, float height) {
        ImGui::SetCursorScreenPos(ImVec2(x0, top));
        ImGui::InvisibleButton(id, ImVec2(std::max(1.0f, x1 - x0), height));
        if (ImGui::IsItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Right))
            remove = true;
        return ImGui::IsItemHovered() || ImGui::IsItemActive();
    };

    const bool startHot = grab("##loopStart", xOf(start) - 2.0f, xOf(start) + 8.0f, kRulerHeight);
    if (ImGui::IsItemActive())
        loopRegion_ = std::pair{std::min(timeOf(mouse.x), end - minLength), end};
    const bool endHot = grab("##loopEnd", xOf(end) - 8.0f, xOf(end) + 2.0f, kRulerHeight);
    if (ImGui::IsItemActive())
        loopRegion_ = std::pair{start, std::max(timeOf(mouse.x), start + minLength)};
    // Only the bar along the top, so the rest of the ruler still scrubs.
    const bool bodyHot = grab("##loopBody", xOf(start) + 8.0f, xOf(end) - 8.0f, 10.0f);
    if (ImGui::IsItemActivated())
        loopGrab_ = timeOf(mouse.x) - start;
    if (ImGui::IsItemActive()) {
        const float moved = std::clamp(timeOf(mouse.x) - loopGrab_, 0.0f, duration - (end - start));
        loopRegion_ = std::pair{moved, moved + (end - start)};
    }
    if (remove) {
        loopRegion_.reset();
        return;
    }
    if (startHot || endHot)
        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);

    // Dimmed while loop playback is off, since it doesn't apply then.
    PushAxisClip(draw, axis, top, bottom);
    const ImVec4 tint = looping_ ? palette.Accent : palette.TextMuted;
    const auto [shownStart, shownEnd] = LoopRegion(timeline);
    const float x0 = xOf(shownStart), x1 = xOf(shownEnd);
    draw->AddRectFilled(ImVec2(x0, top + kRulerHeight), ImVec2(x1, bottom), palette.ToU32(palette.WithAlpha(tint, 0.12f)));
    draw->AddRectFilled(ImVec2(x0, top + 2.0f), ImVec2(x1, top + 8.0f),
                        palette.ToU32(palette.WithAlpha(tint, bodyHot ? 0.6f : 0.35f)));
    const ImU32 color = palette.ToU32(tint);
    draw->AddLine(ImVec2(x0, top), ImVec2(x0, bottom), color, startHot ? 2.0f : 1.0f);
    draw->AddLine(ImVec2(x1, top), ImVec2(x1, bottom), color, endHot ? 2.0f : 1.0f);
    draw->AddTriangleFilled(ImVec2(x0, top), ImVec2(x0 + 8.0f, top + 5.0f), ImVec2(x0, top + 10.0f), color);
    draw->AddTriangleFilled(ImVec2(x1, top), ImVec2(x1 - 8.0f, top + 5.0f), ImVec2(x1, top + 10.0f), color);
    draw->PopClipRect();
}

void TimelineEditor::DrawAddTrackMenu(EditorDocument& document, const Timeline& timeline) {
    const std::string rootName = document.scene->GetWorld()->GetEntityName(document.subject);
    const std::vector<TimelineField> fields = SampleFields(*document.scene->GetWorld(), document.subject);

    std::vector<std::string> targets;
    for (const auto& f : fields) {
        if (std::find(targets.begin(), targets.end(), f.target) == targets.end())
            targets.push_back(f.target);
    }

    for (const std::string& t : targets) {
        if (!ImGui::BeginMenu((t == "." ? rootName : t).c_str()))
            continue;
        for (const auto& f : fields) {
            const bool tracked = std::any_of(timeline.tracks.begin(), timeline.tracks.end(), [&](const TimelineTrack& track) {
                return track.target == f.target && track.component == f.component && track.field == f.field;
            });
            if (f.target != t || tracked || !ImGui::MenuItem((f.component + "." + f.field).c_str()))
                continue;
            const float time = timeline.LocalTime(document.playhead);
            Edit(timeline, "Add track").SetKey(f.target, f.component, f.field, time, ValueText(f.value));
        }
        ImGui::EndMenu();
    }
}

// Laid out like the dopesheet, so the two rulers line up: a side column, then the graph.
void TimelineEditor::DrawCurves(EditorDocument& document, const Timeline& timeline) {
    const ImVec2 origin = ImGui::GetCursorScreenPos();

    ImGui::BeginChild("CurveSide", ImVec2(kLabelWidth - 8.0f, 0));
    ImGui::SetNextItemWidth(-FLT_MIN);
    const std::string current = curveTrack_ >= 0 ? TrackName(document, timeline.tracks[curveTrack_]) : "Pick a track";
    if (ImGui::BeginCombo("##curveTrack", current.c_str())) {
        for (size_t i = 0; i < timeline.tracks.size(); ++i) {
            ImGui::PushID((int)i);
            if (ImGui::Selectable(TrackName(document, timeline.tracks[i]).c_str(), (int)i == curveTrack_)) {
                curveTrack_ = (int)i;
                curveKey_.reset();
            }
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    if (curveTrack_ >= 0) {
        ImGui::Spacing();
        DrawCurveKey(document, timeline);
    }
    ImGui::EndChild();

    ImGui::SetCursorScreenPos(origin);
    if (curveTrack_ >= 0)
        DrawCurveGraph(document, timeline);
    else {
        ImGui::SetCursorScreenPos(ImVec2(origin.x + kLabelWidth, origin.y + kRulerHeight));
        ColoredText(Editor::Palette().TextMuted, "Pick a track, or double-click one in the dopesheet.");
    }
}

void TimelineEditor::DrawCurveKey(EditorDocument& document, const Timeline& timeline) {
    if (!curveKey_) {
        ImGui::PushTextWrapPos(0.0f);
        ColoredText(Editor::Palette().TextMuted,
                    "Click a key to edit it. Double-click the curve to add one, double-click a key to flatten it, "
                    "right-click a key to remove it.");
        ImGui::PopTextWrapPos();
        return;
    }

    const TimelineKeyRef ref{(size_t)curveTrack_, *curveKey_};
    const TimelineTrack& track = timeline.tracks[ref.track];
    const TimelineKey& key = track.keys[ref.key];
    auto label = [](const char* text) {
        ImGui::AlignTextToFramePadding();
        ColoredText(Editor::Palette().TextMuted, text);
        ImGui::SameLine(48.0f);
        ImGui::SetNextItemWidth(-FLT_MIN);
    };

    float time = key.time;
    label("Time");
    if (ImGui::DragFloat("##time", &time, 0.01f, 0.0f, FLT_MAX, "%.3fs")) {
        const std::vector<TimelineKeyRef> moved = Edit(timeline, "Move key").MoveKeys({ref}, time - key.time);
        if (!moved.empty())
            curveKey_ = moved.front().key;
    }
    GestureForLastItem(document, "Move key");

    TimelineValues types;
    for (const auto& param : timeline.parameters)
        types[param.name] = Value::FromString(param.type, "");
    const std::string type = TrackValueType(track, types);
    const bool bound = IsBound(key);

    label("From");
    if (ImGui::BeginCombo("##bind", bound ? key.value.c_str() : "Value")) {
        if (ImGui::Selectable("Value", !bound) && bound)
            Edit(timeline, "Set key").tracks[ref.track].keys[ref.key].value = ValueText(Value::FromString(type, ""));
        for (const auto& param : timeline.parameters) {
            if (param.type != type)
                continue;
            const std::string name = "$" + param.name;
            if (ImGui::Selectable(name.c_str(), key.value == name))
                Edit(timeline, "Bind key").tracks[ref.track].keys[ref.key].value = name;
        }
        ImGui::EndCombo();
    }
    ItemTooltip("A value, or a parameter the script passes when it plays the timeline");

    if (!bound && !type.empty()) {
        Value value = Value::FromString(type, key.value);
        label("Value");
        if (InspectValue("##value", value, type == "vec4"))
            Edit(timeline, "Set key").tracks[ref.track].keys[ref.key].value = ValueText(value);
        GestureForLastItem(document, "Set key");
    }

    label("Ease");
    if (ImGui::BeginCombo("##ease", EaseName(key.ease))) {
        for (Ease ease : {Ease::Linear, Ease::Step, Ease::Smooth, Ease::In, Ease::Out, Ease::InOut}) {
            if (ImGui::Selectable(EaseName(ease), ease == key.ease))
                Edit(timeline, "Set ease").tracks[ref.track].keys[ref.key].ease = ease;
        }
        ImGui::EndCombo();
    }
    ItemTooltip("How the value moves from this key to the next");
}

void TimelineEditor::DrawCurveGraph(EditorDocument& document, const Timeline& timeline) {
    const TimelineTrack& track = timeline.tracks[curveTrack_];
    const auto& palette = Editor::Palette();
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const ImVec2 avail = ImGui::GetContentRegionAvail();
    const float left = origin.x + kLabelWidth;

    // The curve as the preview plays it, parameters included.
    TimelineValues parameters;
    std::string error;
    std::vector<SampledKey> keys;
    std::string type;
    if (timeline.ResolveParameters(PreviewParameters(document, timeline), parameters, error)) {
        type = TrackValueType(track, parameters);
        for (const TimelineKey& key : track.keys) {
            std::optional<Value> value = ResolveKeyValue(key.value, type, parameters, error);
            if (!value)
                break;
            keys.push_back({key.time, *value, key.ease});
        }
    }
    if (keys.size() != track.keys.size()) {
        ImGui::SetCursorScreenPos(ImVec2(left, origin.y + kRulerHeight));
        ColoredText(palette.Error, error.c_str());
        return;
    }

    ImDrawList* draw = ImGui::GetWindowDrawList();
    const float top = origin.y + kRulerHeight;
    const float width = std::max(1.0f, avail.x - kLabelWidth - 12.0f);
    const float height = std::max(1.0f, avail.y - kRulerHeight - 8.0f);
    const float bottom = top + height;
    HandleViewInput(Axis(timeline, left, width));
    const TimeAxis axis = Axis(timeline, left, width);
    shownAxis_ = axis;
    auto xOf = [&](float time) { return axis.X(time); };
    auto timeOf = [&](float x) { return axis.Time(x); };

    const int count = std::max(2, (int)(width / 2.0f));
    std::vector<std::vector<float>> samples;
    float lo = FLT_MAX, hi = -FLT_MAX;
    if (!keys.empty()) {
        for (int i = 0; i < count; ++i) {
            samples.push_back(Components(SampleKeys(keys, axis.start + (float)i / (count - 1) * axis.span)));
            for (float v : samples.back())
                lo = std::min(lo, v), hi = std::max(hi, v);
        }
        for (const SampledKey& key : keys) {
            for (float v : Components(key.value))
                lo = std::min(lo, v), hi = std::max(hi, v);
        }
    }
    if (lo > hi)
        lo = 0.0f, hi = 1.0f;
    if (hi - lo < 0.0001f)
        lo -= 1.0f, hi += 1.0f;
    const float pad = (hi - lo) * 0.1f;
    const auto [rangeLo, rangeHi] = dragRange_ ? *dragRange_ : std::pair{lo - pad, hi + pad};
    auto yOf = [&](float v) { return bottom - (v - rangeLo) / (rangeHi - rangeLo) * height; };
    auto valueOf = [&](float y) { return rangeLo + (bottom - y) / height * (rangeHi - rangeLo); };

    draw->ChannelsSplit(2);
    draw->AddRectFilled(ImVec2(left, top), ImVec2(left + width, bottom), palette.ToU32(palette.Mantle));
    DrawRuler(draw, axis, origin.y, bottom);
    const ImU32 muted = palette.ToU32(palette.TextMuted);
    const ImU32 faint = palette.ToU32(palette.Border);
    for (int i = 0; i <= 4; ++i) {
        const float v = rangeLo + (rangeHi - rangeLo) * i / 4.0f;
        char label[16];
        snprintf(label, sizeof(label), "%.2f", v);
        draw->AddLine(ImVec2(left, yOf(v)), ImVec2(left + width, yOf(v)), faint);
        draw->AddText(ImVec2(left + 4.0f, yOf(v) - (i == 4 ? -2.0f : 15.0f)), muted, label);
    }

    const size_t components = samples.empty() ? 0 : samples.front().size();
    auto curveColor = [&](size_t c) {
        if (components == 1)
            return palette.ToU32(palette.AssetAnimation);
        const ImVec4 colors[] = {palette.AxisX, palette.AxisY, palette.Accent, palette.TextMuted};
        return palette.ToU32(colors[std::min<size_t>(c, 3)]);
    };
    draw->PushClipRect(ImVec2(left, top), ImVec2(left + width, bottom), true);
    for (size_t c = 0; c < components; ++c) {
        std::vector<ImVec2> points;
        for (int i = 0; i < count; ++i)
            points.push_back(ImVec2(left + (float)i / (count - 1) * width, yOf(samples[i][c])));
        draw->AddPolyline(points.data(), (int)points.size(), curveColor(c), 0, 1.5f);
    }
    draw->PopClipRect();

    struct Hit {
        size_t key, component;
    };
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    auto keyAt = [&](ImVec2 at) -> std::optional<Hit> {
        for (size_t k = 0; k < keys.size(); ++k) {
            const std::vector<float> values = Components(keys[k].value);
            for (size_t c = 0; c < values.size(); ++c) {
                if (std::abs(at.x - xOf(keys[k].time)) <= 6.0f && std::abs(at.y - yOf(values[c])) <= 6.0f)
                    return Hit{k, c};
            }
        }
        return std::nullopt;
    };
    auto onCurve = [&](ImVec2 at) {
        if (keys.empty() || at.y < top)
            return false;
        for (float v : Components(SampleKeys(keys, timeOf(at.x)))) {
            if (std::abs(at.y - yOf(v)) <= 6.0f)
                return true;
        }
        return false;
    };

    draw->ChannelsSetCurrent(1);
    DrawLoopRegion(timeline, axis, origin.y, bottom);
    draw->ChannelsSetCurrent(0);
    ImGui::SetCursorScreenPos(ImVec2(left - 6.0f, origin.y));
    ImGui::InvisibleButton("##graph", ImVec2(width + 12.0f, std::max(1.0f, avail.y)));
    const bool hovering = ImGui::IsItemHovered();
    const std::optional<Hit> hovered = hovering && !draggingKey_ ? keyAt(mouse) : std::nullopt;

    // Clicks on the curve leave the playhead alone, so double-clicking it to add a key doesn't scrub.
    if (ImGui::IsItemActivated()) {
        const bool doubled = ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
        if (std::optional<Hit> hit = keyAt(mouse)) {
            curveKey_ = hit->key;
            if (doubled && hit->key > 0) {
                auto& edited = Edit(timeline, "Flatten key").tracks[curveTrack_].keys;
                edited[hit->key].value = edited[hit->key - 1].value;
            } else if (!doubled) {
                draggingKey_ = true;
                dragKey_ = hit->key;
                dragComponent_ = hit->component;
                dragStart_ = mouse;
                dragOrigin_ = timeline;
                dragRange_ = std::pair{rangeLo, rangeHi};
                document.history.BeginGesture("Move key");
            }
        } else if (onCurve(mouse)) {
            if (doubled) {
                const float time = timeOf(mouse.x);
                Value value = SampleKeys(keys, time);
                if (Components(value).size() == 1)
                    value = WithComponent(value, 0, valueOf(mouse.y));
                Timeline& edit = Edit(timeline, "Add key");
                edit.SetKey(track.target, track.component, track.field, time, ValueText(value));
                const auto& added = edit.tracks[curveTrack_].keys;
                curveKey_ = std::lower_bound(added.begin(), added.end(), time,
                                             [](const TimelineKey& key, float t) { return key.time < t; }) -
                            added.begin();
            }
        } else {
            document.playing = false;
            curveKey_.reset();
            scrubbing_ = true;
        }
    }

    if (ImGui::IsItemActive()) {
        if (scrubbing_)
            document.playhead = std::min(timeOf(mouse.x), timeline.duration);
        else if (draggingKey_ && std::abs(mouse.x - dragStart_.x) + std::abs(mouse.y - dragStart_.y) > 2.0f) {
            Timeline& edit = Edit(dragOrigin_, "Move key");
            TimelineKey& key = edit.tracks[curveTrack_].keys[dragKey_];
            if (!IsBound(key) && type != "bool") {
                const Value value = Value::FromString(type, key.value);
                const float moved = Components(value)[dragComponent_] + valueOf(mouse.y) - valueOf(dragStart_.y);
                key.value = ValueText(WithComponent(value, dragComponent_, moved));
            }
            const float delta = (mouse.x - dragStart_.x) / width * axis.span;
            const std::vector<TimelineKeyRef> moved = edit.MoveKeys({{(size_t)curveTrack_, dragKey_}}, delta);
            if (!moved.empty())
                curveKey_ = moved.front().key;
        }
    }

    if (ImGui::IsItemDeactivated()) {
        if (draggingKey_)
            document.history.EndGesture();
        draggingKey_ = scrubbing_ = false;
        dragRange_.reset();
    }

    if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
        Edit(timeline, "Delete key").RemoveKeys({{(size_t)curveTrack_, hovered->key}});
        curveKey_.reset();
    }

    // Keys bound to a parameter are hollow: their value comes from the parameter, so they only move in time.
    PushAxisClip(draw, axis, top, bottom);
    for (size_t k = 0; k < keys.size(); ++k) {
        const std::vector<float> values = Components(keys[k].value);
        const bool selected = curveKey_ == k;
        for (size_t c = 0; c < values.size(); ++c) {
            const ImVec2 at(xOf(keys[k].time), yOf(values[c]));
            const ImU32 color = selected                       ? palette.ToU32(palette.Text)
                                : hovered && hovered->key == k ? palette.ToU32(palette.AccentHover)
                                                               : curveColor(c);
            if (IsBound(track.keys[k]))
                draw->AddCircle(at, 4.5f, color, 0, 2.0f);
            else
                draw->AddCircleFilled(at, selected ? 5.5f : 4.5f, color);
        }
    }

    if (hovered) {
        const TimelineKey& key = track.keys[hovered->key];
        ImGui::SetTooltip("%.3fs  %s  (%s)", key.time, key.value.c_str(), EaseName(key.ease));
    }

    draw->ChannelsSetCurrent(1);
    const ImU32 eventColor = palette.ToU32(palette.Warning);
    const ImU32 eventLine = palette.ToU32(palette.WithAlpha(palette.Warning, 0.5f));
    for (const TimelineEvent& event : timeline.events) {
        const float x = xOf(event.time);
        draw->AddLine(ImVec2(x, top), ImVec2(x, bottom), eventLine);
        draw->AddTriangleFilled(ImVec2(x, top), ImVec2(x + 8.0f, top + 4.0f), ImVec2(x, top + 8.0f), eventColor);
        draw->AddText(ImVec2(x + 10.0f, top), eventColor, event.name.c_str());
    }
    draw->PopClipRect();
    DrawPlayhead(draw, axis, timeline.LocalTime(document.playhead), origin.y, bottom);
    draw->ChannelsMerge();
}

void TimelineEditor::DrawParameters(EditorDocument& document, const Timeline& timeline) {
    if (ImGui::SmallButton(ICON_FA_PLUS "  Parameter")) {
        std::string name = "Param";
        for (int n = 2; std::any_of(timeline.parameters.begin(), timeline.parameters.end(),
                                    [&](const TimelineParameter& p) { return p.name == name; });
             ++n)
            name = "Param" + std::to_string(n);
        Edit(timeline, "Add parameter").parameters.push_back({name, "float", std::nullopt});
    }
    ItemTooltip("Keys bound to a parameter take their value from the script that plays the timeline");

    if (timeline.parameters.empty()) {
        EmptyState("No parameters.");
        return;
    }

    const ImGuiTableFlags flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_PadOuterX;
    if (!ImGui::BeginTable("Parameters", 5, flags))
        return;
    ImGui::TableSetupColumn("Name");
    ImGui::TableSetupColumn("Type", ImGuiTableColumnFlags_WidthFixed, 80.0f);
    ImGui::TableSetupColumn("Default");
    ImGui::TableSetupColumn("Preview");
    ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFrameHeight());
    ImGui::TableHeadersRow();

    for (size_t i = 0; i < timeline.parameters.size(); ++i) {
        const TimelineParameter& param = timeline.parameters[i];
        ImGui::PushID((int)i);
        ImGui::TableNextRow();

        // Renaming carries the keys bound to it along.
        ImGui::TableNextColumn();
        char name[64];
        snprintf(name, sizeof(name), "%s", param.name.c_str());
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::InputText("##name", name, sizeof(name), ImGuiInputTextFlags_CharsNoBlank)) {
            const bool taken = std::any_of(timeline.parameters.begin(), timeline.parameters.end(),
                                           [&](const TimelineParameter& p) { return p.name == name; });
            if (name[0] && !taken) {
                Timeline& edit = Edit(timeline, "Rename parameter");
                for (auto& track : edit.tracks) {
                    for (auto& key : track.keys) {
                        if (key.value == "$" + param.name)
                            key.value = "$" + std::string(name);
                    }
                }
                if (auto node = document.previewValues.extract(param.name)) {
                    node.key() = name;
                    document.previewValues.insert(std::move(node));
                }
                edit.parameters[i].name = name;
            }
        }
        GestureForLastItem(document, "Rename parameter");

        ImGui::TableNextColumn();
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::BeginCombo("##type", param.type.c_str())) {
            for (const char* type : kParameterTypes) {
                if (!ImGui::Selectable(type, param.type == type) || param.type == type)
                    continue;
                TimelineParameter& edit = Edit(timeline, "Set parameter type").parameters[i];
                edit.type = type;
                if (edit.fallback)
                    edit.fallback = ValueText(Value::FromString(type, ""));
                document.previewValues.erase(param.name);
            }
            ImGui::EndCombo();
        }

        ImGui::TableNextColumn();
        bool hasDefault = param.fallback.has_value();
        if (ImGui::Checkbox("##hasDefault", &hasDefault)) {
            Edit(timeline, "Set parameter default").parameters[i].fallback =
                hasDefault ? std::optional(ValueText(Value::FromString(param.type, ""))) : std::nullopt;
        }
        ItemTooltip("Without a default, the script must pass it");
        ImGui::SameLine();
        if (param.fallback) {
            Value value = Value::FromString(param.type, *param.fallback);
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (InspectValue("##default", value))
                Edit(timeline, "Set parameter default").parameters[i].fallback = ValueText(value);
            GestureForLastItem(document, "Set parameter default");
        } else {
            ImGui::AlignTextToFramePadding();
            ColoredText(Editor::Palette().TextMuted, "required");
        }

        ImGui::TableNextColumn();
        auto it = document.previewValues.find(param.name);
        Value preview = it != document.previewValues.end() ? it->second
                        : param.fallback                   ? Value::FromString(param.type, *param.fallback)
                                                           : Value::FromString(param.type, "");
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (InspectValue("##preview", preview))
            document.previewValues[param.name] = preview;
        ItemTooltip("What the preview plays it as");

        ImGui::TableNextColumn();
        if (IconButton(ICON_FA_TRASH, "Delete parameter")) {
            Timeline& edit = Edit(timeline, "Delete parameter");
            edit.parameters.erase(edit.parameters.begin() + i);
            document.previewValues.erase(param.name);
        }

        ImGui::PopID();
    }
    ImGui::EndTable();
}

Timeline& TimelineEditor::Edit(const Timeline& timeline, const char* label) {
    // Two edits in one frame both land.
    if (!pending_)
        pending_ = timeline;
    pendingLabel_ = label;
    return *pending_;
}

void TimelineEditor::Commit() {
    if (!pending_)
        return;

    GrowToContent(*pending_);
    const EditorDocument* doc = editor_.GetActiveDocumentInfo();
    if (doc && doc->timeline) {
        editor_.Execute(std::make_unique<TimelineEditCommand>(*doc->timeline, std::move(*pending_), pendingLabel_));
    }
    pending_.reset();
}

void TimelineEditor::GestureForLastItem(EditorDocument& document, const char* label) {
    if (ImGui::IsItemActivated())
        document.history.BeginGesture(label);
    if (ImGui::IsItemDeactivated())
        document.history.EndGesture();
}

std::string TimelineEditor::TrackName(const EditorDocument& document, const TimelineTrack& track) const {
    const std::string target = track.target == "." ? document.scene->GetWorld()->GetEntityName(document.subject)
                                                   : track.target;
    return target + "  " + track.component + "." + track.field;
}

}  // namespace Elysium
