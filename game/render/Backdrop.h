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

// A level's background, from the style's GameThemeDefinitions (v8.3; addresses are Demo 2.1):
//  - parallax layers: the theme's "Layers" list of BgLayerDefinition names, image Layer<Name> (FUN_0060ff50),
//    drawn back to front in list order (FUN_00583ba0) by FUN_006102d0;
//  - ground decorations: the theme's "Background" BgObjectSetDefinition, frames from Background.sprite,
//    placed by FUN_00614eb0 and drawn after the layers.
// Neither can be changed per level (only "Theme"/"ThemeSet" are read from levels).
class Backdrop {
public:
    using SheetFn = std::function<const SpriteSheet*(const std::string& name)>;
    using TileFn = std::function<int(int tx, int ty)>;  // logical tile id as stored in the level
    using ImageFn = std::function<bool(const std::string& image)>;  // does Resources/.../<image>.png exist
    // Layer picture for BgLayer <name>: sets sheet (Layer<name>.sprite) or image (FarBackground<name>), false if none.
    using LayerFn = std::function<bool(const std::string& name, const SpriteSheet*& sheet, std::string& image)>;

    void load(const nlohmann::json& defs, const ResolvedTheme& theme, int widthTiles, int heightTiles,
              const TileFn& tileAt, const SheetFn& sheet, const ImageFn& imageExists = {}, const LayerFn& layer = {});
    // camX / camY: the drawn camera (whole pixels when pixel-perfect, the exact float camera when free).
    // tint: 0xRRGGBB colour modulation of the pictures (Environment 3 / 4 / 5 darken the backdrop this way); white = none.
    void drawLayers(SDL_Renderer* r, TextureCache& tex, double camX, double camY, uint64_t tick, uint32_t tint = 0xFFFFFF) const;
    void drawDecorations(SDL_Renderer* r, TextureCache& tex, int camX, int camY, uint64_t tick, uint32_t tint = 0xFFFFFF) const;

    // FixedTo enum strings from the exe (PTR_00c9ce54).
    enum FixedTo { TopAndBottom = 0, Bottom = 1, BottomRepeat = 2, Slide2019 = 100 };  // Slide2019: ours, see .cpp
    struct Layer {
        std::string name;
        const SpriteSheet* sheet = nullptr;  // Layer<Name>.sprite (null: whole image <imageName>.png)
        std::string imageName;
        float ratioX = 0.33f, ratioY = 0.33f;
        float autoX = 0, autoY = 0;  // pixels per frame
        int fixedTo = Bottom;
    };
    struct Decoration { std::string anim; int x, y; };  // x = centre, y = bottom (pixels)
    const std::vector<Layer>& layers() const { return layers_; }
    const std::vector<std::string>& missingLayers() const { return missing_; }  // layers with no picture (not drawn)
    const std::vector<Decoration>& decorations() const { return decorations_; }

private:
    std::vector<Layer> layers_;
    std::vector<std::string> missing_;
    std::vector<Decoration> decorations_;
    const SpriteSheet* decoSheet_ = nullptr;
    int levelW_ = 0, levelH_ = 0;  // pixels
};

}  // namespace mvr
