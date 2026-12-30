#include "Core/RenderContext.h"
#include <cmath>
#include <string>
#include <unordered_map>
#include "Core/FileSystem.h"
#include "Core/Log.h"
#include "Core/Particles.h"
#include "Core/Path.h"
#include "Core/RaylibConvert.h"
#include "Core/Shader.h"
#include "rlgl.h"

namespace Elysium {

RenderContext::RenderContext(ServiceLocator& services, const World& world)
    : services_(services), world_(world) {
}

RenderContext::~RenderContext() {
    // Ensure stacks are unwound?
}

// Matrix Stack
void RenderContext::PushMatrix() {
    rlPushMatrix();
}

void RenderContext::PopMatrix() {
    rlPopMatrix();
}

void RenderContext::Translate(float x, float y, float z) {
    rlTranslatef(x, y, z);
}

void RenderContext::Rotate(float angle, float x, float y, float z) {
    rlRotatef(angle, x, y, z);
}

void RenderContext::Scale(float x, float y, float z) {
    rlScalef(x, y, z);
}

void RenderContext::MultiplyMatrix(const Matrix& mat) {
    // Elysium::Matrix::data is already GL column-major (translation in [12..14]),
    // which is exactly what rlMultMatrixf expects — no conversion needed.
    rlMultMatrixf(mat.data);
}

Matrix RenderContext::GetCurrentMatrix() const {
    return Matrix::Identity(); // Placeholder if not strictly needed by RenderSystem logic yet.
}

// Blend Mode Stack
void RenderContext::PushBlendMode(BlendMode mode) {
    _blendStack.push_back(mode);
    BeginBlendMode(ToRaylib(mode));
}

void RenderContext::PopBlendMode() {
    if (!_blendStack.empty()) {
        _blendStack.pop_back();
        if (!_blendStack.empty()) {
            BeginBlendMode(ToRaylib(_blendStack.back()));
        } else {
            EndBlendMode(); // Revert to default
        }
    } else {
        EndBlendMode();
    }
}

// Scissor Stack
void RenderContext::PushScissorMode(int x, int y, int width, int height) {
    _scissorStack.push_back({ (float)x, (float)y, (float)width, (float)height });
    BeginScissorMode(x, y, width, height);
}

void RenderContext::PopScissorMode() {
    if (!_scissorStack.empty()) {
        _scissorStack.pop_back();
        if (!_scissorStack.empty()) {
            Rectangle r = _scissorStack.back();
            BeginScissorMode((int)r.x, (int)r.y, (int)r.width, (int)r.height);
        } else {
            EndScissorMode();
        }
    } else {
        EndScissorMode();
    }
}

// Drawing
void RenderContext::DrawRectangle(float x, float y, float w, float h, Color color) {
    DrawRectangleV({x, y}, {w, h}, ToRaylib(Faded(color)));
}

void RenderContext::DrawRectangleLines(float x, float y, float w, float h, Color color) {
    ::DrawRectangleLines(x, y, w, h, ToRaylib(Faded(color)));
}

void RenderContext::DrawRectangleLinesEx(Rectangle rec, float lineThick, Color color) {
    ::DrawRectangleLinesEx(ToRaylib(rec), lineThick, ToRaylib(Faded(color)));
}

void RenderContext::DrawRectangleRounded(Rectangle rec, float roundness, int segments, Color color) {
    ::DrawRectangleRounded(ToRaylib(rec), roundness, segments, ToRaylib(Faded(color)));
}

void RenderContext::DrawRectangleRoundedLinesEx(Rectangle rec, float roundness, int segments, float lineThick, Color color) {
    ::DrawRectangleRoundedLinesEx(ToRaylib(rec), roundness, segments, lineThick, ToRaylib(Faded(color)));
}

void RenderContext::DrawLine(float x1, float y1, float x2, float y2, Color color) {
    DrawLineV({x1, y1}, {x2, y2}, ToRaylib(Faded(color)));
}

void RenderContext::DrawLineEx(float x1, float y1, float x2, float y2, float thick, Color color) {
    ::DrawLineEx({x1, y1}, {x2, y2}, thick, ToRaylib(Faded(color)));
}

void RenderContext::DrawCircle(float x, float y, float radius, Color color) {
    DrawCircleV({x, y}, radius, ToRaylib(Faded(color)));
}

void RenderContext::DrawCircleLines(float x, float y, float radius, Color color) {
    DrawCircleLinesV({x, y}, radius, ToRaylib(Faded(color)));
}

void RenderContext::DrawEllipse(float centerX, float centerY, float radiusH, float radiusV, Color color) {
    ::DrawEllipse((int)centerX, (int)centerY, radiusH, radiusV, ToRaylib(Faded(color)));
}

void RenderContext::DrawEllipseLines(float centerX, float centerY, float radiusH, float radiusV, Color color) {
    ::DrawEllipseLines((int)centerX, (int)centerY, radiusH, radiusV, ToRaylib(Faded(color)));
}

void RenderContext::DrawText(const char* text, float x, float y, int fontSize, Color color) {
    ::DrawText(text, (int)x, (int)y, fontSize, ToRaylib(Faded(color)));
}

// Fonts, loaded once (on the GL thread) at a large base size so they scale down cleanly. A
// path with a folder ("Fonts/EnchantedLand-Regular.ttf") is a project font asset; a bare name
// is an engine font in Assets/Fonts. One that fails to load is remembered as missing and falls
// back to the default font.
// Process-wide because MeasureText is static (scripts lay out text with no context); emptied by
// ReleaseFonts before the window that owns their textures closes.
static std::unordered_map<std::string, ::Font> fonts;

static const ::Font* FindFont(const std::string& name) {
    if (name.empty()) return nullptr;
    auto it = fonts.find(name);
    if (it == fonts.end()) {
        ::Font font{};
        const bool projectFont = name.find('/') != std::string::npos;
        const Path base = projectFont ? Path(name) : Path("Fonts/" + name, PathRoot::Engine);
        for (const char* ext : {"", ".ttf", ".otf"}) {
            const Path path(base.GetRelativePath() + ext, base.GetRoot());
            if (!FileExists(path))
                continue;
            font = ::LoadFontEx(path.c_str(), 96, nullptr, 0);
            if (font.texture.id != 0) {
                ::GenTextureMipmaps(&font.texture);
                ::SetTextureFilter(font.texture, TEXTURE_FILTER_TRILINEAR);
                break;
            }
        }
        if (font.texture.id == 0) {
            LOG_WARNINGF("RenderContext", "Font '%s' not found or failed to load (looked for %s); using the default font",
                         name.c_str(), base.c_str());
        }
        it = fonts.emplace(name, font).first;
    }
    return it->second.texture.id != 0 ? &it->second : nullptr;
}

void RenderContext::ReleaseFonts() {
    for (auto& [name, font] : fonts) {
        if (font.texture.id != 0) ::UnloadFont(font);
    }
    fonts.clear();
}

static float FontSpacing(int fontSize) { return fontSize / 10.0f; }

void RenderContext::DrawText(const char* text, float x, float y, int fontSize, Color color, const std::string& font) {
    const ::Font* f = FindFont(font);
    if (!f) { DrawText(text, x, y, fontSize, color); return; }
    ::DrawTextEx(*f, text, ::Vector2{x, y}, (float)fontSize, FontSpacing(fontSize), ToRaylib(Faded(color)));
}

float RenderContext::MeasureText(const char* text, int fontSize, const std::string& font) {
    const ::Font* f = FindFont(font);
    if (!f) return (float)::MeasureText(text, fontSize);
    return ::MeasureTextEx(*f, text, (float)fontSize, FontSpacing(fontSize)).x;
}

void RenderContext::DrawTexturePro(const Texture& texture, Rectangle source, Rectangle dest, Vector2 origin, float rotation, Color tint) {
    ::DrawTexturePro(ToRaylib(texture), ToRaylib(source), ToRaylib(dest), ToRaylib(origin), rotation, ToRaylib(Faded(tint)));
}

void RenderContext::DrawTriangleList(const std::vector<Vector2>& triangleVerts, Color color) {
    ::Color rlColor = ToRaylib(Faded(color));
    for (size_t i = 0; i + 2 < triangleVerts.size(); i += 3) {
        ::DrawTriangle(ToRaylib(triangleVerts[i]), ToRaylib(triangleVerts[i + 1]),
                       ToRaylib(triangleVerts[i + 2]), rlColor);
    }
}

void RenderContext::DrawFramebuffer(const Framebuffer& fb, Rectangle dest, Color tint) {
    ::Rectangle src{0, 0, (float)fb.Width(), -(float)fb.Height()};
    ::DrawTexturePro(ToRaylibColorTexture(fb), src, ToRaylib(dest), ::Vector2{0, 0}, 0.0f, ToRaylib(tint));
}

void RenderContext::DrawParticles(const ParticleEmitter& emitter, const std::vector<Particle>& particles, const Texture& texture,
                                  Vector3 right, Vector3 up) {
    if (particles.empty()) return;

    rlDrawRenderBatchActive();  // rlBegin drops the texture if the batch held another kind of shape
    PushMatrix();
    rlLoadIdentity();
    PushBlendMode(emitter.blend);
    rlSetTexture(texture.id);
    rlBegin(RL_QUADS);
    for (const Particle& p : particles) {
        const float life = p.age / p.lifetime;
        const float half = emitter.SizeAt(life) * 0.5f;
        const Color color = emitter.ColorAt(life);
        const Vector3 r{right.x * half, right.y * half, right.z * half};
        const Vector3 u{up.x * half, up.y * half, up.z * half};
        auto corner = [&](float x, float y) {
            rlTexCoord2f(x * 0.5f + 0.5f, 0.5f - y * 0.5f);
            rlVertex3f(p.position.x + r.x * x + u.x * y, p.position.y + r.y * x + u.y * y, p.position.z + r.z * x + u.z * y);
        };
        rlColor4ub(color.r, color.g, color.b, color.a);
        corner(-1, 1);
        corner(-1, -1);
        corner(1, -1);
        corner(1, 1);
    }
    rlEnd();
    rlSetTexture(0);
    PopBlendMode();
    PopMatrix();
}

void RenderContext::BeginRenderTarget(const Framebuffer& target) {
    ::BeginTextureMode(ToRaylib(target));
}

void RenderContext::EndRenderTarget() {
    ::EndTextureMode();
}

void RenderContext::DrawShaderQuad(Rectangle dest, const Texture* texture, Color tint) {
    float left = dest.x, top = dest.y;
    float right = dest.x + dest.width, bottom = dest.y + dest.height;
    const Vector2 corners[4] = { {left, top}, {left, bottom}, {right, bottom}, {right, top} };
    DrawShaderQuad(corners, texture, tint);
}

void RenderContext::DrawShaderQuad(const Vector2 (&corners)[4], const Texture* texture, Color tint) {
    unsigned int textureId = (texture && texture->id != 0) ? texture->id : rlGetTextureIdDefault();
    tint = Faded(tint);

    rlSetTexture(textureId);
    rlBegin(RL_QUADS);
    rlColor4ub(tint.r, tint.g, tint.b, tint.a);
    rlNormal3f(0.0f, 0.0f, 1.0f);
    rlTexCoord2f(0.0f, 0.0f); rlVertex2f(corners[0].x, corners[0].y);
    rlTexCoord2f(0.0f, 1.0f); rlVertex2f(corners[1].x, corners[1].y);
    rlTexCoord2f(1.0f, 1.0f); rlVertex2f(corners[2].x, corners[2].y);
    rlTexCoord2f(1.0f, 0.0f); rlVertex2f(corners[3].x, corners[3].y);
    rlEnd();
    rlSetTexture(0);
}

void RenderContext::ClearTarget(Color color) {
    ::ClearBackground(ToRaylib(color));
}

void RenderContext::PushShader(const Shader& shader) {
    _shaderStack.push_back(&shader);
    if (const void* handle = shader.NativeHandle()) {
        ::BeginShaderMode(*static_cast<const ::Shader*>(handle));
    }
}

void RenderContext::PopShader() {
    if (!_shaderStack.empty()) _shaderStack.pop_back();
    if (!_shaderStack.empty()) {
        if (const void* handle = _shaderStack.back()->NativeHandle()) {
            ::BeginShaderMode(*static_cast<const ::Shader*>(handle));
            return;
        }
    }
    ::EndShaderMode();
}

} // namespace Elysium
