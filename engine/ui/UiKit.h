#pragma once
#include <string>
#include <vector>
#include "engine/assets/Sprite.h"
#include "engine/ui/BitmapFont.h"

struct SDL_Renderer;

namespace mvr {

class TextureCache;

// Small menu kit shared by the game menus and (later) the in-app editor, drawn with the
// original "UIElement" sheet (Resources/Sprite/UIElement.sprite, 184 frames on a 512x512 PNG)
// and the game font. Everything is navigable with directions + confirm/cancel, so keyboard,
// gamepad and touch front-ends only have to fill UiInput; pointers can use UiMenu::hit().
// Colours are 0xAARRGGBB throughout, like the original (alpha 0 is treated as opaque).

// One frame of menu input, edge-triggered (true only on the frame the key went down).
struct UiInput {
    bool up = false, down = false, left = false, right = false;
    bool confirm = false, cancel = false;
    bool any = false;  // any key or button at all ("PRESS ANY KEY TO START")
    bool prevTab = false, nextTab = false;  // L / R shoulder, Q / E, PgUp / PgDn: tabbed screens (ours, D1)
};

struct UiRect {
    int x = 0, y = 0, w = 0, h = 0;
    bool contains(int px, int py) const { return px >= x && py >= y && px < x + w && py < y + h; }
};

// The original's box types ("BoxType" on UIList / UIScrollForm: 0 fill, 1 rounded, 2..5 = the
// four 9-slice styles). All UIElement art is white or pre-coloured and multiplied by the tint.
// Original: fill FUN_0054BD30 (frame 4 scaled), rounded FUN_0054BE50 (corners 0..3 + frame 4),
//   9-slice FUN_0054C210 (TL,T,TR,L,C,R,BL,B,BR; 8 px corners, edges stretched) — 2019 build.
// Status: confirmed. Which style each game screen picks is not traced yet.
enum class PanelStyle {
    Fill = 0,     // frame 4 stretched — the plain translucent boxes
    Rounded = 1,  // frames 0..3 corners (8x8) + frame 4
    Brown = 2,    // 9-slice frames 11..19: brown fill, white rim
    Block = 3,    // 9-slice frames 20..28: riveted orange block
    Raised = 4,   // 9-slice frames 29..37: brown with a dark drop shadow
    Navy = 5,     // 9-slice frames 38..46: navy fill, white rim
    Small = 6,    // frames 5..8 (7x7 corners) + 9 (1x1) — tooltip shape; not traced, placed by eye
};

constexpr int kUiIconSize = 24;  // every icon frame on UIElement is 24x24
// Icon buttons come in triples: base = normal (dark), base+1 = focused (orange), base+2 =
// disabled (grey). Status: frames confirmed from the sheet, meanings placed by eye.
namespace UiIcon {
constexpr int Back = 48, Play = 51, Delete = 54, Retry = 57, Like = 60, Comment = 63, More = 84,
              Trophy = 87, Help = 90, Skip = 93, Search = 96, Filter = 102, Music = 105, Info = 178,
              Lock = 181;
}

// Original default colours (0xAARRGGBB). Status: confirmed in UIPanel / UIList / UIRectangle /
// UIPopup / UIButton / UIText constructors (2019 build) unless marked.
namespace UiColor {
constexpr unsigned Panel = 0xD0000000;      // UIPanel background
constexpr unsigned List = 0xC0000000;       // UIList / UIScrollForm background, scrollbar track
constexpr unsigned Rectangle = 0xB0000000;  // UIRectangle
constexpr unsigned ButtonBox = 0xB0000000;  // UIButton "RenderBox"
constexpr unsigned PopupDim = 0x70000000;   // UIPopup screen dim
constexpr unsigned ScrollThumb = 0xC0FFFFFF;
constexpr unsigned Text = 0xFFFFFFFF;
constexpr unsigned TextDisabled = 0xFF707070;  // UIText disabled colour
constexpr unsigned TextSecondary = 0xFFC0C0C0; // b55: secondary text, ~75% white (AA on the dark panels)
constexpr unsigned TextFocus = 0xFFFFD800;     // placed by eye: the focus look is not traced
}

// Draw helpers bound to one UIElement sheet + font + texture cache.
class UiSkin {
public:
    UiSkin(TextureCache& tex, SpriteSheet elements, BitmapFont font);
    // Loads UIElement.sprite and FontPP.sprite from Resources/Sprite. Throws on failure.
    static UiSkin load(TextureCache& tex, const std::string& spriteDir);

