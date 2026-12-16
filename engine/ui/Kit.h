#pragma once
#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>
#include "engine/ui/Anim.h"
#include "engine/ui/BitmapFont.h"

struct SDL_Renderer;
struct SDL_Texture;

namespace mvr {

class TrueTypeFont;
class UiSkin;
class TextureCache;

// The shared UI kit (D1, ours): the design system in docs/ui_design_system.md drawn with SDL2's renderer.
// Mockups: site/mockups/ (mockup.css + juice.js hold the reference values).
//
// Units: everything is in design units (u). One u is one pixel of the 416x240 game screen; begin() sets the render
// scale so that 240 u fill the output height (3 px per u at 720p, 4.5 at 1080p, 1 on the 3DS's 400x240). Shapes are
// anti-aliased triangle meshes (SDL_RenderGeometry), so rounded corners and soft shadows stay smooth at any scale.
// Below 2 px per u the kit is in "pixel" mode: text uses the game's BitmapFont and shadows are single hard rects.
// Colours are 0xAARRGGBB (alpha 0 is transparent here, unlike UiSkin).
namespace kit {

using Argb = uint32_t;
constexpr Argb argb(uint32_t rgb, uint8_t a = 0xFF) { return (static_cast<uint32_t>(a) << 24) | (rgb & 0xFFFFFF); }
Argb withAlpha(Argb c, float a);  // multiplies the colour's alpha
Argb mix(Argb a, Argb b, float t);

struct FRect {
    float x = 0, y = 0, w = 0, h = 0;
    bool contains(float px, float py) const { return px >= x && py >= y && px < x + w && py < y + h; }
    FRect inset(float d) const { return {x + d, y + d, w - 2 * d, h - 2 * d}; }
    FRect inset(float dx, float dy) const { return {x + dx, y + dy, w - 2 * dx, h - 2 * dy}; }
    FRect moved(float dx, float dy) const { return {x + dx, y + dy, w, h}; }
    FRect scaled(float s) const { return {x + w * (1 - s) / 2, y + h * (1 - s) / 2, w * s, h * s}; }
    float r() const { return x + w; }
    float b() const { return y + h; }
    float cx() const { return x + w / 2; }
    float cy() const { return y + h / 2; }
};

// ---------------------------------------------------------------- tokens (section 1)

// Every colour the kit draws with comes from this one table (no widget hard-codes a colour), so a whole theme can be
// swapped at runtime with setTheme(): today "Modern" (the AntonCut kit look); a "Classic" theme with neoarc's Demo 2.1
// menu colours (1.0 list D15) drops in as another Look. Content art drawn by screens (preview scenes) is not themed.
struct Look {
    Argb bg, panel, panelAlt, window, border, rim, button, hover, press;
    Argb text, textDim, textSoft, textBright, icon, iconOff;
    Argb accent, accentText, focus, ok, warn, danger, scrim, bracket;
    Argb shadow;               // drop shadows (alpha is set by the elevation)
    Argb buttonTop, hoverTop;  // icon-button gradient tops (rest / hover)
    Argb knob;                 // switch and slider knobs
    Argb bubble, bubbleInk;    // tooltip bubble fill and its text / outline
    Argb inkDark, inkLight;    // the two accentText candidates (section 1.4)
    Argb shadowAlpha;          // 0..255: 0 = a flat theme (no soft shadows), 255 = full
};
// The AntonCut dark theme ("Modern") with the fallback accent (AntonCut Red).
Look baseLook();
// The theme behind the accent / tint derivation; cross-fades like setStyle. Default baseLook().
void setTheme(const Look& base);
const Look& theme();
// Shapes (design pass): the other half of the skin. Modern (default) = everything you press is a pill, icon buttons
// are circles, focus is a thin accent ring. A "Classic" menu look (neoarc's boxes) sets square corners here and its
// colours through setTheme(), so widgets never hard-code a shape.
struct Shapes {
    bool pills = true;         // buttons, tabs, choices, the Back: round ends (false: rSmall corners)
    bool roundIcons = true;    // icon buttons are circles (false: rCard squares)
    float focusLift = 1.03f;   // the focused button's scale
    bool squareWindows = false;  // Classic box style: windows, header strips and rims have square corners (Anthony)
};
const Shapes& shapes();
void setShapes(const Shapes& s);
// Options > Menu look: Classic (Beta 7): the original Demo 2.1 menu look on every kit menu, one switch. On: the classic
// colours (classicLook: black translucent boxes, white text, gold focus, the 70 dim), square shapes, the game's pixel font
// (not for CJK / Arabic / Cyrillic), and windows, panels, header strips and buttons drawn with the skin's UIElement art
// (artPanel). Off: the theme and shapes from before come back. Needs setPixelFont's skin for the art (else colours only).
Look classicLook();
void setClassicMenus(bool on);
bool classicMenus();
// The skin's UIElement box (a PanelStyle number) filling rc, at a whole number of device pixels per art pixel, tinted
// (0xAARRGGBB, times the kit opacity). False when there is no skin.
bool artPanel(SDL_Renderer* r, FRect rc, int style, Argb tint = 0xFFFFFFFF);
// The corner radius of a pressable rect under the current shapes.
float pressR(const FRect& rc);
// The corner radius of a window / modal card under the current shapes: rWindow, or 0 with squareWindows.
float windowR();

// The current look (cross-fades over 240 ms after setStyle / setTheme; instant under Reduce motion).
const Look& look();

// Shape tokens (section 3), in u: 720p px / 3.
constexpr float rSmall = 4.0f / 3, rCard = 2, rWindow = 8.0f / 3;
// Spacing scale (section 0).
constexpr float sp1 = 2, sp2 = 4, sp3 = 8, sp4 = 12, sp5 = 16, sp6 = 24, sp7 = 32;

// Per-style accent (sections 1.3 / 1.4). styleSeed: the designer-picked seed for a style folder name (SMB, SMW,
// NSMBU, ...), 0 when the style has none. clampAccent: OKLCH lightness 0.55-0.75, chroma 0.10-0.25, then lightness
// is nudged until the accent reaches 3:1 on panel and bg and its text reaches 4.5:1.
uint32_t styleSeed(std::string_view style);
uint32_t clampAccent(uint32_t rgb);
uint32_t textOn(uint32_t accentRgb);  // 0xFFFFFF or 0x111114, whichever has more contrast
double contrast(uint32_t rgbA, uint32_t rgbB);  // WCAG 2.2 ratio, 1..21
// Options > Look > Accent: Follow style (0) or one of the fixed colours.
enum Accent { FollowStyle, AntonCutRed, AntonBlue, SmwGold, ArcadeOrange, StudioPurple, kAccentCount };
uint32_t accentRgb(int choice);  // 0 for FollowStyle
const char* accentName(int choice);
// Sets the style (and optional theme tint colour, 0 = none) and the accent choice; starts the cross-fade.
void setStyle(std::string_view style, uint32_t tintRgb = 0, int accentChoice = FollowStyle);
// Area colours (design pass 2026-12-01): each part of the game has its own accent, so its screens feel like one place.
// Adventure red, Levels pipe green, Stage pack sky blue, Challenge star purple, Editor ?-block gold, Options / Help
// blue. The area's colour replaces the style's accent; a colour the player picked in Options still wins. None = style.
enum class Area { None, Adventure, Levels, StagePack, Challenge, Editor, Options };
uint32_t areaRgb(Area a);
void setArea(Area a);
Area area();
// For a custom theme with no seed: its Color of Sky with chroma raised to 0.12 (step 1).
uint32_t seedFromSky(uint32_t skyRgb);
// Draws something of another screen in ITS area's colour, then puts the current look back (the closing menu's fade: it was
// drawn in the next screen's colour, so a blue menu flashed red as it faded out).
class AreaScope {
public:
    explicit AreaScope(Area a);
    ~AreaScope();
    AreaScope(const AreaScope&) = delete;
    AreaScope& operator=(const AreaScope&) = delete;

private:
    Area area_ = Area::None;
    std::string style_;
    uint32_t tint_ = 0;
    int accentChoice_ = FollowStyle;
    bool started_ = false;
};

// ---------------------------------------------------------------- canvas and text

struct Canvas {
    float w = 416, h = 240, scale = 1;  // design units, px per u
    bool pixel = true;                  // < 2 px per u: bitmap font, hard shadows
};
// Draw in design units over the whole output. Call end() to restore the previous scale and viewport.
Canvas begin(SDL_Renderer* r, int outW = 0, int outH = 0);  // size 0 = the target / output size
// The same at a given scale (px per u): the editor shell draws in its own UI units (ScreenLayout::uiScale).
Canvas beginScaled(SDL_Renderer* r, float scale);
void end(SDL_Renderer* r);
const Canvas& canvas();
// px per u for an output of outH pixels (at least 1).
float scaleFor(int outH);
// Options > UI size for the kit menus, a percentage (50..125, GameConfig "UiScalePercent"). The canvas is canvasHeight()
// units tall: 300 x 100 / percent, so 100% = 300 units (1080p: 3.6 px per unit, ~17 px body text) and 125% = 240, the
// menus' designed height and the most that fits. Outputs under 480 px tall (the 3DS, tiny windows) keep 240 whatever the
// size. The editor (beginScaled) has its own sizes.
void setUiPercent(int percent);
int uiPercent();
float canvasHeight(int outH);

// Fonts: the smooth UI face (regular + bold) and the game's pixel font. loadFonts finds Segoe UI on Windows or
// Resources/Font/ui.ttf; setPixelFont gives the BitmapFont + its textures.
void loadFonts(SDL_Renderer* r);
// Extra data folders whose Resources/Font/ (and Fonts/) are searched for optional header fonts (Mario / Mario Maker).
void setFontSearchDirs(std::vector<std::string> dirs);
// Header font choice (Options > Video > Font, Beta 5.1 row 46): 0 = Default, 1 = Mario (MARIO_Font_v3_Solid.otf),
// 2 = Mario Maker (MARIOMAKER.otf), 3 = Pixel (bitmap font).
void setHeaderFont(int style);
int headerFont();
// Frees the fonts' textures (UI text and icons). Call before the renderer is destroyed; loadFonts may run again after.
void shutdown();
void setPixelFont(const UiSkin* skin);
const UiSkin* pixelFont();  // the skin given to setPixelFont (nullptr = none): to restore it after borrowing the slot
void forcePixelText(bool on);  // tests / previews
// The smooth font is loaded (and not forced off): SmoothText can take effect.
bool smoothTextAvailable();
// While alive: text draws in the smooth font even on a pixel canvas (Beta 6 #29, Anthony: the dialogue text was "stuck in the
// grid mode" while its box drew smooth). Callers pick it only where a unit is 1.5+ device pixels (not the 3DS's 1:1 screen).
class SmoothText {
public:
    explicit SmoothText(bool on);
    ~SmoothText();
    SmoothText(const SmoothText&) = delete;
    SmoothText& operator=(const SmoothText&) = delete;
private:
    bool prev_;
};
// Options > Menu text (b55): 0 Auto, 1 HD (smooth font at any size), 2 Pixel (the game's bitmap font). Headers keep Header font.
void setMenuFont(int mode);
int menuFont();
enum class Weight { Regular, Bold, Heavy, Display };  // Segoe UI, Semibold, Bold, Black (menu headers)
using Align = BitmapFont::Align;
// The smallest text: glyphs are never drawn under `pxPerUnit` real pixels per unit of size (0 = off). The editor's
// Small UI sets Medium's scale so its text stays readable while the boxes shrink; lines keep their box height.
void setMinTextScale(float pxPerUnit);
float textW(std::string_view s, float size, Weight w = Weight::Regular);
float lineH(float size);
// (x, y) = top-left (Left), top-centre or top-right of the line box.
void text(SDL_Renderer* r, std::string_view s, float x, float y, float size, Argb c, Align a = Align::Left,
          Weight w = Weight::Regular);
// Vertically centred in [y, y + h].
void textMid(SDL_Renderer* r, std::string_view s, float x, float y, float h, float size, Argb c, Align a = Align::Left,
             Weight w = Weight::Regular);
// Letter-spaced caps (section headers: tracking 0.1 em).
void textSpaced(SDL_Renderer* r, std::string_view s, float x, float y, float size, Argb c, float trackingEm,
                Weight w = Weight::Bold);
float textSpacedW(std::string_view s, float size, float trackingEm, Weight w = Weight::Bold);
// Shortens with "..." to fit maxW.
std::string fit(std::string_view s, float size, float maxW, Weight w = Weight::Regular);

// A title that never clips (ours, 1.0 Beta 5): `size` shrinks down to size * minScale to fit one line in maxW; if it still does not,
// it wraps at word boundaries (a word longer than a line is cut) into at most maxLines lines at that smallest size, and the last
// resort ends the last line in "...". Every returned line is no wider than maxW. In the pixel font (size is ignored) the shrink
// step is skipped: it wraps, then ends in "...". Centre each line yourself: lines are plain text.
struct TitleFit {
    std::vector<std::string> lines;
    float size = 0;  // the size to draw every line at
};
TitleFit fitTitle(std::string_view text, float maxW, float size, Weight w = Weight::Bold, int maxLines = 2, float minScale = 0.6f);
// A short label that must stay readable in full (ability card names, Anthony row 39: "cut off with ..."): wraps at whole words into
// at most maxLines lines at `size` first, shrinking toward size * minScale only when the words still do not fit; fitTitle is the last
// resort. Draw it with textLines.
TitleFit fitLabel(std::string_view text, float maxW, float size, Weight w = Weight::Bold, int maxLines = 2, float minScale = 0.7f);
// The lines of a TitleFit, each centred on cx, the block vertically centred in [y, y + h].
void textLines(SDL_Renderer* r, const TitleFit& tf, float cx, float y, float h, Argb c, Weight w = Weight::Bold);

// ---------------------------------------------------------------- headers (Anthony, 2026-12-01: "a Mario looking font")
// The ONE header treatment, two flavours:
//  - In-game headlines (Stage Clear, Pause, the stage intro title, Game Over ...): the game's own Mario pixel font (the
//    skin's BitmapFont: Demo 2.1's Font / FontPP; no style ships a letter font, docs/hud_by_style.md), upper case, drawn
//    at a whole number of device pixels per font pixel (always crisp), with a dark 1-pixel outline and a drop shadow,
//    coloured per style: classic white (SMB ...), gold (SMW, Yoshi), one colour per letter (NSMB, Mario Maker-like).
//  - Menu headers (window titles, hub headers): displayText, the Display weight with a dark outline and a soft shadow.
// Ink: for a headline straight on a LIGHT page (no art or stripe behind it, e.g. the boot screen in a light UI theme):
// the theme's text colour with a light outline, as displayText draws dark text on light themes.
enum class HeadlineColours { Classic, Gold, Rainbow, Ink };
// Classic on a dark page, Ink on a light one (the page colour's luminance; the boot screen picks with it).
HeadlineColours headlineColoursOnPage(Argb page);
HeadlineColours headlineColoursFor(std::string_view style);  // from the style the kit follows (setStyle)
// Each theme's own letters (Anthony: headers "in each theme's own font"): the game hands the kit the fonts to try first,
// in order (the style's Sprite/Font.png, then its BaseTheme's; game/ui/HeadlineFonts). A character whose cell is empty
// in all of them uses the skin's font (Demo 2.1). An empty chain = the skin's font only.
struct HeadlineFont {
    const BitmapFont* font = nullptr;
    TextureCache* tex = nullptr;  // finds that font's image ("Font") in its own folder
    std::array<bool, 256> has{};  // the cell has pixels
    // Per cell: the first row with pixels and one past the last (0..8), so headline() centres the letters' ink, not the
    // 8-pixel cell (most fonts leave the bottom row empty, SML1's the top one too). Both 0 = unknown (rows 0..7 used).
    std::array<uint8_t, 256> inkTop{}, inkBottom{};
};
void setHeadlineFonts(std::vector<HeadlineFont> chain);
// `height` is the wanted letter height in u (8 font pixels); it shrinks to whole steps until the line fits `maxW` u
// (0 = no limit). Centred on (cx, cy). Without a pixel font it falls back to displayText. Returns the width used (u).
float headline(SDL_Renderer* r, std::string_view s, float cx, float cy, float height, float maxW = 0);
float headline(SDL_Renderer* r, std::string_view s, float cx, float cy, float height, float maxW, HeadlineColours colours);
// Menu header text: the Display weight, white (or `c`), a dark outline and a soft drop shadow. Same box rules as textMid.
void displayText(SDL_Renderer* r, std::string_view s, float x, float y, float h, float size, Align a = Align::Left,
                 Argb c = 0xFFFFFFFF);
// The ONE size of a menu page title in its header bar (Levels, Options, Controls ...): ~1.5x the old 7.2 so it reads as a title.
constexpr float kHeaderTitle = 10.8f;
constexpr float kHeaderTitleIcon = 11.0f;  // the icon beside it, scaled to match

// ---------------------------------------------------------------- cards (menu design pass: ONE card look for every tile)
// A card tile's body: soft shadow, a light gradient face, a hairline rim; `lit` (0..1, how selected it is) lifts the shadow
// and draws a soft glow plus a rim in `area` (the mode's area colour). The picture / name strip go on top of rc.inset(2).
void card(SDL_Renderer* r, FRect rc, float lit, Argb area);
// The strip along a card's bottom edge for its name: solid in `area`, a darker lip under it.
// On the highlighted card (lit near 1) the strip slides down out of the card in 0.15 s (ease-out) and back when it loses focus, so
// the whole picture shows (the caption under the row already names it); Reduce Motion fades instead. It is clipped to `card`
// (the card's art rect). `label(dy, alpha)` draws the name text with the same offset / alpha; `id` keys the animation.
void cardNameStrip(SDL_Renderer* r, FRect card, FRect strip, float lit, Argb area, uint32_t id,
                   const std::function<void(float dy, float alpha)>& label, int holdTicks = 0);  // holdTicks: stay in place first (title row: 25)
// A soft dark pill/band behind a caption so it reads over a busy picture. Drawn under the text.
void captionBand(SDL_Renderer* r, FRect rc, float opacity = 0.74f);  // opacity 0.97 = solid (labels that must read over any picture)
// Pill page dots centred on cx: `count` dots, `active` wider and in `area`; `widths` (optional, count floats) are the eased widths.
void pageDots(SDL_Renderer* r, float cx, float y, int count, int active, Argb area, const float* widths = nullptr);

// Group opacity: every kit draw (shapes and text) is multiplied by it, for fading whole rows / panels in and out.
float opacity();
void setOpacity(float a);
struct Opacity {  // scoped: multiplies the current opacity, restores it on exit
    explicit Opacity(float a) : saved(opacity()) { setOpacity(saved * a); }
    ~Opacity() { setOpacity(saved); }
    float saved;
};

// ---------------------------------------------------------------- shapes

void fill(SDL_Renderer* r, FRect rc, Argb c);
// Fills rc (units) in the current draw colour with its edges on whole pixels, each edge rounded from its own unit
// position, so two rects that share an edge in units share it in pixels at any scale (3.25 px per unit too). Plain
// SDL_RenderFillRect scales x and w separately and the software renderer truncates each: 1 px gaps (Beta 6 dock seam).
void fillRectPx(SDL_Renderer* r, FRect rc);
void roundFill(SDL_Renderer* r, FRect rc, float radius, Argb c);
void roundGradient(SDL_Renderer* r, FRect rc, float radius, Argb top, Argb bottom);
// A stroke `thick` u wide, inside the rect's edge (offset > 0 moves it outward).
void roundFrame(SDL_Renderer* r, FRect rc, float radius, float thick, Argb c, float offset = 0);
void circle(SDL_Renderer* r, float cx, float cy, float rad, Argb c);
void ring(SDL_Renderer* r, float cx, float cy, float rad, float thick, Argb c);
void arc(SDL_Renderer* r, float cx, float cy, float rad, float a0, float a1, float thick, Argb c);  // radians
// The loading spinner (b55): a ring of 12 dots with a fading trail, centred on (cx, cy), `size` u across, in colour `c`. Time-based
// (wall clock, so it keeps turning while another thread works). `pixel`: square dots on whole pixels and a stepped turn, readable at
// 400x240; otherwise round dots and a smooth turn. Reduce motion: no turning, the ring breathes instead. `label` (optional) is drawn
// to the right, vertically centred. Returns the width used (ring + label), for placing it in a corner.
float spinner(SDL_Renderer* r, float cx, float cy, float size, Argb c, std::string_view label = {}, bool pixel = true);
void line(SDL_Renderer* r, float x0, float y0, float x1, float y1, float thick, Argb c);
void triangle(SDL_Renderer* r, float x0, float y0, float x1, float y1, float x2, float y2, Argb c);
// Soft shadow under a rounded rect: elevation 1..3 (section 4). Pixel / light mode: one hard rect.
void shadow(SDL_Renderer* r, FRect rc, float radius, int level, float strength = 1);
// Accent glow around a selected thing (section 4 "glow"); skipped in light mode.
void glow(SDL_Renderer* r, FRect rc, float radius, Argb c, float strength = 1);
// A soft blurred rounded rect: alpha `c` inside, fading to 0 over `blur` u.
void soft(SDL_Renderer* r, FRect rc, float radius, float blur, Argb c);
bool softShapes();  // false where the renderer has no geometry (soft() then fills a hard box: 3DS / Wii)
// Section 7 / 17.3 cue names -> the game's sound files (MenuTok, MenuTak, ...); "" = none.
const char* soundName(UiSfx sfx);

// ---------------------------------------------------------------- surfaces (section 10)

void scrim(SDL_Renderer* r, float alpha);       // full canvas, black
void panel(SDL_Renderer* r, FRect rc);           // panel fill, rim, e1
void window(SDL_Renderer* r, FRect rc, float open = 1);  // window fill, rim, e3; open 0..1 scales 0.94 -> 1 + fades
void headerStrip(SDL_Renderer* r, FRect rc);     // panelAlt with a border line under it
void stripedHeader(SDL_Renderer* r, FRect rc, Argb base, float topRadius = 0, float bottomRadius = 0);  // area colour + slow darker diagonal stripes (Reduce motion: still); bottomRadius > 0 rounds the bottom corners too (a free-standing pill)
void divider(SDL_Renderer* r, float x, float y, float w, bool vertical = false, float len = 0);

// ---------------------------------------------------------------- glyphs (section 8.1, our own drawings)

// One action, one picture: widgets and screens name an Icon, never a raw glyph. Drawn from Phosphor (MIT; the same set
// and the same action -> icon choices as AntonCut's anton-ui Icon enum): outline at rest, fill when `on` (selected / on).
// The font files live in data/ours/Resources/Font (Phosphor-LICENSE.txt); without them a simple vector stand-in is drawn.
enum class Icon {
    None, Gear, Play, Pause, View, Sound, Char, Cloud, Eye, Search, Reset, Undo, Redo, Left, Right, Check, Close, Lock,
    Pad, Star, Trash, Plus, Minus, Home, Picture, Info, Warning, Gallery, Music, Mail, Messages, Shop, Help, Friends,
    Exit, Trophy, Flag, Door, Stomp, Skull, Fire, Coin, Goal, Egg, Heart, Comment, Build, Pencil,
    // editor tools and commands (D7 C4c)
    Hand, Cursor, Bucket, Eyedropper, Save, SaveAs, Folder, FileNew, Grid, ZoomIn, ZoomOut, Keyboard, List, Import, Export, Eraser, Palette, Squares, PathLine, Bounds, Runner, EyeOff, Crosshair, ArrowsH, ArrowsV, TextSize,
    // the game's menus (UIElement icons -> Phosphor, D7)
    Funnel, More, SkipForward, Back, Shuffle, ThumbsUp, kCount
};
uint32_t iconCodepoint(Icon i);  // the Phosphor codepoint (same in the outline and fill fonts)
// `size` is the icon's em box in u (Phosphor draws inside it with its own margin); snapped to whole device pixels.
void icon(SDL_Renderer* r, Icon i, float cx, float cy, float size, Argb c, bool on = false);
bool iconFontLoaded();
// The same Phosphor glyph outside a kit canvas (the game's UiSkin screens): `pxPerUnit` real pixels per unit, the
// current render scale untouched. False when the icon font is missing (the caller then draws its old art).
bool iconAt(SDL_Renderer* r, Icon i, float cx, float cy, float size, Argb c, float pxPerUnit, bool on = false);
// Extra folders to look in for Resources/Font/Phosphor*.ttf (the game passes its data folders named "ours").
void addIconDir(const std::string& dir);
// World languages: the fallback faces for characters the UI font lacks, from the same folders (Resources/Font):
// Noto Sans CJK (.ttc, the face of the language: ja JP, ko KR, zh-Hans SC, zh-Hant TC; JP for every other language)
// and Noto Sans Arabic, regular and bold. Called at font load and on every language switch (lang::set).
void setTextLanguage(const std::string& code);
// Resources/Font/<file> in the first icon / ours folder that has it, or "" when none does.
std::string fontFile(const std::string& file);

// ---------------------------------------------------------------- components

struct Interact {
    bool hover = false, pressed = false, focused = false, disabled = false;
};
// Text button (16 u tall in the spec; any height): rest / hover / press (squash) / focus ring. Primary = accent.
void button(SDL_Renderer* r, uint32_t id, FRect rc, std::string_view label, bool primary, Interact st,
            Icon g = Icon::None, float size = 14.0f / 3);
// Pixel icon button (24 u, section 8.1) with hover lift and press squash.
void iconButton(SDL_Renderer* r, uint32_t id, FRect rc, Icon g, Interact st, bool accentFill = false);

// The shared Back (design pass 2026-12-01, sheet c). Every sub-screen leaves through this one component: a 44 px
// (14.67 u) pill in the top-left corner, 32 / 28 px in from the edges, a white circle with a dark chevron, "Back" in
// 18 px semibold and a chip with this device's back key (Esc / B / Circle ...). Screens never draw their own Back.
// The app turns a click on it (and the mouse's back button) into ui.cancel, the same as Esc / Backspace / X / pad B /
// pad Back / Android Back, so each screen's one cancel handler decides: close the top pop-up first, else go up a level.
// compact: the circle alone (3DS bottom screen, narrow pop-ups).
constexpr float kBackX = 32.0f / 3, kBackY = 28.0f / 3, kBackH = 44.0f / 3;
FRect backRect(bool compact = false);
void backButton(SDL_Renderer* r, Interact st, bool compact = false);
// Input side: backFrameReset() once per frame before the UI pass; backHit() tests a point in output pixels against
// the Back drawn in the last frame (false when no screen drew one).
void backFrameReset();
bool backHit(float outX, float outY);
bool backShown();

// Segmented tabs: a bg track with an accent pill that springs between items. Lays out the items left to right
// from track.x (each label + icon + padding) and returns their rects (in `out`). Returns the used width.
struct TabItem {
    std::string label;
    Icon icon = Icon::None;
};
float tabsWidth(const std::vector<TabItem>& items, float size, bool iconsOnlyWhenOff);
float tabs(SDL_Renderer* r, uint32_t id, FRect track, const std::vector<TabItem>& items, int selected, int hovered,
           std::vector<FRect>* out, float size = 14.0f / 3, bool iconsOnlyWhenOff = false, bool focused = false);
// Small segmented choice (mockup .seg): returns the option rects.
float segmentedWidth(const std::vector<std::string>& options, float size);
void segmented(SDL_Renderer* r, uint32_t id, FRect rc, const std::vector<std::string>& options, int selected,
               std::vector<FRect>* out, float size = 13.0f / 3);
// Switch: 16 x 9 u pill, knob slides (snappy), track fades to the accent.
constexpr float kSwitchW = 16, kSwitchH = 9;
void toggle(SDL_Renderer* r, uint32_t id, float x, float y, bool on);
// Slider: a 2 u track with an accent fill, a 7.33 u knob and (when showBubble) a value bubble above the knob.
void slider(SDL_Renderer* r, uint32_t id, FRect track, float v01, bool showBubble, std::string_view bubble);
// "< value >" stepper for narrow layouts (3DS).
void stepper(SDL_Renderer* r, uint32_t id, FRect rc, std::string_view value, bool focused);
// Settings row background: hover wash + focus ring.
void propRow(SDL_Renderer* r, uint32_t id, FRect rc, Interact st);
// Focus / hover highlight: a soft grey wash in the control's shape, 1 u past its edge (no ring, no brackets).
void focusRing(SDL_Renderer* r, FRect rc, float radius, float alpha = 1);
// neoarc's red corner brackets: 4 L shapes, 3 u arms, 1 u thick; `breath` 0..1 moves them 1 u in.
void brackets(SDL_Renderer* r, FRect rc, Argb c, float breath);
// Chip (10 u tall pill) and badge.
float chip(SDL_Renderer* r, float x, float y, std::string_view label, Argb dot = 0, float size = 13.0f / 3);
void badge(SDL_Renderer* r, FRect rc, std::string_view label, Argb fillC, Argb textC);
// The changed-from-default dot (warn).
void dot(SDL_Renderer* r, float cx, float cy, float rad = 4.0f / 3);
// Speech-bubble tooltip (white, 1 u outline, tail toward the target, 1 u hard drop), fades + rises 2 u in tHover.
// `id` keeps its fade; `shown` false fades it out.
void tooltip(SDL_Renderer* r, uint32_t id, FRect target, std::string_view s, bool above = true, bool shown = true);
// Search field (pill, magnifier, placeholder / text and a caret when active).
void searchField(SDL_Renderer* r, uint32_t id, FRect rc, std::string_view text, std::string_view placeholder, bool active,
                 bool hover);

// An offscreen layer for whole-panel motion (modal open: scale 0.94 -> 1 + fade). begin() redirects drawing into a
// texture the size of the output (and re-runs kit::begin there); end() puts it back with alpha / scale / offset.
// Without render targets begin() returns false and the caller draws directly.
class Layer {
public:
    ~Layer();
    // Frees the texture now (before the renderer goes); the next begin() makes a new one.
    void release();
    bool holdsTexture() const { return tex_ != nullptr; }
    bool begin(SDL_Renderer* r);
    void end(SDL_Renderer* r, float alpha, float scale, float dyU);

private:
    SDL_Texture* tex_ = nullptr;
    SDL_Texture* prev_ = nullptr;
    int w_ = 0, h_ = 0;
};

// One gliding focus rim per screen (section 5 / 17.2 "the rim never teleports"): springs on position and size.
class FocusRim {
public:
    void to(FRect rc, bool snap = false);
    void hide() { shown_ = false; }
    // Smooth: the 2 u accent ring + focus outline; brackets: neoarc's red corners (breathing).
    void draw(SDL_Renderer* r, float radius, bool asBrackets);
    FRect rect() const { return {x_.value, y_.value, w_.value, h_.value}; }
    bool shown() const { return shown_; }

private:
    anim::SpringValue x_, y_, w_, h_;
    bool init_ = false, shown_ = false;
};

// Toasts (section 10): bottom-right stack of 3, panelAlt card, 3 u accent bar (danger for problems), 4 s life (8 s
// problems), fade over the last 0.6 s, Undo on deletes. update() with the frame dt; draw() each frame.
class Toasts {
public:
    void push(std::string text, bool problem = false, std::string action = {});
    void update(float dt);
    void draw(SDL_Renderer* r, float right, float bottom);
    // Index of the toast whose action button is under (x, y) after the last draw, or -1; takeAction() removes it.
    int actionAt(float x, float y) const;
    std::string takeAction(int index);
    size_t size() const { return items_.size(); }

private:
    struct Item {
        std::string text, action;
        bool problem = false;
        float age = 0, life = 4;
        anim::SpringValue y;
        bool placed = false;
        FRect actionRect;
        uint32_t id = 0;
    };
    std::vector<Item> items_;
    uint32_t next_ = 1;
};

}  // namespace kit
}  // namespace mvr
