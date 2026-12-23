#include <algorithm>
#include <cmath>
#include <filesystem>

#include "Core/Graphics.h"
#include "Core/Path.h"
#include "Editor/Panes/ContentPane.h"
#include "Editor/Widgets/Widgets.h"
#include "Interfaces/IAssetService.h"
#include "Editor/EditorApplication.h"
#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"

namespace Elysium {

namespace {

// A key light over the camera's shoulder and a sky fill, enough to read a model's shape.
const char* kPreviewVertex = R"(#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
uniform mat4 mvp;
uniform mat4 matNormal;
out vec2 fragTexCoord;
out vec3 fragNormal;
void main()
{
    fragTexCoord = vertexTexCoord;
    fragNormal = normalize(vec3(matNormal * vec4(vertexNormal, 0.0)));
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)";

const char* kPreviewFragment = R"(#version 330
in vec2 fragTexCoord;
in vec3 fragNormal;
uniform sampler2D texture0;
uniform vec4 colDiffuse;
uniform vec3 uKey;
out vec4 finalColor;
void main()
{
    vec4 albedo = texture(texture0, fragTexCoord) * colDiffuse;
    if (albedo.a < 0.5) discard;
    vec3 n = normalize(fragNormal);
    if (!gl_FrontFacing) n = -n;
    float key = max(dot(n, uKey), 0.0);
    float sky = 0.5 + 0.5 * n.y;
    finalColor = vec4(albedo.rgb * (0.25 + 0.25 * sky + 0.75 * key), albedo.a);
}
)";

// Turntable preview of a model. Drag orbits, middle-drag pans, the wheel zooms.
class ModelPane : public ContentPane {
   public:
    ModelPane(ServiceLocator& services, const EditorDocument& document)
        : services_(services), fullPath_(document.fullPath), path_(Path::FromFullPath(document.fullPath)) {
        services_.Get<Services::IAssetService>().LoadAsset<Model>(path_);
    }

    ~ModelPane() override {
        if (target_.id != 0) UnloadRenderTexture(target_);
        if (shader_.id != 0) UnloadShader(shader_);
    }

    void DrawToolbar() override {
        if (ToggleIconButton(ICON_FA_ROTATE, spin_, "Turntable")) spin_ = !spin_;
        ImGui::SameLine();
        if (IconButton(ICON_FA_CROSSHAIRS, "Reset view")) view_ = {};
        if (const Model* model = services_.Get<Services::IAssetService>().Get<Model>(path_)) {
            char info[96];
            snprintf(info, sizeof(info), "%d meshes   %.2f x %.2f x %.2f", model->meshCount,
                     model->boundsMax[0] - model->boundsMin[0], model->boundsMax[1] - model->boundsMin[1],
                     model->boundsMax[2] - model->boundsMin[2]);
            AlignRight(ImGui::CalcTextSize(info).x);
            ImGui::AlignTextToFramePadding();
            ColoredText(Editor::Palette().TextMuted, info);
        }
    }

