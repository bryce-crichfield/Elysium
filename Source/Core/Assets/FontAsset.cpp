#include "Core/Assets/FontAsset.h"
#include "Core/Asset.h"
#include "Core/FileSystem.h"
#include "Core/Log.h"
#include "raylib.h"

namespace Elysium {

struct FontAsset::Native {
    ::Font font{};
};

FontAsset::FontAsset(Path path) : AssetBase(std::move(path)) {}
FontAsset::~FontAsset() = default;

bool FontAsset::Load() {
    // An image font (.fnt) names its atlas by path, so raylib has to load it itself.
    const std::string extension = GetPath().GetExtension();
    ::Font font{};
    if (extension == ".ttf" || extension == ".otf") {
        if (auto bytes = ReadFile(GetPath())) {
            font = ::LoadFontFromMemory(extension.c_str(), reinterpret_cast<const unsigned char*>(bytes->data()),
                                        static_cast<int>(bytes->size()), 32, nullptr, 0);
        }
    } else {
        font = ::LoadFont(GetPath().c_str());
    }
    if (font.texture.id == 0) {
        LOG_ERRORF("FontAsset", "Failed to load font: %s", GetPath().c_str());
        return false;
    }

    native_ = std::make_unique<Native>();
    native_->font = font;
    font_ = Font{font.texture.id, font.baseSize, font.glyphCount};
    SetLoaded(true);
    LOG_INFO("FontAsset", "Font loaded successfully");
    return true;
}

void FontAsset::Unload() {
    if (IsLoaded() && native_) {
        ::UnloadFont(native_->font);
        SetLoaded(false);
    }
    native_.reset();
}

REGISTER_ASSET_TYPE(Font, FontAsset);

}  // namespace Elysium
