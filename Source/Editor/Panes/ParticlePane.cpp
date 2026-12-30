#include <algorithm>
#include <cfloat>
#include <cmath>
#include <set>
#include <string>

#include "Core/Asset.h"
#include "Core/Entity.h"
#include "Core/Particles.h"
#include "Core/Path.h"
#include "Core/RenderContext.h"
#include "Editor/EditorApplication.h"
#include "Editor/Panes/ContentPane.h"
#include "Editor/Style/AssetStyle.h"
#include "Editor/Widgets/AssetField.h"
#include "Editor/Widgets/Widgets.h"
#include "Interfaces/IAssetService.h"
#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"

namespace Elysium {

namespace {

constexpr ::Color kBackground{24, 22, 30, 255};

// A particle effect, playing in the Viewport, unsaved edits and all, while the Inspector
// builds it up from its emitters. Drag orbits and the wheel zooms.
class ParticlePane : public ContentPane {
   public:
    ParticlePane(ServiceLocator& services, const EditorDocument& document)
        : services_(services), fullPath_(document.fullPath) {
        std::string error;
        loaded_ = effect_.Load(Path::FromFullPath(fullPath_), error);
        if (!loaded_) SetStatus("Couldn't read the effect: " + error, true);
        selected_ = effect_.emitters.empty() ? -1 : 0;
    }

    ~ParticlePane() override {
        if (target_.id != 0) UnloadRenderTexture(target_);
    }

    void DrawToolbar() override {
        if (ToggleIconButton(ICON_FA_PLAY, playing_, "Playing: off stops spawning, on starts over")) {
            playing_ = !playing_;
            elapsed_ = 0.0f;
        }
        ImGui::SameLine();
        if (IconButton(ICON_FA_ROTATE_LEFT, "Restart")) Restart();
        ImGui::SameLine();
        if (IconButton(ICON_FA_CROSSHAIRS, "Reset view")) view_ = {};
        const char* status = !status_.empty() ? status_.c_str() : dirty_ ? "Unsaved changes" : nullptr;
        if (!status) return;
        ImGui::SameLine();
        ImGui::AlignTextToFramePadding();
        ColoredText(statusIsError_ ? Editor::Palette().Error : Editor::Palette().TextMuted, status);
    }

    void Draw() override {
        // A file it couldn't read isn't replaced with an empty effect.
        if (!loaded_) {
            EmptyState("This effect's file is broken; fix it outside the editor");
            return;
        }
        DrawPreview();
    }

    bool DrawInspector() override {
        if (!loaded_) return false;
        PushKindTheme(AssetKind::ParticleEffect);
        DrawForm();
        PopKindTheme();
        return true;
    }

    bool CanSave() const override { return loaded_; }

    bool SaveAs(const std::string& fullPath) override { return Write(fullPath); }

    bool Save() override {
        if (!Write(fullPath_)) return false;
        dirty_ = false;
        auto& assets = services_.Get<Services::IAssetService>();
        if (IAsset* asset = assets.GetAsset(Path::FromFullPath(fullPath_))) assets.ReloadAsset(asset);
        SetStatus("Saved");
        return true;
    }

   private:
    bool Write(const std::string& fullPath) {
        std::string error;
        if (!loaded_ || !effect_.Save(fullPath, error)) {
            SetStatus(loaded_ ? "Failed to save: " + error : "Nothing to save: the effect didn't load", true);
            return false;
        }
        return true;
    }

    // ---- Form (Inspector)

    void DrawForm() {
        KindSectionHeader(AssetKind::ParticleEffect, "Effect");
        NumberRow("Duration", effect_.duration, 0.05f, 0.0f, 600.0f, "%.2f s",
                  "How long it spawns for once started. 0 spawns until it's switched off.");

        KindSectionHeader(AssetKind::ParticleEffect, "Emitters");
        DrawEmitterList();

        if (selected_ < 0) return;
        ImGui::PushID(selected_);  // so a widget being dragged doesn't carry over to another emitter
        DrawEmitter(effect_.emitters[selected_]);
        ImGui::PopID();
    }

