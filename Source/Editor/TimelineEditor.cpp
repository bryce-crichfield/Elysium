#include "Editor/TimelineEditor.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <imgui.h>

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

}  // namespace

void TimelineEditor::Draw() {
    const EditorDocument* active = editor_.GetActiveDocumentInfo();
    EditorDocument* document = active && active->IsTimeline() ? const_cast<EditorDocument*>(active) : nullptr;
    const Timeline* timeline = document ? document->timeline.get() : nullptr;
    if (document != appliedFor_) {
        applied_.clear();
        recording_ = false;
        selected_.clear();
        collapsed_.clear();
    }
    // An undo can take keys out from under the selection.
    if (timeline) {
        std::erase_if(selected_, [&](const TimelineKeyRef& ref) {
            return ref.track >= timeline->tracks.size() || ref.key >= timeline->tracks[ref.track].keys.size();
        });
    }
    if (timeline) {
        Advance(*document, *timeline);
        if (recording_ && !document->playing) Record(*document);
        Preview(*document, *timeline);
        World* world = document->scene ? document->scene->GetWorld() : nullptr;
        applied_ = world && document->subject != INVALID_ENTITY ? SampleFields(*world, document->subject)
                                                                : std::vector<TimelineField>{};
    }
    appliedFor_ = document;

    if (BeginWindow()) {
        if (document && document != shown_) ImGui::SetWindowFocus();
        if (!document) EmptyState("Open a timeline from the Assets panel.");
        else {
            DrawTransport(*document, *timeline);
            if (!error_.empty()) ColoredText(Editor::Palette().Error, error_.c_str());
            if (document->subject != INVALID_ENTITY) {
                const float strip = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y * 2.0f;
                ImGui::BeginChild("Dopesheet", ImVec2(0, -strip));
                DrawDopesheet(*document, *timeline);
                ImGui::EndChild();
                DrawKeyStrip(*document, *timeline);
            }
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
    if (!world || document.subject == INVALID_ENTITY || applied_.empty() || !working) return;
    const std::vector<TimelineField> changed = ChangedFields(applied_, SampleFields(*world, document.subject));
    if (changed.empty()) return;

    Timeline after = *document.timeline;
    const float time = after.LocalTime(document.playhead);
    for (const TimelineField& field : changed) after.SetKey(field.target, field.component, field.field, time, ValueText(field.value));
    if (!recordGesture_ && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        document.history.BeginGesture("Record keys");
        recordGesture_ = true;
    }
    editor_.Execute(std::make_unique<TimelineEditCommand>(*document.timeline, std::move(after), "Record keys"));
}

void TimelineEditor::Advance(EditorDocument& document, const Timeline& timeline) {
    if (!document.playing) return;
    document.playhead += ImGui::GetIO().DeltaTime;
    if (timeline.Finished(document.playhead)) {
        document.playhead = timeline.duration;
        document.playing = false;
    }
}

// Rebinds every frame: it's cheap for a handful of tracks, and picks up a reload or an edited
// parameter without anything to invalidate.
void TimelineEditor::Preview(EditorDocument& document, const Timeline& timeline) {
    error_.clear();
    World* world = document.scene ? document.scene->GetWorld() : nullptr;
    if (!world || document.subject == INVALID_ENTITY) {
        error_ = "Nothing to preview on: give the timeline a prefab=\"Prefabs/...\" and reopen it.";
        return;
    }
    // A parameter with no default and nothing set in the tab plays as zero.
    TimelineValues given;
    for (const TimelineParameter& param : timeline.parameters) {
        auto it = document.previewValues.find(param.name);
        if (it != document.previewValues.end()) given[param.name] = it->second;
        else if (!param.fallback) given[param.name] = Value::FromString(param.type, "");
    }
    std::vector<TimelineChannel> channels;
    if (!BindTimeline(*world, document.subject, timeline, given, channels, error_)) return;
    ApplyChannels(*world, document.subject, channels, timeline.LocalTime(document.playhead));
}

void TimelineEditor::DrawTransport(EditorDocument& document, const Timeline& timeline) {
    if (IconButton(document.playing ? ICON_FA_PAUSE : ICON_FA_PLAY, document.playing ? "Pause" : "Play")) {
        if (!document.playing && timeline.Finished(document.playhead)) document.playhead = 0.0f;
        document.playing = !document.playing;
    }
    ImGui::SameLine();
    if (IconButton(ICON_FA_BACKWARD_STEP, "Back to the start")) document.playhead = 0.0f;
    ImGui::SameLine();
    const char* recordTip = recording_ ? "Recording: changes to the preview become keys at the playhead"
                                       : "Record: changes to the preview become keys at the playhead";
    if (recording_) ImGui::PushStyleColor(ImGuiCol_Text, Editor::Palette().Error);
    const bool toggled = ToggleIconButton(ICON_FA_CIRCLE, recording_, recordTip);
    if (recording_) ImGui::PopStyleColor();
    if (toggled) {
        recording_ = !recording_;
        document.playing = false;
    }
    ImGui::SameLine();
    // Back to the file, dropping unsaved edits. The tab's copy is replaced in place, so the
    // `timeline` this frame draws from stays valid.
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

    // The parameters, on one row: edits are for this preview only.
    for (const TimelineParameter& param : timeline.parameters) {
        ImGui::SameLine(0.0f, ImGui::GetStyle().ItemSpacing.x * 3.0f);
        ImGui::AlignTextToFramePadding();
        ColoredText(Editor::Palette().TextMuted, param.name.c_str());
        ImGui::SameLine();
        auto it = document.previewValues.find(param.name);
        Value value = it != document.previewValues.end()  ? it->second
                      : param.fallback                    ? Value::FromString(param.type, *param.fallback)
                                                          : Value::FromString(param.type, "");
        ImGui::SetNextItemWidth(70.0f);
        if (InspectValue(("##" + param.name).c_str(), value)) document.previewValues[param.name] = value;
    }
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
    const float duration = std::max(timeline.duration, 0.01f);
    auto xOf = [&](float time) { return trackLeft + time / duration * trackWidth; };
    auto timeOf = [&](float x) { return std::clamp((x - trackLeft) / trackWidth, 0.0f, 1.0f) * duration; };

    // Rows: each entity's group header, then its tracks unless it's folded, then the events.
    struct Row {
        std::string target;
        int track = -1;  // -1: the group's header
    };
    std::vector<std::string> targets;
    for (const auto& track : timeline.tracks) {
        if (std::find(targets.begin(), targets.end(), track.target) == targets.end()) targets.push_back(track.target);
    }
    std::vector<Row> rows;
    for (const std::string& target : targets) {
        rows.push_back({target, -1});
        if (collapsed_.count(target)) continue;
        for (size_t i = 0; i < timeline.tracks.size(); ++i) {
            if (timeline.tracks[i].target == target) rows.push_back({target, (int)i});
        }
    }
    const float rowsTop = origin.y + kRulerHeight;
    const float eventTop = rowsTop + rows.size() * kRowHeight;
    const float height = kRulerHeight + (rows.size() + 1) * kRowHeight;
    auto groupName = [&](const std::string& target) { return target == "." ? rootName : target; };

    // Top-left corner: add a track for any entity.
    // Opened after the rows, outside their ID scopes, so every [+] opens the same popup.
    bool openAddTrack = false;
    ImGui::SetCursorScreenPos(origin);
    if (ImGui::SmallButton(ICON_FA_PLUS "  Track")) {
        addTrackTarget_.clear();
        openAddTrack = true;
    }
    ItemTooltip("Add a track for a field of the subject or its children");

    // The ruler scrubs.
    ImGui::SetCursorScreenPos(ImVec2(trackLeft, origin.y));
    ImGui::InvisibleButton("##ruler", ImVec2(trackWidth, kRulerHeight));
    if (ImGui::IsItemActive()) {
        document.playing = false;
        document.playhead = timeOf(ImGui::GetIO().MousePos.x);
    }

    const ImU32 muted = palette.ToU32(palette.TextMuted);
    const ImU32 faint = palette.ToU32(palette.Border);
    for (int i = 0; i * 0.1f <= duration + 0.0001f; ++i) {
        const float x = xOf(i * 0.1f);
        const bool major = i % 5 == 0;
        draw->AddLine(ImVec2(x, origin.y + (major ? 4.0f : 12.0f)), ImVec2(x, origin.y + kRulerHeight), muted);
        if (major) {
            char label[16];
            snprintf(label, sizeof(label), "%.1f", i * 0.1f);
            draw->AddText(ImVec2(x + 3.0f, origin.y), muted, label);
            draw->AddLine(ImVec2(x, rowsTop), ImVec2(x, origin.y + height), faint);
        }
    }

    // The label column: group headers fold and add, tracks delete on right-click.
    const ImU32 text = palette.ToU32(palette.Text);
    for (size_t r = 0; r < rows.size(); ++r) {
        const Row& row = rows[r];
        const float top = rowsTop + r * kRowHeight;
        ImGui::PushID((int)r);
        if (row.track < 0) {
            draw->AddRectFilled(ImVec2(origin.x, top), ImVec2(trackLeft + trackWidth, top + kRowHeight),
                                palette.ToU32(palette.WithAlpha(palette.Surface0, 0.6f)));
            ImGui::SetCursorScreenPos(ImVec2(origin.x, top));
            if (ImGui::InvisibleButton("##group", ImVec2(kLabelWidth - 28.0f, kRowHeight))) {
                if (!collapsed_.erase(row.target)) collapsed_.insert(row.target);
            }
            const char* arrow = collapsed_.count(row.target) ? ICON_FA_CARET_RIGHT : ICON_FA_CARET_DOWN;
            draw->AddText(ImVec2(origin.x + 4.0f, top + 3.0f), muted, arrow);
            draw->AddText(ImVec2(origin.x + 18.0f, top + 3.0f), text, groupName(row.target).c_str());
            ImGui::SetCursorScreenPos(ImVec2(trackLeft - 24.0f, top + 1.0f));
            if (ImGui::SmallButton(ICON_FA_PLUS)) {
                addTrackTarget_ = row.target;
                openAddTrack = true;
            }
            ItemTooltip(("Add a track for a field of " + groupName(row.target)).c_str());
        } else {
            const TimelineTrack& track = timeline.tracks[row.track];
            ImGui::SetCursorScreenPos(ImVec2(origin.x, top));
            ImGui::InvisibleButton("##track", ImVec2(kLabelWidth - 4.0f, kRowHeight));
            if (ImGui::BeginPopupContextItem("##trackMenu")) {
                if (ImGui::MenuItem(ICON_FA_TRASH "  Delete track")) {
                    Timeline& edit = Edit(timeline, "Delete track");
                    edit.tracks.erase(edit.tracks.begin() + row.track);
                    selected_.clear();
                }
                ImGui::EndPopup();
            }
            draw->PushClipRect(ImVec2(origin.x, top), ImVec2(trackLeft - 4.0f, top + kRowHeight), true);
            draw->AddText(ImVec2(origin.x + 18.0f, top + 3.0f), text, (track.component + "." + track.field).c_str());
            draw->PopClipRect();
        }
        ImGui::PopID();
    }
    draw->AddText(ImVec2(origin.x + 4.0f, eventTop + 3.0f), muted, "Events");

    if (openAddTrack) ImGui::OpenPopup("AddTrack");
    if (ImGui::BeginPopup("AddTrack")) {
        DrawAddTrackMenu(document, timeline, addTrackTarget_);
        ImGui::EndPopup();
    }

    // The keys: one surface over every row, which works out what's under the mouse.
    ImGui::SetCursorScreenPos(ImVec2(trackLeft - 6.0f, rowsTop));
    ImGui::InvisibleButton("##keys", ImVec2(trackWidth + 12.0f, std::max(kRowHeight, eventTop - rowsTop)));
    const bool keysHovered = ImGui::IsItemHovered();
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    auto keyAt = [&](ImVec2 at) -> std::optional<TimelineKeyRef> {
        const int r = (int)std::floor((at.y - rowsTop) / kRowHeight);
        if (r < 0 || r >= (int)rows.size() || rows[r].track < 0) return std::nullopt;
        const auto& keys = timeline.tracks[rows[r].track].keys;
        for (size_t k = 0; k < keys.size(); ++k) {
            if (std::abs(at.x - xOf(keys[k].time)) <= 6.0f) return TimelineKeyRef{(size_t)rows[r].track, k};
        }
        return std::nullopt;
    };
    if (ImGui::IsItemActivated()) {
        const bool shift = ImGui::GetIO().KeyShift;
        if (std::optional<TimelineKeyRef> hit = keyAt(mouse)) {
            auto at = std::find(selected_.begin(), selected_.end(), *hit);
            const bool wasSelected = at != selected_.end();
            if (shift && wasSelected) selected_.erase(at);
            else if (shift) selected_.push_back(*hit);
            else if (!wasSelected) selected_ = {*hit};
            // Shift-clicking a key off the selection isn't the start of a drag.
            draggingKeys_ = !(shift && wasSelected);
            dragStartX_ = mouse.x;
            dragOrigin_ = timeline;
            dragKeys_ = selected_;
            if (draggingKeys_) document.history.BeginGesture("Move keys");
        } else {
            if (!shift) selected_.clear();
            scrubbing_ = true;
        }
    }
    if (ImGui::IsItemActive()) {
        if (scrubbing_) {
            document.playing = false;
            document.playhead = timeOf(mouse.x);
        } else if (draggingKeys_ && std::abs(mouse.x - dragStartX_) > 2.0f) {
            Timeline& edit = Edit(dragOrigin_, "Move keys");
            selected_ = edit.MoveKeys(dragKeys_, (mouse.x - dragStartX_) / trackWidth * duration);
        }
    }
    if (ImGui::IsItemDeactivated()) {
        if (draggingKeys_) document.history.EndGesture();
        draggingKeys_ = scrubbing_ = false;
    }
    if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && !ImGui::IsAnyItemActive() &&
        !selected_.empty() && ImGui::IsKeyPressed(ImGuiKey_Delete, false)) {
        Edit(timeline, "Delete keys").RemoveKeys(selected_);
        selected_.clear();
    }

    const ImU32 keyColor = palette.ToU32(palette.AssetAnimation);
    const ImU32 keyHover = palette.ToU32(palette.AccentHover);
    const ImU32 keySelected = palette.ToU32(palette.Text);
    const ImU32 span = palette.ToU32(palette.WithAlpha(palette.AssetAnimation, 0.5f));
    const std::optional<TimelineKeyRef> hovered = keysHovered ? keyAt(mouse) : std::nullopt;
    for (size_t r = 0; r < rows.size(); ++r) {
        if (rows[r].track < 0) continue;
        const size_t t = rows[r].track;
        const auto& keys = timeline.tracks[t].keys;
        const float mid = rowsTop + r * kRowHeight + kRowHeight * 0.5f;
        for (size_t k = 0; k < keys.size(); ++k) {
            const float x = xOf(keys[k].time), rad = 5.0f;
            if (k + 1 < keys.size()) draw->AddLine(ImVec2(x, mid), ImVec2(xOf(keys[k + 1].time), mid), span, 2.0f);
            const TimelineKeyRef ref{t, k};
            const bool isSelected = std::find(selected_.begin(), selected_.end(), ref) != selected_.end();
            const ImU32 fill = isSelected ? keySelected : hovered == ref ? keyHover : keyColor;
            draw->AddQuadFilled(ImVec2(x, mid - rad), ImVec2(x + rad, mid), ImVec2(x, mid + rad), ImVec2(x - rad, mid), fill);
        }
    }
    if (hovered && !draggingKeys_) {
        const TimelineKey& key = timeline.tracks[hovered->track].keys[hovered->key];
        ImGui::SetTooltip("%.3fs  %s  (%s)", key.time, key.value.c_str(), EaseName(key.ease));
    }

    const ImU32 eventColor = palette.ToU32(palette.Warning);
    for (const TimelineEvent& event : timeline.events) {
        const float x = xOf(event.time);
        draw->AddTriangleFilled(ImVec2(x, eventTop + 3.0f), ImVec2(x + 8.0f, eventTop + 7.0f), ImVec2(x, eventTop + 11.0f),
                                eventColor);
        draw->AddLine(ImVec2(x, eventTop + 3.0f), ImVec2(x, eventTop + kRowHeight - 2.0f), eventColor);
        draw->AddText(ImVec2(x + 10.0f, eventTop + 3.0f), eventColor, event.name.c_str());
    }

    const float playX = xOf(timeline.LocalTime(document.playhead));
    const ImU32 playColor = palette.ToU32(palette.Error);
    draw->AddLine(ImVec2(playX, origin.y), ImVec2(playX, origin.y + height), playColor, 2.0f);
    draw->AddTriangleFilled(ImVec2(playX - 5.0f, origin.y), ImVec2(playX + 5.0f, origin.y), ImVec2(playX, origin.y + 7.0f),
                            playColor);
    ImGui::SetCursorScreenPos(ImVec2(origin.x, origin.y + height));
    ImGui::Dummy(ImVec2(0.0f, 0.0f));
}

void TimelineEditor::DrawAddTrackMenu(EditorDocument& document, const Timeline& timeline, const std::string& target) {
    const std::string rootName = document.scene->GetWorld()->GetEntityName(document.subject);
    auto tracked = [&](const TimelineField& f) {
        return std::any_of(timeline.tracks.begin(), timeline.tracks.end(), [&](const TimelineTrack& t) {
            return t.target == f.target && t.component == f.component && t.field == f.field;
        });
    };
    // The subject as the preview has it now: a new track starts with a key holding that value.
    const std::vector<TimelineField> fields = SampleFields(*document.scene->GetWorld(), document.subject);
    auto item = [&](const TimelineField& f) {
        if (tracked(f) || !ImGui::MenuItem((f.component + "." + f.field).c_str())) return;
        const float time = timeline.LocalTime(document.playhead);
        Edit(timeline, "Add track").SetKey(f.target, f.component, f.field, time, ValueText(f.value));
    };
    if (!target.empty()) {
        for (const auto& f : fields) {
            if (f.target == target) item(f);
        }
        return;
    }
    std::vector<std::string> targets;
    for (const auto& f : fields) {
        if (std::find(targets.begin(), targets.end(), f.target) == targets.end()) targets.push_back(f.target);
    }
    for (const std::string& t : targets) {
        if (!ImGui::BeginMenu((t == "." ? rootName : t).c_str())) continue;
        for (const auto& f : fields) {
            if (f.target == t) item(f);
        }
        ImGui::EndMenu();
    }
}

void TimelineEditor::DrawKeyStrip(EditorDocument& document, const Timeline& timeline) {
    ImGui::Separator();
    ImGui::AlignTextToFramePadding();
    if (selected_.empty()) {
        ColoredText(Editor::Palette().TextMuted,
                    "Click a key to edit it. Shift-click for more, drag to move, Delete to remove.");
        return;
    }

    if (selected_.size() == 1) {
        const TimelineKeyRef ref = selected_.front();
        const TimelineTrack& track = timeline.tracks[ref.track];
        const TimelineKey& key = track.keys[ref.key];
        const std::string target = track.target == "." ? document.scene->GetWorld()->GetEntityName(document.subject)
                                                       : track.target;
        ColoredText(Editor::Palette().TextMuted, (target + "  " + track.component + "." + track.field).c_str());

        ImGui::SameLine(0.0f, 16.0f);
        float time = key.time;
        ImGui::SetNextItemWidth(70.0f);
        if (ImGui::DragFloat("##time", &time, 0.01f, 0.0f, timeline.duration, "%.3fs")) {
            selected_ = Edit(timeline, "Move key").MoveKeys({ref}, time - key.time);
        }
        GestureForLastItem(document, "Move key");

        // The value, as its field's type, or bound to a parameter of that type.
        TimelineValues types;
        for (const auto& param : timeline.parameters) types[param.name] = Value::FromString(param.type, "");
        const std::string type = TrackValueType(track, types);
        const bool bound = !key.value.empty() && key.value[0] == '$';
        ImGui::SameLine(0.0f, 16.0f);
        ImGui::SetNextItemWidth(110.0f);
        if (ImGui::BeginCombo("##bind", bound ? key.value.c_str() : "Value")) {
            if (ImGui::Selectable("Value", !bound) && bound) {
                Edit(timeline, "Set key").tracks[ref.track].keys[ref.key].value = ValueText(Value::FromString(type, ""));
            }
            for (const auto& param : timeline.parameters) {
                if (param.type != type) continue;
                const std::string name = "$" + param.name;
                if (ImGui::Selectable(name.c_str(), key.value == name)) {
                    Edit(timeline, "Bind key").tracks[ref.track].keys[ref.key].value = name;
                }
            }
            ImGui::EndCombo();
        }
        ItemTooltip("A value, or a parameter the script passes when it plays the timeline");
        if (!bound && !type.empty()) {
            ImGui::SameLine();
            Value value = Value::FromString(type, key.value);
            ImGui::SetNextItemWidth(type == "float" ? 80.0f : 200.0f);
            if (InspectValue("##value", value, type == "vec4")) {
                Edit(timeline, "Set key").tracks[ref.track].keys[ref.key].value = ValueText(value);
            }
            GestureForLastItem(document, "Set key");
        }
    } else {
        ColoredText(Editor::Palette().TextMuted, (std::to_string(selected_.size()) + " keys").c_str());
    }

    // Ease: shapes the stretch from each selected key to the next.
    const TimelineKey& first = timeline.tracks[selected_.front().track].keys[selected_.front().key];
    ImGui::SameLine(0.0f, 16.0f);
    ImGui::SetNextItemWidth(90.0f);
    if (ImGui::BeginCombo("##ease", EaseName(first.ease))) {
        for (Ease ease : {Ease::Linear, Ease::Step, Ease::Smooth, Ease::In, Ease::Out, Ease::InOut}) {
            if (!ImGui::Selectable(EaseName(ease), ease == first.ease)) continue;
            Timeline& edit = Edit(timeline, "Set ease");
            for (const auto& ref : selected_) edit.tracks[ref.track].keys[ref.key].ease = ease;
        }
        ImGui::EndCombo();
    }
    ItemTooltip("How the value moves from this key to the next");

    ImGui::SameLine(0.0f, 16.0f);
    if (IconButton(ICON_FA_TRASH, "Delete (Del)")) {
        Edit(timeline, "Delete keys").RemoveKeys(selected_);
        selected_.clear();
    }
}

Timeline& TimelineEditor::Edit(const Timeline& timeline, const char* label) {
    // Every edit of a frame builds on the last, so two in one frame both land.
    if (!pending_) pending_ = timeline;
    pendingLabel_ = label;
    return *pending_;
}

void TimelineEditor::Commit() {
    if (!pending_) return;
    const EditorDocument* doc = editor_.GetActiveDocumentInfo();
    if (doc && doc->timeline) {
        editor_.Execute(std::make_unique<TimelineEditCommand>(*doc->timeline, std::move(*pending_), pendingLabel_));
    }
    pending_.reset();
}

void TimelineEditor::GestureForLastItem(EditorDocument& document, const char* label) {
    if (ImGui::IsItemActivated()) document.history.BeginGesture(label);
    if (ImGui::IsItemDeactivated()) document.history.EndGesture();
}

}  // namespace Elysium
