#pragma once
#include <cstdint>
#include <functional>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

struct SDL_Renderer;
struct SDL_Texture;
struct SDL_Rect;
struct SDL_FRect;
struct SDL_Surface;

namespace mvr {

// GPU size limit (row 41, ours): Android GLES boxes stop at 4096 or 2048 px, and the NSMBWii / NSMBU layer pictures
// are up to 12238 px wide. A picture over the limit is stored smaller but keeps its file's size as its logical size:
// rects stay in file pixels everywhere and drawTexture / drawTextureEx / drawUiPicture scale them to the stored picture.
// maxTextureSize: the renderer's limit (smaller of width / height; 0 = none), or the test override when one is set.
void setMaxTextureSizeOverride(int px);  // tests: pretend the GPU stops at px (0 = the renderer's own limit)
int maxTextureSize(SDL_Renderer* r);
// A texture for the surface, shrunk to fit the limit when needed (smooth). keepLogicalSize: callers keep using the
// surface's size (textureSize); off for @2x partners, whose rects are scaled by their real size anyway.
SDL_Texture* textureFromSurfaceFitted(SDL_Renderer* r, SDL_Surface* s, bool keepLogicalSize);
// SDL_QueryTexture's width / height, but the file's size for a picture stored smaller.
void textureSize(SDL_Texture* tex, int* w, int* h);
// False for invalid rectangles and transparent holes in the numbered sprite atlases.
bool spriteHasPixels(SDL_Texture* tex, int x, int y, int w, int h);
bool textureShrunk(SDL_Texture* tex);
// A rect in file pixels to stored pixels (scale sx, sy): both edges rounded the same way, so neighbouring cells tile
// with no seam or overlap (exposed for tests).
void scaleRectEdges(int x, int y, int w, int h, double sx, double sy, int& ox, int& oy, int& ow, int& oh);

// Loads PNGs once and keeps them. Looks through a list of folders in order, so a theme
// folder can override the shared Resources/Sprite folder.
class TextureCache {
public:
    explicit TextureCache(SDL_Renderer* r) : renderer_(r) {}
    ~TextureCache();
    // Frees every picture it made (SDL_RENDER_DEVICE_RESET: they are dead). The cache object and its search folders
    // stay, so pointers to it stay valid; get() loads the pictures again.
    void forgetTextures();
    // Frees the pictures whose name starts with `prefix`, but not those that start with `keep` ("" = none kept).
    void forgetTextures(const std::string& prefix, const std::string& keep);

    void setSearchPaths(std::vector<std::string> dirs) { dirs_ = std::move(dirs); tiers_ = {dirs_}; themed_.clear(); }
    // Folder groups in the original's order (style, BaseTheme, shared; FUN_00613950 slots 1, 5, 9). get() still
    // searches them all in order.
    void setSearchTiers(std::vector<std::vector<std::string>> tiers);
    // name without extension, e.g. "TileOverworld". Returns nullptr if not found.
    SDL_Texture* get(const std::string& name);
    SDL_Texture* pipeTint(const std::string& name, int color);
    bool tileHasArt(const std::string& name, int tileId);
    // True when these tiles of the sheet hold no colour at all (a Game Boy style's pipe: it is never recoloured).
    bool tilesAreGrey(const std::string& name, std::initializer_list<int> tileIds);
    // Pipes made from a tile sheet's own pipe tiles (engine/render/PipeGen.h): the sheet with its crossing tiles built when it
    // has none, recoloured to colour 1-3 (orange / blue / red) by the brightness ramps of the Pipe.png FILE `refFile` (a full path;
    // the shared Demo 2.1 one) when color > 0 and refFile is not empty. Cached per sheet + colour; nothing is written to disk.
    // nullptr when the sheet is missing.
    // With HD on and a "<sheet>@2x.png" next to it, the @2x partner is built the same way and registered. `hasCrossing` (optional)
    // gets whether the returned texture really holds all four crossing tiles (false: the caller draws the plain body instead).
    SDL_Texture* pipeGenerated(const std::string& sheet, const std::string& refFile, int color, bool* hasCrossing = nullptr);
    // Whether the Pipe.png file follows Demo 2.1's orange / blue / red order (pipegen::followsColourOrder), cached per file.
    bool pipeFileFollowsOrder(const std::string& file);
    // The slope sheet of a tile image (ours; engine/assets/SlopeArt): six slope tiles + a row of spill tiles, built from the
    // image's own ground tiles the first time (plus its @2x partner when HD is on). `key` = "<Style>__<tile image>": a
    // hand-made <key>.png in a search folder wins over the generated one. nullptr when the tile image is missing.
    SDL_Texture* slopeSheet(const std::string& key, const std::string& tileImage);
    static bool hasHdPartner(SDL_Texture* tex);  // an @2x partner is registered for this picture (audits / proof logs)
    bool exists(const std::string& name) const;  // a <name>.png in any search folder (no loading)
    std::string pathOf(const std::string& name) const;  // the <name>.png get() would load ("" if none)
    // One picture looked up in `dir` before the search folders (a style borrowing another style's hero sheet: NSMBW wears
    // NSMBWii's ToadSmall, not the SMB folder's 8-bit one of the same name). Set before the picture is first drawn.
    void pin(const std::string& name, const std::string& dir) { pinned_[name] = dir; exists_.erase(name); }

