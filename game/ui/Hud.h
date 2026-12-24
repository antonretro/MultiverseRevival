#pragma once
#include <string>
#include <string_view>
#include "engine/assets/Sprite.h"
#include "engine/ui/BitmapFont.h"

struct SDL_Renderer;
struct SDL_Texture;

namespace mvr {

class TextureCache;

// Everything the in-level HUD shows. The caller fills it each frame from whatever owns the
// game state; the Hud keeps no game state of its own.
struct HudValues {
    enum class Character { Mario, Luigi, Toad, Peach, Unknown };
    Character character = Character::Mario;
    int lives = 5;
    int coins = 0;
    int flowerCoins = 0;     // Wonder look only: the worth of the 10 / 30 / 50 coins taken (its purple flower coins)
    int score = 0;
    int time = 300;          // seconds left; < 0 or > 999 shows "---" (no time limit)
    int pMeter = -1;         // run speed 0..70+ (one arrow per 10); < 0 hides the P-meter
    int collected = 0;       // collectible bar (red coins / keys?); hidden when collectMax <= 0
    int collectMax = 0;
    bool collectIsKeys = false;  // the first bar counts door keys (no KeyCoins in the stage); only the Wonder look tells them apart
    int collected2 = 0;      // a second bar below the first (door keys when KeyCoins use the first); hidden when collectMax2 <= 0
    int collectMax2 = 0;
    int pSwitch = -1;        // "P%03d" counter (P-switch timer?); < 0 hides it
    bool showReserve = false;  // reserve-item box at the top centre
    std::string worldName;   // Classic layout only (the modern HUD has no world name)
    // HP system (v7.8 FUN_0054a500): drawn only in HP mode (hpSlots > 0). hp full hearts, then empty ones up to hpMax,
    // then locked slots up to hpSlots (the stage MaxHP). hpSectionHeight = ThemeSetting "HUDHPSectionHeight"
    // (default -1, Demo 2.1 ThemeSetting ctor @_global.c:328452, confirmed).
    int hp = 0, hpMax = 0, hpSlots = 0, hpSectionHeight = -1;
    // The style's power meter picture for the current HP (SM64 style, PowerMeter<hp>.png; ours): drawn at the top centre
    // in place of the heart row.
    SDL_Texture* powerMeter = nullptr;
};

// The in-level HUD at the original 416x240 resolution.
// Hud.sprite frames (Demo 2.1 Resources/Sprite/Hud.png 128x256, confirmed from the sheet):
//    0..9  digits 0-9 (7x7)            10 '-'            11 clock icon
//   12..14 coin, 3-frame spin           15..18 "{ + = }" collectible bar (red)
//   19..22 "[ ~ ` ]" (white)            23 white arrow    24 red arrow (P-meter)
//   25 Mario head (anchor 6,12)         26 'x'            27 reserve-item box 28x28 (anchor 14,28)
//   28 '/'   29 GAME OVER  30 TIME UP  31 STAGE CLEAR  32 HURRY UP (banners)
//   33 HP label  34 full heart  35 empty heart  36 locked slot (v7.8 FUN_0054a500, confirmed)   37 ':'  38 '.'  39 stopwatch
//   40 Luigi head  41 Toad head  42 unknown "?" head  43 Peach head
//
// Original (2019 build): HUD dispatcher FUN_00480E80 picks the classic HUD FUN_00480030 or the
// modern one FUN_00480900 (by a game flag at +0x60, meaning not traced); HUD strings go
// through RenderManager::vfunction28 @ 0x0054A610, which maps characters to Hud frames.
// How a HUD's text and pictures stand off the level behind them (ours, 1.0 Beta 5). A style uses ONE treatment for every
// element: letters, numbers, icons, coin, world label, timer, banners.
enum class HudTreatment { None, Shadow, Outline, OutlineShadow };

class Hud {
public:
    enum class Layout { Modern, Classic, SharedHearts };
    // Banner art in Hud.sprite (frames 29..32).
    enum class Banner { GameOver = 29, TimeUp = 30, StageClear = 31, HurryUp = 32 };

    static constexpr int kScreenW = 416, kScreenH = 240;
    // Character pitch of HUD strings: a per-stage value (Stage+0x2A8) whose setter is not
    // found; 8 matches the 7x7 digits + 1 px. Status: guess.
    static constexpr int kPitch = 8;

    Hud() = default;
    Hud(SpriteSheet hud, BitmapFont fixedFont) : sheet_(std::move(hud)), font_(std::move(fixedFont)) {}
    // Loads Hud.sprite from Resources/Sprite (the fixed font needs no file). Throws on failure.
    static Hud load(const std::string& spriteDir);

