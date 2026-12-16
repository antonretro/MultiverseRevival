#pragma once
#include <memory>
#include <string>
#include <string_view>
#include <vector>
#include "game/ui/Hud.h"

struct SDL_Renderer;

namespace mvr {

class TextureCache;

// Which real game's HUD arrangement a style gets in "Per game" mode (Options > Display > HUD style; ours).
// Multiverse = the original Multiverse arrangement (FUN_00480900), used for fan / arcade styles with no real game.
enum class HudLook { Multiverse, SMB, SMB2, SMB3, SMW, NSMB, SML2, YoshiIsland, WarioLand, SM64, SMO };

// The in-level HUD for one game style.
//
// Art (evidence in docs/hud_by_style.md):
//  - Each style's own Resources/GameThemes/<Style>/Sprite/Hud.png + Hud.sprite: the same frame numbering as the shared
//    Hud.sprite (0-36 in 2019 / v7.8 packs, 0-42 in v7.25), drawn in that game's art: head, coin, digits, reserve
//    box, banners. The theme's HUD picture comes from the "Hud" sprite inheritance (ThemeDefinition HudSprite, e.g.
//    HudUnderground), like the other sheets. Status: inferred (Demo FUN_00612790 builds the "Hud" list; sheets confirmed).
//  - Pitch: the style's ThemeSettings "HUDTextWidth" (8, 9 for NSMBR, 10 for NSMBWii / NSMBU — their digits are 9-10 px).
//    Status: inferred (key name; it fills the per-stage HUD pitch Stage+0x2A8).
//  - A style without a Hud sheet may use its BaseTheme's only when that base is the same game (same HudLook);
//    otherwise, and for any frame its sheet lacks (e.g. heads 40-43 in 37-frame sheets), the shared Multiverse
//    Hud.sprite is used. Never another game's sheet.
//  - Letters (MARIO, WORLD, TIME...) use the shared fixed Font: no style ships a HUD font.
//  - Game Boy styles with no Hud sheet (SML1, SML1GB): the shared pieces are tinted with the darkest colour of the
//    style's own 3-4 colour art (ours).
class StyleHud {
public:
    enum class Mode { Multiverse, PerGame };

    // The shared HUD (Resources/Sprite/Hud.sprite) and the texture cache that finds its Hud.png and Font.png.
    void setShared(const Hud* shared, TextureCache* sharedTex) { shared_ = shared; sharedTex_ = sharedTex; }
    // SDL_RENDER_DEVICE_RESET: the style's own HUD pictures are freed and load again when drawn.
    void forgetTextures();
    // Picks the art for a style. `roots` are the game data folders (newest first); `hudSuffixes` is the theme's "Hud"
    // inheritance list (ResolvedTheme::suffixes("Hud")): Hud<suffix>.png is used when the style has it. `tileSuffixes`
    // (suffixes("Tile")) picks the Game Boy ink the stage is drawn in (A-139); empty = the style-wide ink.
    void configure(SDL_Renderer* r, const std::vector<std::string>& roots, const std::string& style,
                   const std::vector<std::string>& hudSuffixes = {}, const std::vector<std::string>& tileSuffixes = {});

    // GameConfig "TextOutline": 0 Auto (the style's own treatment), 1 On (outline for every element), 2 Off (none).
    void setOutlineMode(int mode) { outlineMode_ = mode; }
    // The stage's sky (ThemeSettings ColorSky, 0xRRGGBB), set before drawing. On a light sky a white HUD gets the 1 px dark
    // outline on letters, pictures without their own and banners, even with Options > Text outline Off (ours; MvrHudText wins).
    void setSky(unsigned rgb) { lightSky_ = isLightSky(rgb); }
    static bool isLightSky(unsigned rgb) {
        return (((rgb >> 16) & 0xFF) * 213 + ((rgb >> 8) & 0xFF) * 715 + (rgb & 0xFF) * 72) / 1000 > 210;
    }
    // The ONE text treatment a game's HUD uses for every element (letters, numbers, icons, coin, world label, timer, banners):
    // None / Shadow / Outline / OutlineShadow (ours [guess], table in docs/hud_by_style.md). Never added on top of art that has
    // its own outline baked in (sheetHasOutline), and a style's ThemeSettings "MvrHudText" overrides it.
    static HudTreatment treatmentFor(HudLook look);
    static const char* treatmentName(HudTreatment t);