    const BitmapFont& font() const { return font_; }
    TextureCache& textures() const { return tex_; }
    // HD skin (a style pack's UIElement@2x.png; the texture cache needs setHd(true)): panels draw from the @2x sheet, smoothly.
    void setHd(bool on) { hd_ = on; }

    void panel(SDL_Renderer* r, UiRect rc, PanelStyle style, unsigned argb = 0xFFFFFFFF) const;
    void frame(SDL_Renderer* r, int index, int x, int y, unsigned argb = 0xFFFFFFFF) const;
    void icon(SDL_Renderer* r, int base, int x, int y, bool focused, bool enabled = true) const;
    void text(SDL_Renderer* r, std::string_view s, int x, int y, unsigned argb = UiColor::Text,
              BitmapFont::Align a = BitmapFont::Align::Left, bool shadow = true) const;
    // Text over the game world (title, HUD, intro card, world map): BitmapFont::Style::Outline. Plain / Shadow too.
    void text(SDL_Renderer* r, std::string_view s, int x, int y, unsigned argb, BitmapFont::Align a,
              BitmapFont::Style style) const;
    // Translucent full-screen dim behind pop-ups (the whole UI canvas, whatever the viewport).
    void dim(SDL_Renderer* r, int w, int h, unsigned argb = UiColor::PopupDim) const;
    // Vertical scrollbar: 8 px track at x+1, thumb at least 16 px tall.
    // Original: UIList.c:640-667 (2019 build). Status: confirmed.
    void scrollbar(SDL_Renderer* r, UiRect area, int first, int visible, int total) const;

private:
    bool hd_ = false;
    void piece(SDL_Renderer* r, int index, int x, int y, int w, int h) const;

    TextureCache& tex_;
    SpriteSheet sheet_;
    BitmapFont font_;
};

struct UiButton {
    std::string label;
    UiRect rect;       // where the menu lays it out (set by UiMenu::layout*)
    int icon = -1;     // UiIcon base, or -1 for a text button
    bool enabled = true;
};

// A list or grid of buttons with one focused item.
// Original: UIContainer::vfunction19 / vfunction20 step to the previous / next child that takes
//   focus, wrapping, and play "MenuTok"; confirming plays "MenuTak" (2019 build). Status:
//   confirmed for the stepping; sounds are left to the caller (Event::Moved / Activated).
class UiMenu {
public:
    enum class Event { None, Moved, Activated, Cancelled };

    std::vector<UiButton> items;
    int columns = 1;  // 1 = vertical list; >1 = grid, row-major
    bool wrap = true;

    void add(std::string label, int icon = -1, bool enabled = true);
    // Lays items out top-down from (x, y), each w x h with `gap` between, in `columns` columns.
    void layout(int x, int y, int w, int h, int gap = 2);
    // Centres a column of buttons, as wide as the widest label + padding, around (cx, top).
    void layoutCentered(const BitmapFont& font, int cx, int top, int h = 12, int gap = 10, int padX = 8);

    int focus() const { return focus_; }
    void setFocus(int i);
    Event update(const UiInput& in);
    // Pointer support: index of the enabled button under (px, py) or -1.
    int hit(int px, int py) const;
    // Text buttons use the original UIButton box (frame 9, 0xB0000000, 4 px larger than the
    // button). Focus: yellow label + '>' cursor — placed by eye, the original look is untraced.
    void draw(SDL_Renderer* r, const UiSkin& skin) const;

    UiRect bounds() const;

private:
    void step(int delta);
    int focus_ = 0;
};

// A framed window with a title plate, for pause / options pop-ups. Status: placed by eye.
void drawWindow(SDL_Renderer* r, const UiSkin& skin, UiRect rc, std::string_view title);

}  // namespace mvr