    // A themed sheet image, the original's way (Demo FUN_00613950 -> FUN_00613c90 / FUN_00613210, confirmed):
    // for each folder group: <base><suffix> for every suffix in order, then <base>Overworld, then <plain> (the sheet's
    // own image, usually <base>). `sep` goes between base and suffix ("_" for E_<Name>_<Theme>). Returns the image name
    // found ("" if none). step (optional): 0.. = index into suffixes, -1 = Overworld, -2 = plain; tier = folder group.
    // fits (N-30): for sheets drawn with a frame table (Enemy.sprite...), a folder the caller says does not fit is left out:
    // its own table has another layout (the 2019 EnemySnow.png under Demo 2.1's Enemy.sprite drew Lakitu as a shell and
    // Spinies as piranha heads). `fitsTag` names the check in the answer cache (the table in use). Tiles pass none.
    struct Found { std::string image; int step = -3; int tier = -1; };
    using DirCheck = std::function<bool(const std::string& dir)>;
    Found findThemed(const std::string& base, const std::vector<std::string>& suffixes, const std::string& plain,
                     const std::string& sep = "", const std::string& fitsTag = {}, const DirCheck& fits = {}) const;

    // HD textures (v7.8 "<name>@2x.png", drawn at 50% scale; official wiki). When on, get() also loads the @2x file
    // next to the one it found, and drawTexture() uses it while the world target is 2x.
    void setHd(bool on) { hd_ = on; }
    int hdCount() const { return hdCount_; }

private:
    Found findThemedUncached(const std::string& base, const std::vector<std::string>& suffixes, const std::string& plain,
                             const std::string& sep, const DirCheck& fits) const;
    SDL_Renderer* renderer_;
    std::vector<std::string> dirs_;
    std::vector<std::vector<std::string>> tiers_;
    std::unordered_map<std::string, SDL_Texture*> cache_;
    std::unordered_map<std::string, std::string> pinned_;  // pin(): picture name -> the folder it comes from first
    std::vector<std::string> dirsFor(const std::string& name) const {
        auto it = pinned_.find(name);
        if (it == pinned_.end()) return dirs_;
        std::vector<std::string> d{it->second};
        d.insert(d.end(), dirs_.begin(), dirs_.end());
        return d;
    }
    mutable std::unordered_map<std::string, bool> exists_;
    mutable std::unordered_map<std::string, Found> themed_;  // findThemed answers (it is asked per tile per frame)
    bool hd_ = false;
    int hdCount_ = 0;
};

// World drawing scale: 1 = the 416x240 target, 2 = an 832x480 target drawn with SDL_RenderSetScale(2), where a
// texture that has an @2x partner draws from that partner (src rect doubled). Set by Window::beginWorld.
// Where each picture loaded by a TextureCache came from (its file path; "" when not known, e.g. generated ones), and a
// log of the pictures drawn through drawTexture / drawTextureEx while set (audits: tests/style_fallback_audit.cpp).
std::string textureSource(SDL_Texture* tex);
void setDrawLog(std::set<SDL_Texture*>* log);
void setWorldHdScale(int scale);
int worldHdScale();
// SDL_RenderCopy / SDL_RenderCopyEx that pick the @2x partner when the world is drawn at 2x. Same arguments.
int drawTexture(SDL_Renderer* r, SDL_Texture* tex, const SDL_Rect* src, const SDL_Rect* dst);
// A UI picture (ours, hd-ui-art): `src` is in the 1x sheet's units, `dst` in the current drawing units. With hd on and an @2x partner
// loaded (TextureCache::setHd), it draws the partner at native resolution with LINEAR smoothing (colour / alpha mods carried over);
// otherwise it is exactly SDL_RenderCopy of the 1x texture (nearest: crisp pixel art). The UI pass never picks the @2x partner by itself.
int drawUiPicture(SDL_Renderer* r, SDL_Texture* tex, const SDL_Rect* src, const SDL_Rect* dst, bool hd);
int drawTextureEx(SDL_Renderer* r, SDL_Texture* tex, const SDL_Rect* src, const SDL_Rect* dst, double angle, int flip);

// Free rendering (Options > Pixel-perfect off, the default; ours): the world target is the window's real size and
// the renderer scale is fractional (Window::beginWorld). While it is on and the world target is bound, every world
// picture goes through ONE transform: screen = round((x + subpixel) * scale) for both edges, so a sprite never
// shimmers against the tiles, neighbouring tiles share their edge pixel (no seams at odd sizes) and the camera's
// sub-pixel part (setWorldSubpixel) scrolls smoothly. Pixel-perfect: none of this, the old integer path.
void setWorldFree(bool on, SDL_Texture* worldTarget);
bool worldFree();                                  // the free transform is set up (any target)
void setWorldSubpixel(double ox, double oy);       // world px added to every free-mode picture (-camera fraction)
// Options > Rough movement "On" (Demo 2.1 RoughMovement, FUN_0059caf0 [C]): while playing, each free-mode picture's spot
// (with its interpolation offset) is cut down to a whole game pixel before the camera fraction; tiles already sit on one.
void setWorldRough(bool on);
// Options > Limit sprite count "On" (Demo 2.1 LimitSpriteCount 2 = 196 sprites, FUN_0058ee50 / FUN_0059caf0 [C]): with n
// sprites this frame over the limit, each sprite of priority 36 / 40 / 46 / 47 / 59 / 70 / 71 / 77 (hazards, gizmos, items,
// enemies, projectiles, pipes) is skipped when rand() % 100 < (n - limit) / n * 100 (DAT_00c328ec = 100.0): the old
// consoles' flicker. Ours: n is the world pictures drawn inside SpriteFlicker scopes on the frame before. limit 0 = off.
void beginSpriteFrame(int limit);
struct SpriteFlicker {  // the pictures drawn while one lives are counted, and skipped by chance when `flicker`
    explicit SpriteFlicker(bool flicker);
    ~SpriteFlicker();
    SpriteFlicker(const SpriteFlicker&) = delete;
    SpriteFlicker& operator=(const SpriteFlicker&) = delete;
    int prev;
};
int spriteFrameCount();  // the count beginSpriteFrame used (tests, the FPS overlay)
// Options > Object shadow (Demo 2.1 ObjectShadow, RenderManager add-sprite FUN_005a6590 [C]): every sprite of an object
// drawn with the flag gets a copy 3 game px right and down at priority 16, under the tile layers, coloured 0xA0555555
// (grey) when the stage background is black, else 0x47000000. Ours, to keep the draw order: at the priority-16 point the
// world target is swapped for a same-size layer (beginShadowLayer); the rest of the level draws into it as usual, and the
// pictures drawn inside a ShadowScope are noted. endShadowLayer draws those notes as shadows onto the world target, then
// the layer over them: one pass, nothing drawn twice by the game, no lag. False: not started (no world target).
bool beginShadowLayer(SDL_Renderer* r, bool greyOnBlack);
void endShadowLayer(SDL_Renderer* r);
bool shadowLayerActive();
// Frees the layer (made lazily by beginShadowLayer). Window calls it when the world target is resized or closed;
// LevelViewer calls it every frame shadows are off (one null check), so Off costs nothing: no target, no swap.
void releaseShadowLayer();
struct ShadowScope {  // the pictures drawn while one (on) lives cast a shadow
    explicit ShadowScope(bool on = true);
    ~ShadowScope();
    ShadowScope(const ShadowScope&) = delete;
    ShadowScope& operator=(const ShadowScope&) = delete;

private:
    bool on_;
};
void worldSubpixel(double& ox, double& oy);
// A world-space destination: the whole-pixel rect the pixel-perfect path has always used (lround(x) - cx) and the
// float one the free path uses (x - cx). drawTexture picks one.
struct WorldDst {
    int ix, iy, iw, ih;
    float fx, fy, fw, fh;
};
// Camera-relative snapping (ours, pixel mode while playing): with the exact camera set, a world picture's screen pixel is
// the ONE rounding of (world + interpolation offset - exact camera), the same rule Mario uses (LevelViewer::followPixel),
// instead of lround(world) - lround(camera) which flips between two pixels when an object and the camera step on
// different ticks (enemies, platforms, projectiles, riders: A8 shimmer). A picture at a whole world pixel lands exactly
// where the tiles do (ties round down, like the whole-pixel camera). Off (default): the old rounding.
void setWorldCamera(bool on, double fx = 0, double fy = 0);
int snapScreen(double screenExact);  // the pixel a screen-relative position lands on in the current mode
// The screen pixel of a world coordinate for primitive draws (fills, lines) that have no picture: the same rounding and the
// same per-object interpolation offset as the pictures (worldDst + drawTexture), so a stand-in box never shimmers or lags.
int worldScreenX(double x, int cx);
int worldScreenY(double y, int cy);
// A world-space box (debug hitboxes, stand-in decks): outlined, or filled when `fill`. Placed exactly like a picture at
// (x, y): Smooth (free) = the camera's sub-pixel part and the per-object interpolation offset, at sub-pixel positions;
// Retro (pixel grid) = worldScreenX / Y (whole game pixels, the sprites' rounding). So a box never lags or steps
// against the sprite it belongs to at 120 / 144 Hz.
int drawWorldRect(SDL_Renderer* r, double x, double y, double w, double h, int cx, int cy, bool fill = false);
// A world-space line (lift ropes), the same placement as drawWorldRect.
int drawWorldLine(SDL_Renderer* r, double x0, double y0, double x1, double y1, int cx, int cy);
WorldDst worldDst(double x, double y, double w, double h, int cx, int cy);
int drawTexture(SDL_Renderer* r, SDL_Texture* tex, const SDL_Rect* src, const WorldDst& dst);
int drawTextureEx(SDL_Renderer* r, SDL_Texture* tex, const SDL_Rect* src, const WorldDst& dst, double angle, int flip);
// Per-object interpolation (ours, engine/core/Interp.h): an offset in world px added to every world picture drawn
// while it is set, so a moving object is drawn between its last two tick positions on frames between ticks. Pixel
// grid on (Retro): the offset is rounded with the position (still whole game pixels); off (Smooth): exact. Only
// pictures drawn into the world target move (setWorldTarget, set by Window::beginWorld in both modes).
void setWorldTarget(SDL_Texture* worldTarget);
void setWorldLerp(double ox, double oy);
// A 0xRRGGBB multiply on every picture drawn through drawTexture / drawTextureEx while set (0xFFFFFF = off), on top of the
// picture's own colour mod: the stage environment's object tint (Demo 2.1 FUN_005881f0, LevelViewer::render).
void setWorldTint(uint32_t rgb);
uint32_t worldTint();
void worldLerp(double& ox, double& oy);
struct WorldLerpScope {  // sets the offset for one object's draws, puts the old one back after
    WorldLerpScope(double ox, double oy) { worldLerp(oldX, oldY); setWorldLerp(oldX + ox, oldY + oy); }
    ~WorldLerpScope() { setWorldLerp(oldX, oldY); }
    WorldLerpScope(const WorldLerpScope&) = delete;
    WorldLerpScope& operator=(const WorldLerpScope&) = delete;
    double oldX = 0, oldY = 0;
};
// Snaps a free-mode world rect to whole target pixels (exposed for tests): x0 = round((x + sub) * scale) etc.
void snapWorldRect(float x, float y, float w, float h, float scaleX, float scaleY, double subX, double subY,
                   float& ox, float& oy, float& ow, float& oh);

}  // namespace mvr
