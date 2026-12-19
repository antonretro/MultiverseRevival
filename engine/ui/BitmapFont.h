#pragma once
#include <string>
#include <string_view>
#include <vector>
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
    // How text stands off what is behind it (ours, 1.0 Beta 4; one switch per call site):
    //   Plain   - just the glyphs (text inside solid panels and windows).
    //   Shadow  - the original 1 px down-right shadow in kShadowArgb.
    //   Outline - a solid 1 px black outline in all 8 directions, for text over the game world (title, HUD, intro
    //             card, world map, in-level messages): readable on white clouds and busy tiles alike. Drawn from a
    //             cached outline atlas (one per font sheet and renderer), so it costs one extra copy per glyph.
    // All offsets are in UI units, so at the final scale they are whole pixels (the UI scale is an integer).
    enum class Style { Plain, Shadow, Outline };
    // Options > Text outline (ours): off draws Style::Outline as Style::Shadow, and drawFrameOutline draws nothing.
    static void setOutlineEnabled(bool on);
    static bool outlineEnabled();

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
    // `outlineArgb`: the Outline style's colour (its alpha follows the text's); black unless a caller matches other art
    // (a style's HUD words outlined like its own digits, Beta 6.5 row 160).
    void draw(SDL_Renderer* r, TextureCache& tex, std::string_view text, int x, int y, unsigned argb, Align align,
              Style style, unsigned outlineArgb = kOutlineArgb) const;
    static constexpr unsigned kOutlineArgb = 0xFF000000;
    // A fractional offset (drawing units) for the glyphs of the following draws, so world text moves at sub-pixel positions
    // like sprites, or retain a whole pixel after scaling up a label. Set before a world text draw and put back to 0, 0 after.
    static void setSubpixel(double x, double y);

    // Text is UTF-8; code points up to U+00FF map straight to frames (Latin-1), anything
    // else becomes '?'. Plain ASCII passes through unchanged.
    static unsigned nextCode(std::string_view text, size_t& i);

    // World languages (ours): with a Unicode pixel font set (Unifont, an OTF with 64 units per em = pixel-exact at 16 px), a
    // line that is real multi-byte UTF-8 is decoded, shaped and put in display order (engine/ui/TextShape.h): ASCII and
    // button glyphs still come from Font.png, every other character from Unifont at its 16 px drawn into the 8-unit line
    // (crisp at UI scale 2+). Lines without multi-byte UTF-8 keep the old Latin-1 frame codes (icons in 128-255).
    static void setUnicodeFont(const std::string& path);
    static bool unicodeReady();

private:
    // A code from a Unicode line drawn by the Unicode font (flag + code point).
    static constexpr unsigned kUni = 0x40000000u;
    std::vector<unsigned> codes(std::string_view line) const;
    static unsigned remap(unsigned code) { return code == '$' ? 3u : code; }
    int lineWidth(std::string_view line) const;
    void drawRun(SDL_Renderer* r, TextureCache& tex, std::string_view text, int x, int y, unsigned argb,
                 Align align) const;
    // The outline pass: each glyph's 1 px dilation from the outline atlas, tinted `argb`. False if the atlas could
    // not be made (no render targets): the caller then draws the run at the 8 offsets instead.
    bool drawOutlineRun(SDL_Renderer* r, TextureCache& tex, std::string_view text, int x, int y, unsigned argb,
                        Align align) const;

    SpriteSheet sheet_;
    bool proportional_ = true;
};

// Sets an SDL texture's colour + alpha modulation from 0xAARRGGBB (alpha 0 = opaque).
void setTextureTint(SDL_Texture* t, unsigned argb);

// The 1 px outline of sprite frame `index` of `sheet` (laid out by `frames`), tinted `argb`, for a frame drawn with its
// top-left at (x, y): the same cached outline atlas BitmapFont::Style::Outline uses (one per sheet and renderer).
// Draw it before the frame itself. False when no atlas could be made (no render targets).
bool drawFrameOutline(SDL_Renderer* r, SDL_Texture* sheet, const std::vector<SpriteFrame>& frames, size_t index, int x,
                      int y, unsigned argb = 0xFF000000);

}  // namespace mvr