    void draw(SDL_Renderer* r, const HudValues& v, int tick, Mode mode, int screenW = Hud::kScreenW) const;
    // The black status bar along the bottom (SMB3 / SMA4 look, bug #114): its height in HUD units above the safe inset, or 0
    // when this mode draws no bottom bar. The game lifts the level view above it (ScreenLayout::bottomBarUnits).
    static constexpr int kBottomBarH = 32;
    int bottomBarUnits(Mode mode) const { return mode == Mode::PerGame && look_ == HudLook::SMB3 ? kBottomBarH : 0; }
    void drawBanner(SDL_Renderer* r, Hud::Banner b, int cx, int cy) const;
    // Where the reserve box's middle is on the HUD canvas (safe-area inset included) as draw() places it for this mode, so
    // the stored item is drawn centred in it. False when the look shows no reserve box. Before this the item was drawn at
    // a fixed (W/2, 26) with no inset and no regard for the box picture's own size / anchor: 4 px high at 2 % inset
    // (touching the box's top, Beta 6 "Construct SMW-NSMBWII 1-1"), off in the SMW look (box at y 36).
    bool reserveBoxCenter(Mode mode, int screenW, int& cx, int& cy) const;
    // The middle of a frame drawn with its anchor at (x, y) (Hud::frame: top-left = anchor - Offset). Public for the test.
    static void frameCenter(const SpriteFrame& f, int x, int y, int& cx, int& cy) {
        cx = x - static_cast<int>(f.ox) + f.w / 2;
        cy = y - static_cast<int>(f.oy) + f.h / 2;
    }

    static HudLook lookFor(std::string_view style);
    static bool showsClearBanner(std::string_view style) { return lookFor(style) != HudLook::SMB; }
    static const char* lookName(HudLook look);

    // What configure() found (for tests and docs).
    bool hasOwnSheet() const { return own_ != nullptr; }
    // Does the style's own HUD sheet have this banner picture (GAME OVER, TIME UP ...)? Without one the banner is drawn as a
    // headline in the style's own letters (kit::headline; coordinator 2026-12-01: keep each style's banner art, else letters).
    bool hasOwnBanner(Hud::Banner b) const;
    static const char* bannerText(Hud::Banner b);  // "GAME OVER", "TIME UP", "COURSE CLEAR!", "HURRY UP!"
    const std::string& sheetDir() const { return sheetDir_; }   // folder of the style's Hud.sprite ("" = shared)
    const std::string& sheetImage() const { return image_; }   // e.g. "Hud" or "HudUnderground"
    int pitch() const { return pitch_; }
    unsigned tint() const { return tint_; }
    HudLook look() const { return look_; }
    // Does a HUD sheet have the standard frame layout (digits 0-9 of one size, reserve box at 27, 28+ frames)? Ours; public for the test.
    static bool standardLayout(const SpriteSheet& sheet);

    bool bakedOutline() const { return baked_; }
    bool hd() const { return hd_; }  // the style's HUD art is HD (an @2x sheet): drawn natively with linear smoothing
    HudTreatment treatment(bool multiverseMode = false) const { return treatmentFor(multiverseMode); }
    HudTreatment letters(bool multiverseMode = false) const { return letterTreatment(multiverseMode); }
    // Does a HUD picture sheet already carry a dark outline round its digits and head? True when most of the edge pixels of
    // frames 0-9 and 25 are dark (ours; public for the test).
    // `edgeArgb` (optional) gets the most common dark edge colour (opaque), the colour the digits are outlined in.
    static bool sheetHasOutline(const std::string& pngPath, const SpriteSheet& sheet, unsigned* edgeArgb = nullptr);
    // The colour the HUD words are outlined in: the style's own digit outline when it is clearly not black (SMAS: navy,
    // Beta 6.5 row 160), else black. Not black also turns the words' outline on for a baked sheet (letterTreatment).
    unsigned letterOutline() const { return letterOutline_; }

private:
    const Hud& hud() const { return own_ ? *own_ : *shared_; }
    TextureCache& tex() const { return own_ ? *ownTex_ : *sharedTex_; }
    HudTreatment treatmentFor(bool multiverseMode) const;
    HudTreatment letterTreatment(bool multiverseMode) const;  // the letters' treatment (never bare when only the pictures have baked art)  // this style's treatment now (Options, style override, baked art, game)
    void piece(SDL_Renderer* r, int frame, int x, int y, unsigned argb = 0xFFFFFFFF) const;
    int pieceW(int frame) const;
    void nums(SDL_Renderer* r, std::string_view s, int x, int y, int tick, unsigned argb = 0xFFFFFFFF) const;
    void label(SDL_Renderer* r, std::string_view s, int x, int y) const;
    void bar(SDL_Renderer* r, int x, int y, int w, int h, unsigned argb) const;