    void Draw() override {
        const Model* model = services_.Get<Services::IAssetService>().Get<Model>(path_);
        if (!model || !model->native) {
            EmptyState("Loading...");
            return;
        }

        const ImVec2 origin = ImGui::GetCursorScreenPos();
        const ImVec2 avail = ImGui::GetContentRegionAvail();
        const int width = std::max(1, (int)avail.x), height = std::max(1, (int)avail.y);
        ImGui::InvisibleButton("##preview", ImVec2((float)width, (float)height),
                               ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
        const ImGuiIO& io = ImGui::GetIO();
        const bool dragging = ImGui::IsItemActive();
        const bool panning = dragging && ImGui::IsMouseDown(ImGuiMouseButton_Middle);
        if (dragging && !panning && (io.MouseDelta.x != 0.0f || io.MouseDelta.y != 0.0f)) {
            spin_ = false;
            view_.yaw -= io.MouseDelta.x * 0.01f;
            view_.pitch = std::clamp(view_.pitch + io.MouseDelta.y * 0.01f, -1.5f, 1.5f);
        } else if (spin_ && !dragging) {
            view_.yaw += io.DeltaTime * 0.6f;
        }
        if (ImGui::IsItemHovered() && io.MouseWheel != 0.0f) {
            view_.distance = std::clamp(view_.distance * std::pow(0.9f, io.MouseWheel), 0.1f, 5.0f);
        }

        if (target_.id == 0 || target_.texture.width != width || target_.texture.height != height) {
            if (target_.id != 0) UnloadRenderTexture(target_);
            target_ = LoadRenderTexture(width, height);
        }

        const ::Vector3 min{model->boundsMin[0], model->boundsMin[1], model->boundsMin[2]};
        const ::Vector3 max{model->boundsMax[0], model->boundsMax[1], model->boundsMax[2]};
        // Stood on the grid: footprint centred on the origin, base at y 0 (as a centered
        // ModelComponent places it), so it turns about its own middle.
        const ::Vector3 offset{-(min.x + max.x) * 0.5f, -min.y, -(min.z + max.z) * 0.5f};
        const ::Vector3 center{0.0f, (max.y - min.y) * 0.5f, 0.0f};
        const float radius = 0.5f * std::sqrt((max.x - min.x) * (max.x - min.x) + (max.y - min.y) * (max.y - min.y) +
                                              (max.z - min.z) * (max.z - min.z));
        constexpr float kFov = 40.0f;
        const float distance = std::max(radius, 0.001f) / std::sin(kFov * 0.5f * DEG2RAD) * 1.1f * view_.distance;
        const ::Vector3 toCamera{std::cos(view_.pitch) * std::sin(view_.yaw), std::sin(view_.pitch),
                                 std::cos(view_.pitch) * std::cos(view_.yaw)};
        const ::Vector3 right = Vector3Normalize(Vector3CrossProduct({0.0f, 1.0f, 0.0f}, toCamera));
        if (panning) {
            // Pan is in bounding radii, so it feels the same for any model.
            const float perPixel = 2.0f * distance * std::tan(kFov * 0.5f * DEG2RAD) / height / std::max(radius, 0.001f);
            const ::Vector3 up = Vector3CrossProduct(toCamera, right);
            view_.pan = Vector3Add(view_.pan, Vector3Scale(right, -io.MouseDelta.x * perPixel));
            view_.pan = Vector3Add(view_.pan, Vector3Scale(up, io.MouseDelta.y * perPixel));
        }

        ::Camera3D camera{};
        camera.target = Vector3Add(center, Vector3Scale(view_.pan, radius));
        camera.position = Vector3Add(camera.target, Vector3Scale(toCamera, distance));
        camera.up = {0.0f, 1.0f, 0.0f};
        camera.fovy = kFov;
        camera.projection = CAMERA_PERSPECTIVE;

        BeginTextureMode(target_);
        ClearBackground(::Color{24, 22, 30, 255});
        BeginMode3D(camera);
        DrawGrid(10, radius * 0.25f);
        rlDisableBackfaceCulling();  // imported models aren't always consistently wound (as Render3D)
        {
            // The key light turns with the camera, from over its left shoulder.
            if (shader_.id == 0) shader_ = LoadShaderFromMemory(kPreviewVertex, kPreviewFragment);
            ::Shader& shader = shader_;
            const ::Vector3 key = Vector3Normalize(Vector3Add(Vector3Add(toCamera, Vector3Scale(right, -0.6f)), {0.0f, 0.8f, 0.0f}));
            SetShaderValue(shader, GetShaderLocation(shader, "uKey"), &key, SHADER_UNIFORM_VEC3);
            ::Model& native = *static_cast<::Model*>(model->native);
            for (int i = 0; i < native.meshCount; ++i) {
                ::Material& material = native.materials[native.meshMaterial[i]];
                const ::Shader previous = material.shader;
                material.shader = shader;
                DrawMesh(native.meshes[i], material,
                         MatrixMultiply(native.transform, MatrixTranslate(offset.x, offset.y, offset.z)));
                material.shader = previous;
            }
        }
        rlDrawRenderBatchActive();
        rlEnableBackfaceCulling();
        EndMode3D();
        EndTextureMode();

        // Render textures are stored upside down.
        ImGui::GetWindowDrawList()->AddImage((ImTextureID)(intptr_t)target_.texture.id, origin,
                                             ImVec2(origin.x + width, origin.y + height), ImVec2(0, 1), ImVec2(1, 0));
    }

    // Nothing to edit, so Save As is a copy of the file.
    bool SaveAs(const std::string& fullPath) override {
        std::error_code ec;
        return std::filesystem::copy_file(fullPath_, fullPath, ec) && !ec;
    }

   private:
    ServiceLocator& services_;
    std::string fullPath_;
    Path path_;
    ::RenderTexture2D target_{};
    ::Shader shader_{};
    // Radians; distance 1 frames the whole model, pan is in bounding radii.
    struct View {
        float yaw = 0.6f, pitch = 0.45f;
        float distance = 1.0f;
        ::Vector3 pan{0.0f, 0.0f, 0.0f};
    };
    View view_;
    bool spin_ = true;
};

}  // namespace

std::unique_ptr<ContentPane> MakeModelPane(ServiceLocator& services, const EditorDocument& document) {
    return std::make_unique<ModelPane>(services, document);
}

}  // namespace Elysium