    void DrawEmitterList() {
        auto& emitters = effect_.emitters;
        const int count = (int)emitters.size();
        for (int i = 0; i < count; ++i) {
            const size_t alive = i < (int)state_.emitters.size() ? state_.emitters[i].particles.size() : 0;
            if (ListRow(("emitter" + std::to_string(i)).c_str(), selected_ == i, ICON_FA_FIRE, Editor::Palette().AssetShader,
                        emitters[i].name.empty() ? "(unnamed)" : emitters[i].name.c_str(), std::to_string(alive).c_str())) {
                selected_ = i;
            }
        }

        if (ImGui::Button(ICON_FA_PLUS "  Add Emitter")) {
            ParticleEmitter emitter;
            emitter.name = "Emitter " + std::to_string(count + 1);
            emitter.rate = 20.0f;
            emitter.speed = {20.0f, 40.0f};
            emitter.spread = 20.0f;
            InsertEmitter(count, emitter);
        }
        const bool any = selected_ >= 0;
        ImGui::BeginDisabled(!any);
        ImGui::SameLine();
        if (IconButton(ICON_FA_COPY, "Duplicate")) {
            ParticleEmitter copy = emitters[selected_];
            copy.name += " copy";
            InsertEmitter(selected_ + 1, copy);
        }
        ImGui::SameLine();
        if (IconButton(ICON_FA_TRASH, "Remove")) {
            emitters.erase(emitters.begin() + selected_);
            selected_ = std::min(selected_, (int)emitters.size() - 1);
            OnEmittersRearranged();
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(selected_ <= 0);
        if (IconButton(ICON_FA_ARROW_UP, "Move up: drawn earlier, behind")) MoveSelectedEmitter(-1);
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(selected_ < 0 || selected_ + 1 >= (int)emitters.size());
        if (IconButton(ICON_FA_ARROW_DOWN, "Move down: drawn later, in front")) MoveSelectedEmitter(1);
        ImGui::EndDisabled();
    }

    void DrawEmitter(ParticleEmitter& e) {
        ImGui::Spacing();
        PropertyLabel("Name");
        char name[64];
        snprintf(name, sizeof(name), "%s", e.name.c_str());
        if (ImGui::InputText("##name", name, sizeof(name))) {
            e.name = name;
            MarkEdited();
        }

        KindSectionHeader(AssetKind::ParticleEffect, "Spawning");
        NumberRow("Rate", e.rate, 0.25f, 0.0f, 2000.0f, "%.1f /s", "Particles a second.");
        PropertyLabel("Burst");
        if (ImGui::DragInt("##burst", &e.burst, 0.25f, 0, 2000, "%d", ImGuiSliderFlags_AlwaysClamp)) MarkEdited();
        ItemTooltip("Particles at once, each time the effect starts.");
        NumberRow("Radius", e.radius, 0.1f, 0.0f, 1000.0f, "%.1f", "Of the sphere they start in.");
        RangeRow("Lifetime", e.lifetime, 0.01f, 0.01f, 60.0f, "%.2f s", "Each particle lives somewhere between the two.");

        KindSectionHeader(AssetKind::ParticleEffect, "Motion");
        RangeRow("Speed", e.speed, 0.5f, 0.0f, 2000.0f, "%.1f", "World units a second, somewhere between the two.");
        NumberRow("Spread", e.spread, 0.5f, 0.0f, 180.0f, "%.0f deg", "Off straight up. 180 is every direction.");
        NumberRow("Gravity", e.gravity, 0.5f, -2000.0f, 2000.0f, "%.1f", "Pulls down. Negative rises.");
        NumberRow("Drag", e.drag, 0.01f, 0.0f, 50.0f, "%.2f", "How quickly they slow down.");

        KindSectionHeader(AssetKind::ParticleEffect, "Look");
        if (AssetFieldRow("Texture", AssetKind::Texture, e.texture)) MarkEdited();
        ItemTooltip("None is a soft dot.");
        PropertyLabel("Blend");
        int blend = e.blend == BlendMode::Additive ? 1 : 0;
        if (ImGui::Combo("##blend", &blend, "Alpha\0Additive\0")) {
            e.blend = blend ? BlendMode::Additive : BlendMode::Alpha;
            MarkEdited();
        }
        ItemTooltip("Additive glows, for fire and sparks. Alpha covers, for smoke and dust.");
        NumberRow("Start Size", e.startSize, 0.1f, 0.0f, 1000.0f, "%.1f", "Across, when it's born.");
        NumberRow("End Size", e.endSize, 0.1f, 0.0f, 1000.0f, "%.1f", "Across, when it dies.");
        ColorRow("Start Color", e.startColor);
        ColorRow("End Color", e.endColor);
        NumberRow("Fade In", e.fadeIn, 0.005f, 0.0f, 1.0f, "%.2f", "Share of its life spent fading in.");
    }

    void NumberRow(const char* label, float& value, float speed, float min, float max, const char* format, const char* tooltip) {
        ImGui::PushID(label);
        PropertyLabel(label);
        if (ImGui::DragFloat("##value", &value, speed, min, max, format, ImGuiSliderFlags_AlwaysClamp)) MarkEdited();
        ItemTooltip(tooltip);
        ImGui::PopID();
    }

    void RangeRow(const char* label, ParticleRange& range, float speed, float min, float max, const char* format, const char* tooltip) {
        ImGui::PushID(label);
        PropertyLabel(label);
        if (ImGui::DragFloatRange2("##value", &range.min, &range.max, speed, min, max, format, nullptr,
                                   ImGuiSliderFlags_AlwaysClamp)) {
            MarkEdited();
        }
        ItemTooltip(tooltip);
        ImGui::PopID();
    }

    void ColorRow(const char* label, Color& color) {
        ImGui::PushID(label);
        PropertyLabel(label);
        float rgba[4] = {color.r / 255.0f, color.g / 255.0f, color.b / 255.0f, color.a / 255.0f};
        if (ImGui::ColorEdit4("##value", rgba, ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_AlphaPreviewHalf)) {
            auto byte = [](float v) { return (unsigned char)(v * 255.0f + 0.5f); };
            color = {byte(rgba[0]), byte(rgba[1]), byte(rgba[2]), byte(rgba[3])};
            MarkEdited();
        }
        ImGui::PopID();
    }

    void InsertEmitter(int at, const ParticleEmitter& emitter) {
        effect_.emitters.insert(effect_.emitters.begin() + at, emitter);
        selected_ = at;
        OnEmittersRearranged();
    }

    void MoveSelectedEmitter(int by) {
        std::swap(effect_.emitters[selected_], effect_.emitters[selected_ + by]);
        selected_ += by;
        OnEmittersRearranged();
    }

    // Live particles belong to an emitter by its place in the list.
    void OnEmittersRearranged() {
        MarkEdited();
        Restart();
    }

    // ---- Preview (Viewport)

    void Restart() {
        state_ = ParticleState();
        elapsed_ = 0.0f;
        playing_ = true;
    }

    // Whether it has spawned all it ever will, and that has died out.
    bool Finished() const {
        const bool spawns = std::any_of(effect_.emitters.begin(), effect_.emitters.end(), [](const auto& e) { return e.rate > 0.0f; });
        const bool over = !spawns || (effect_.duration > 0.0f && elapsed_ > effect_.duration);
        return over && elapsed_ > 0.0f && state_.Count() == 0;
    }

    void DrawPreview() {
        const ImVec2 origin = ImGui::GetCursorScreenPos();
        const ImVec2 avail = ImGui::GetContentRegionAvail();
        const int width = std::max(1, (int)avail.x), height = std::max(1, (int)avail.y);
        ImGui::InvisibleButton("##preview", ImVec2((float)width, (float)height));
        const ImGuiIO& io = ImGui::GetIO();
        if (ImGui::IsItemActive()) {
            view_.yaw -= io.MouseDelta.x * 0.01f;
            view_.pitch = std::clamp(view_.pitch + io.MouseDelta.y * 0.01f, -1.5f, 1.5f);
        }
        if (ImGui::IsItemHovered() && io.MouseWheel != 0.0f) {
            view_.distance = std::clamp(view_.distance * std::pow(0.9f, io.MouseWheel), 20.0f, 4000.0f);
        }

        state_.Update(effect_, {}, playing_, io.DeltaTime);
        elapsed_ += io.DeltaTime;
        if (playing_ && Finished()) Restart();  // a burst plays over and over
        RenderPreview(width, height);

        // Opaque whatever the blending left in its alpha, and render textures are stored upside down.
        ImDrawList* drawList = ImGui::GetWindowDrawList();
        const ImVec2 end(origin.x + width, origin.y + height);
        drawList->AddRectFilled(origin, end, IM_COL32(kBackground.r, kBackground.g, kBackground.b, 255));
        drawList->AddImage((ImTextureID)(intptr_t)target_.texture.id, origin, end, ImVec2(0, 1), ImVec2(1, 0));

        const float padding = ImGui::GetStyle().WindowPadding.x;
        const std::string count = std::to_string(state_.Count()) + " particles";
        drawList->AddText(ImVec2(origin.x + padding, origin.y + padding), Editor::Palette().ToU32(Editor::Palette().TextMuted),
                          count.c_str());
    }

    // Draws the live particles over a grid into `target_`.
    void RenderPreview(int width, int height) {
        if (target_.id == 0 || target_.texture.width != width || target_.texture.height != height) {
            if (target_.id != 0) UnloadRenderTexture(target_);
            target_ = LoadRenderTexture(width, height);
        }

        const ::Vector3 toCamera{std::cos(view_.pitch) * std::sin(view_.yaw), std::sin(view_.pitch),
                                 std::cos(view_.pitch) * std::cos(view_.yaw)};
        const ::Vector3 right = Vector3Normalize(Vector3CrossProduct({0.0f, 1.0f, 0.0f}, toCamera));
        const ::Vector3 up = Vector3CrossProduct(toCamera, right);
        ::Camera3D camera{};
        camera.target = {0.0f, view_.distance * 0.15f, 0.0f};
        camera.position = Vector3Add(camera.target, Vector3Scale(toCamera, view_.distance));
        camera.up = {0.0f, 1.0f, 0.0f};
        camera.fovy = 40.0f;
        camera.projection = CAMERA_PERSPECTIVE;

        BeginTextureMode(target_);
        ClearBackground(kBackground);
        BeginMode3D(camera);
        DrawGrid(10, 20.0f);
        rlDrawRenderBatchActive();
        rlDisableDepthMask();
        auto& assets = services_.Get<Services::IAssetService>();
        RenderContext context(services_, world_);
        for (size_t i = 0; i < state_.emitters.size(); ++i) {
            const ParticleEmitter& emitter = effect_.emitters[i];
            if (requested_.insert(emitter.texture).second) assets.LoadAsset<Texture>(emitter.TexturePath());
            const Texture* texture = assets.Get<Texture>(emitter.TexturePath());
            if (!texture) continue;
            context.DrawParticles(emitter, state_.emitters[i].particles, *texture, {right.x, right.y, right.z}, {up.x, up.y, up.z});
        }
        rlDrawRenderBatchActive();
        rlEnableDepthMask();
        EndMode3D();
        EndTextureMode();
    }

    void MarkEdited() {
        dirty_ = true;
        status_.clear();
        statusIsError_ = false;
    }

    void SetStatus(const std::string& message, bool isError = false) {
        status_ = message;
        statusIsError_ = isError;
    }

    ServiceLocator& services_;
    std::string fullPath_;
    ParticleEffect effect_;
    bool loaded_ = false;
    int selected_ = -1;
    std::set<std::string> requested_;  // textures already asked of the asset service

    ParticleState state_;
    float elapsed_ = 0.0f;  // since it last started
    bool playing_ = true;
    World world_;  // empty: RenderContext wants one
    ::RenderTexture2D target_{};
    struct View {
        float yaw = 0.0f, pitch = 0.3f;  // radians
        float distance = 180.0f;
    };
    View view_;

    bool dirty_ = false;
    std::string status_;
    bool statusIsError_ = false;
};

}  // namespace

std::unique_ptr<ContentPane> MakeParticlePane(ServiceLocator& services, const EditorDocument& document) {
    return std::make_unique<ParticlePane>(services, document);
}

}  // namespace Elysium
