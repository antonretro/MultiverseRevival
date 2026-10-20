#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

struct SDL_Renderer;

namespace mvr {

class TextureCache;
struct SpriteSheet;
struct ResolvedTheme;

// A level's background: parallax layers (BgLayerDefinition, images Layer<Name>.png) and ground decorations
// (BgObjectSetDefinition patterns, frames from Background.sprite), both from the style's GameThemeDefinitions.
class Backdrop {
public:
    using SheetFn = std::function<const SpriteSheet*(const std::string& name)>;
    using SolidFn = std::function<bool(int tx, int ty)>;

    // defs = ThemeSettings::definitions(); level size in tiles; solid(tx, ty) = tile blocks (for ground height).
    void load(const nlohmann::json& defs, const ResolvedTheme& theme, int widthTiles, int heightTiles,
              const SolidFn& solid, const SheetFn& sheet);
    void drawLayers(SDL_Renderer* r, TextureCache& tex, int camX, int camY, uint64_t tick) const;
    void drawDecorations(SDL_Renderer* r, TextureCache& tex, int camX, int camY) const;

    struct Layer {
        std::string name;
        float ratioX = 0.33f, ratioY = 0.33f, autoX = 0, autoY = 0;
        int fixedTo = 0;  // 0 none, 1 bottom, 2 top (inferred from which layers use which)
    };
    struct Decoration { int frame; int x, y; };  // pixels: frame's offset point (bottom-centre)
    const std::vector<Layer>& layers() const { return layers_; }
    const std::vector<Decoration>& decorations() const { return decorations_; }

private:
    std::vector<Layer> layers_;
    std::vector<Decoration> decorations_;
    const SpriteSheet* decoSheet_ = nullptr;
    SheetFn sheet_;
    int levelW_ = 0, levelH_ = 0;  // pixels
};

}  // namespace mvr
