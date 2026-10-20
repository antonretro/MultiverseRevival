#pragma once
#include <string>
#include <string_view>
#include "engine/assets/Sprite.h"

struct SDL_Renderer;
struct SDL_Texture;

namespace mvr {

class TextureCache;

// The game's own pixel font on "Font.png" (Resources/Sprite, 128x128, white glyphs).
//   Fixed pitch:  the "Font" sprite — a 16x16 grid of 8x8 cells, one per character code,
//                 advance 8 px. The 2019 build loads it as L"Font" (_global.c:81937); Demo 2.1
//                 ships no Font.sprite, so the grid is built here.
//   Proportional: "FontPP.sprite" (256 frames on Font.png, Rects trimmed to the ink: space 6,
//                 'i' 4, 'M' 7), advance = Rect width + 1.
// Original: RenderManager::vfunction19 @ 0x0054AAE0 (draw), vfunction22 @ 0x005498A0 (measure),
//   v5.22 / 2019 build. Wrappers: vtable +0x4C fixed, +0x50 proportional.
// Status: confirmed — advance (w*scale + 1, the +1 not scaled; fixed 8*scale), line height 8,
//   '$' drawn as code 3 (the coin glyph), '\n' new line, measured width includes the trailing
//   +1, shadow at (+1,+1) in 0x90000000. No alignment in the renderer: UIText centres itself.
class BitmapFont {
public:
    enum class Align { Left, Center, Right };

    static constexpr int kCell = 8;
    static constexpr unsigned kShadowArgb = 0x90000000;  // confirmed, RenderManager::vfunction19

    BitmapFont() = default;
    // `sheet` is FontPP (proportional) or an empty sheet for the fixed-pitch grid.
    BitmapFont(SpriteSheet sheet, bool proportional, std::string image = "Font");
    // Loads "<spriteDir>/FontPP.sprite" (proportional) or builds the fixed 8x8 grid.
    static BitmapFont load(const std::string& spriteDir, bool proportional = true);
    static BitmapFont fixedGrid(std::string image = "Font");

    bool loaded() const { return !sheet_.frames.empty(); }
    bool proportional() const { return proportional_; }
    const std::string& image() const { return sheet_.image; }
    // Frame for a character code (0..255), nullptr if none. '$' maps to the coin, code 3.
    const SpriteFrame* glyph(unsigned code) const;
    // Pixels the pen moves after this character.
    int advance(unsigned code) const;
    // Width of the widest line as the original measures it (sum of advances, so it includes
    // the trailing +1 in proportional mode). '\n' starts a new line.
    int textWidth(std::string_view text) const;
    int textHeight(std::string_view text) const;
    int lineHeight() const { return kCell; }

    // Draws text with its top-left (Left), top-centre (Center) or top-right (Right) at (x, y).
    // The sheet is white; `argb` tints it (0xAARRGGBB, alpha 0 is treated as opaque).
    // `shadow` adds the original 1 px down-right shadow first.
    void draw(SDL_Renderer* r, TextureCache& tex, std::string_view text, int x, int y,
              unsigned argb = 0xFFFFFFFF, Align align = Align::Left, bool shadow = false) const;

    // Text is UTF-8; code points up to U+00FF map straight to frames (Latin-1), anything
    // else becomes '?'. Plain ASCII passes through unchanged.
    static unsigned nextCode(std::string_view text, size_t& i);

private:
    static unsigned remap(unsigned code) { return code == '$' ? 3u : code; }
    int lineWidth(std::string_view line) const;
    void drawRun(SDL_Renderer* r, TextureCache& tex, std::string_view text, int x, int y, unsigned argb,
                 Align align) const;

    SpriteSheet sheet_;
    bool proportional_ = true;
};

// Sets an SDL texture's colour + alpha modulation from 0xAARRGGBB (alpha 0 = opaque).
void setTextureTint(SDL_Texture* t, unsigned argb);

}  // namespace mvr
