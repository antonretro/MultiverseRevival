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
    // slide: how much of their own scroll speed the layers keep (a sky picture behind a 3D world: nearly none, it is the farthest thing).
    // front: only the layers in front of the level (a flat 3D world's nearest flowers), else only those behind it.
    void drawLayers(SDL_Renderer* r, TextureCache& tex, double camX, double camY, uint64_t tick, uint32_t tint = 0xFFFFFF, bool front = false, double slide = 1.0) const;
    // Ours: a live 3D world (Backdrop3D) as flat pictures, one for each of its scroll speeds, for the consoles and for a PC that does
    // not draw the 3D (<style>/Backdrop3D/<Theme>.layers.json, tools/wonder/bake_layers.cpp). Replaces the theme's own layers.
    bool useFlat(const nlohmann::json& file);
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
        bool fill = false, front = false;  // useFlat: the sky, stretched over the screen / drawn over the level
    };
    // x = centre, y = bottom (pixels); tx / ty / width: its tiles (row ty, columns tx .. tx + width - 1); ground: Placement 1,
    // which needs plain ground (0x79) on every one of those cells.
    struct Decoration { std::string anim; int x, y; int tx = 0, ty = 0, width = 1; bool ground = false; };
    const std::vector<Layer>& layers() const { return layers_; }
    // The colour behind the HUD (A-139, ours): the back-most layer picture's most common colour over its upper half when that
    // half is mostly opaque (a picture sky, e.g. SML1's cream), else `fallback` (ThemeSettings ColorSky). 0xRRGGBB.
    unsigned topColour(const TextureCache& tex, unsigned fallback) const;
    const std::vector<std::string>& missingLayers() const { return missing_; }  // layers with no picture (not drawn)
    // Every place the theme's pattern puts a decoration (load). Which of them show is decided live (shown()): the ground
    // rule reads the tiles as they are NOW, so deleting or changing the ground under one removes it at once, in the
    // editor, the play-test and after an undo (Anthony, ship 62: "if you delete the stuff underneath them, they should
    // also be deleted").
    const std::vector<Decoration>& decorations() const { return decorations_; }
    // ours: the level can turn decorations off or hide single ones (LevelViewer: MVRThemeDecorations / MVRHiddenDecorations).
    using ShowFn = std::function<bool(int tx, int ty)>;
    void setShowFn(ShowFn f) { show_ = std::move(f); }
    bool shown(const Decoration& d) const;
    int shownCount() const;
    // The shown decoration whose picture covers world pixel (px, py), -1 none (the editor's eraser hides it).
    int decorationAt(int px, int py) const;

private:
    std::vector<Layer> layers_;
    std::vector<std::string> missing_;
    std::vector<Decoration> decorations_;
    TileFn tileAt_;
    ShowFn show_;
    const SpriteSheet* decoSheet_ = nullptr;
    int levelW_ = 0, levelH_ = 0;  // pixels
};

}  // namespace mvr