    // `tick` is the game's 60 Hz frame counter (coin spin, P-meter flash).
    void draw(SDL_Renderer* r, TextureCache& tex, const HudValues& v, int tick, Layout layout = Layout::Modern,
              int screenW = kScreenW) const;
    // Where the caller should draw the reserve item (sprite anchor point) in the modern HUD.
    static void reserveItemAnchor(int& x, int& y, int screenW = kScreenW) { x = screenW / 2; y = 34; }
    void drawBanner(SDL_Renderer* r, TextureCache& tex, Banner b, int cx = kScreenW / 2, int cy = kScreenH / 2) const;

    // Draws a HUD string the way vfunction28 does: digits and the symbols below use Hud
    // frames, anything else the fixed Font; every character advances `pitch`.
    //   '$' spinning coin  '*' x  '-' dash  '/' slash  \x01 white arrow  \x02 red arrow
    //   \x0F clock  '{' '+' '=' '}' collectible bar  '[' '~' '`' ']' white bracket set  '\n' new line
    void text(SDL_Renderer* r, TextureCache& tex, std::string_view s, int x, int y, int tick,
              unsigned argb = 0xFFFFFFFF, int pitch = 0,  // pitch 0 = this HUD's pitch()
              unsigned outlineArgb = 0xFF000000u) const;  // a char the sheet lacks: font letter, this outline (row 160)
    // Hud frame for a character, or -1 when it comes from the font. Public for tests.
    static int frameFor(char c, int tick);

    // Per-style HUD (game/ui/StyleHud): the style's "HUDTextWidth" pitch, and the shared HUD used for any frame this
    // sheet lacks (e.g. heads 40-43 in 37-frame style sheets).
    void setPitch(int px) { pitch_ = px > 0 ? px : kPitch; }
    int pitch() const { return pitch_; }
    void setFallback(const Hud* hud, TextureCache* tex) { fallback_ = hud; fallbackTex_ = tex; }
    // The sheet's art already carries a dark outline (StyleHud detects it): no soft shadow is added under its pictures. Ours.
    void setBakedOutline(bool on) { bakedOutline_ = on; }
    // HD art (hd-ui-art): draw the pictures from their @2x partners with linear smoothing (the texture cache must have setHd(true)).
    void setHd(bool on) { hd_ = on; }
    const SpriteSheet& sheet() const { return sheet_; }
    const BitmapFont& font() const { return font_; }
    // Draws one Hud.sprite frame at its anchor (falls back to the shared HUD when this sheet lacks it).
    void frame(SDL_Renderer* r, TextureCache& tex, int index, int x, int y, unsigned argb = 0xFFFFFFFF) const;

    // The treatment every HUD element is drawn with right now (StyleHud sets it for the length of one draw; the default is
    // Outline, which BitmapFont::setOutlineEnabled(false) turns into a shadow, like before).
    static void setTreatment(HudTreatment t);
    // Every HUD picture and letter is multiplied by this colour (default white = unchanged). StyleHud sets it for the length of
    // one draw: A-139's dark look draws the white Multiverse HUD in a Game Boy style's own ink on a light sky. Ours.
    static void setInk(unsigned argb);
    static unsigned ink();
    // The treatment of the LETTERS (the shared font has no baked outline even when a style's picture sheet has one). Default: the
    // same as the pictures'. Ours.
    static void setLetterTreatment(HudTreatment t);
    static HudTreatment letterTreatment();
    static HudTreatment treatment();
    // Letters of a HUD string in the current treatment (None: plain, Shadow: soft 1 px shadow, Outline, Outline + shadow).
    // `outlineArgb`: the outline's colour (black, or a style's own digit outline: StyleHud, row 160).
    static void letters(SDL_Renderer* r, const BitmapFont& font, TextureCache& tex, std::string_view s, int x, int y, unsigned argb,
                        unsigned outlineArgb = BitmapFont::kOutlineArgb);

    // A HUD text cut to `maxChars` characters with ".." at the end when it is longer (a long level name must never run into
    // the next slot, e.g. TIME). Ours.
    static std::string fit(const std::string& s, int maxChars);

    // Zero-padded decimal, clamped to `width` digits (999 for width 3); negatives show as 0.
    static std::string digits(int value, int width);

private:
    void drawModern(SDL_Renderer* r, TextureCache& tex, const HudValues& v, int tick, int w, bool sharedHearts) const;
    void drawClassic(SDL_Renderer* r, TextureCache& tex, const HudValues& v, int w) const;

    SpriteSheet sheet_;
    BitmapFont font_;
    int pitch_ = kPitch;
    bool bakedOutline_ = false;
    bool hd_ = false;
    const Hud* fallback_ = nullptr;
    TextureCache* fallbackTex_ = nullptr;
};

}  // namespace mvr