    void drawSMB(SDL_Renderer* r, const HudValues& v, int tick, int w) const;
    void drawSMB2(SDL_Renderer* r, const HudValues& v, int tick, int w) const;
    void drawSMB3(SDL_Renderer* r, const HudValues& v, int tick, int w, int h) const;
    void drawSMW(SDL_Renderer* r, const HudValues& v, int tick, int w) const;
    void drawNSMB(SDL_Renderer* r, const HudValues& v, int tick, int w) const;
    void drawSML2(SDL_Renderer* r, const HudValues& v, int tick, int w) const;
    void drawYoshi(SDL_Renderer* r, const HudValues& v, int tick, int w) const;
    void drawWario(SDL_Renderer* r, const HudValues& v, int tick, int w) const;
    void drawSM64(SDL_Renderer* r, const HudValues& v, int tick, int w) const;
    void drawSMO(SDL_Renderer* r, const HudValues& v, int tick, int w) const;
    void drawHearts(SDL_Renderer* r, const HudValues& v, int x, int y) const;
    void lives(SDL_Renderer* r, const HudValues& v, int x, int y, int tick, int width) const;
    void coins(SDL_Renderer* r, const HudValues& v, int x, int y, int tick, int width) const;
    void time(SDL_Renderer* r, const HudValues& v, int xRight, int y, int tick, bool clock) const;

    const Hud* shared_ = nullptr;
    TextureCache* sharedTex_ = nullptr;
    std::unique_ptr<Hud> own_;
    std::unique_ptr<TextureCache> ownTex_;
    std::string style_, sheetDir_, image_;
    HudLook look_ = HudLook::Multiverse;
    int pitch_ = Hud::kPitch;
    unsigned tint_ = 0xFFFFFFFF;
    int outlineMode_ = 0;
    bool lightSky_ = false;    // see setSky()
    // Not for Game Boy ink. The ink tint (tint_) is used by the per-game layout only: Mode::Multiverse draws the untinted white
    // art (draw: hud().draw), so there a tinted style's white HUD on a light sky still needs it (A-139: SML1's cream sky).
    bool needsOutline(bool multiverseMode = false) const {
        return lightSky_ && !gameBoy_ && (multiverseMode || tint_ == 0xFFFFFFFF) && styleOutline_ < 0;
    }
    // A-139 (Anthony): how the white HUD reads on a light sky. Dark (default): a style with a Game Boy ink (SML1) draws the HUD in
    // that ink with no outline, like real Super Mario Land; styles with no ink keep the outline. Outline: white + 1 px dark outline
    // (before). Shadow: white + 1 px drop shadow down-right. Only the dev env MVR_HUD_LIGHTSKY=outline|dark|shadow picks another
    // (comparison shots); not a player option.
    enum class LightSky { Outline, Dark, Shadow };
    static LightSky lightSkyLook();
    bool darkInk(bool multiverseMode) const {
        return needsOutline(multiverseMode) && lightSkyLook() == LightSky::Dark && tint_ != 0xFFFFFFFF;
    }
    HudTreatment lightSkyTreatment(bool multiverseMode) const {
        if (darkInk(multiverseMode)) return HudTreatment::None;
        return lightSkyLook() == LightSky::Shadow ? HudTreatment::Shadow : HudTreatment::Outline;
    }
    bool gameBoy_ = false;     // a four-colour style: its HUD is dark ink already, an outline makes blobs of it
    bool hd_ = false;          // see hd()
    int hdSetting_ = -1;       // ThemeSettings "MvrHdUi" (ours): -1 not set, 0 pixel art, 1 HD
    bool baked_ = false;       // the style's own HUD art already has a dark outline (detected in configure)
    unsigned letterOutline_ = 0xFF000000;  // see letterOutline()
    bool colouredOutline() const { return baked_ && (letterOutline_ & 0xFFFFFFu) != 0; }
    int styleOutline_ = -1;    // ThemeSettings "MvrHudText" (ours): -1 not set, else a HudTreatment
};

}  // namespace mvr
