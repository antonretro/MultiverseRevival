#include <cstdlib>
#include "engine/render/TextureCache.h"
#include "engine/assets/SlopeArt.h"
#include "engine/render/PipeGen.h"
#include "engine/platform/Vfs.h"
#include "engine/render/TexturePrefetch.h"
#include "engine/ui/Loading.h"
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <cmath>
#include <filesystem>

namespace mvr {

namespace {
// 1x texture -> its @2x partner (owned by the cache that loaded both).
std::unordered_map<SDL_Texture*, SDL_Texture*>& hdPartners() {
    static std::unordered_map<SDL_Texture*, SDL_Texture*> m;
    return m;
}
int gWorldScale = 1;
}  // namespace

void setWorldHdScale(int scale) { gWorldScale = scale; }
int worldHdScale() { return gWorldScale; }

// The @2x image covers the same sprite at twice the resolution: the .sprite rects stay in 1x units and are scaled
// by the partner's real size ratio (some files are not exactly 2x).
namespace {
std::unordered_map<SDL_Texture*, std::string>& sources() {
    static std::unordered_map<SDL_Texture*, std::string> m;
    return m;
}
// One bit per pixel for the shared atlases only. Build at upload, never read pixels from the GPU.
struct Coverage {
    int width, height, stride;
    std::vector<Uint8> mask;
};
std::unordered_map<SDL_Texture*, Coverage>& coverage() {
    static std::unordered_map<SDL_Texture*, Coverage> table;
    return table;
}
void rememberCoverage(SDL_Texture* tex, SDL_Surface* src, const std::string& name) {
    if (!tex || !src || !src->format || (!src->format->Amask && !src->format->palette) || src->w > 2048 || src->h > 2048 ||
        (name.rfind("Enemy", 0) && name.rfind("Item", 0) && name.rfind("Vehicle", 0) &&
         name.rfind("E_CharginChuck", 0) && name.rfind("MapObject", 0))) return;
    SDL_Surface* rgba = src->format->format == SDL_PIXELFORMAT_RGBA32 ? src :
                        SDL_ConvertSurfaceFormat(src, SDL_PIXELFORMAT_RGBA32, 0);
    if (!rgba) return;
    if (SDL_LockSurface(rgba) == 0) {
        Coverage c{rgba->w, rgba->h, (rgba->w + 7) / 8, {}};
        c.mask.resize(c.stride * c.height);
        for (int y = 0; y < c.height; ++y) {
            const auto* row = static_cast<const Uint8*>(rgba->pixels) + y * rgba->pitch;
            for (int x = 0; x < c.width; ++x)
                if (row[x * 4 + 3]) c.mask[y * c.stride + x / 8] |= 1u << (x % 8);
        }
        SDL_UnlockSurface(rgba);
        coverage()[tex] = std::move(c);
    }
    if (rgba != src) SDL_FreeSurface(rgba);
}
std::set<SDL_Texture*>* gDrawLog = nullptr;
}  // namespace

bool spriteHasPixels(SDL_Texture* tex, int x, int y, int w, int h) {
    if (!tex || x < 0 || y < 0 || w <= 0 || h <= 0) return false;
    const auto it = coverage().find(tex);
    if (it == coverage().end()) {
        int tw = 0, th = 0;
        textureSize(tex, &tw, &th);
        return x <= tw - w && y <= th - h;
    }
    const auto& c = it->second;
    if (x > c.width - w || y > c.height - h) return false;
    for (int row = y; row < y + h; ++row)
        for (int col = x; col < x + w; ++col)
            if (c.mask[row * c.stride + col / 8] & (1u << (col % 8))) return true;
    return false;
}
std::string textureSource(SDL_Texture* tex) {
    auto it = sources().find(tex);
    return it == sources().end() ? std::string() : it->second;
}
void setDrawLog(std::set<SDL_Texture*>* log) { gDrawLog = log; }

// Pictures bigger than the GPU allows (row 41: Android GLES boxes stop at 4096 or 2048 px; the NSMBWii / NSMBU layer
// pictures are up to 12238 px wide) are stored smaller. Such a texture keeps its file's size as its "logical" size: every
// caller's rects stay in file pixels and are scaled to the stored picture here (pick, drawUiPicture, textureSize).
namespace {
std::unordered_map<SDL_Texture*, std::pair<int, int>>& logicalSizes() {
    static std::unordered_map<SDL_Texture*, std::pair<int, int>> m;
    return m;
}
int gMaxTextureOverride = 0;
}  // namespace

void setMaxTextureSizeOverride(int px) { gMaxTextureOverride = std::max(0, px); }

int maxTextureSize(SDL_Renderer* r) {
    if (gMaxTextureOverride > 0) return gMaxTextureOverride;
    SDL_RendererInfo ri;
    if (!r || SDL_GetRendererInfo(r, &ri) != 0) return 0;
    const int w = ri.max_texture_width, h = ri.max_texture_height;  // 0 = no limit (software)
    return w > 0 && h > 0 ? std::min(w, h) : std::max(w, h);
}

void textureSize(SDL_Texture* tex, int* w, int* h) {
    int tw = 0, th = 0;
    if (tex) {
        if (auto it = logicalSizes().find(tex); it != logicalSizes().end()) {
            tw = it->second.first;
            th = it->second.second;
        } else {
            SDL_QueryTexture(tex, nullptr, nullptr, &tw, &th);
        }
    }
    if (w) *w = tw;
    if (h) *h = th;
}

bool textureShrunk(SDL_Texture* tex) { return tex && logicalSizes().count(tex) != 0; }

SDL_Texture* textureFromSurfaceFitted(SDL_Renderer* r, SDL_Surface* s, bool keepLogicalSize) {
    if (!r || !s) return nullptr;
    const int limit = maxTextureSize(r);
    if (limit <= 0 || (s->w <= limit && s->h <= limit)) return SDL_CreateTextureFromSurface(r, s);
    // The largest size that fits, same shape; smoothed (a straight pixel drop would lose thin lines).
    const double k = std::min(static_cast<double>(limit) / s->w, static_cast<double>(limit) / s->h);
    const int nw = std::clamp(static_cast<int>(s->w * k), 1, limit), nh = std::clamp(static_cast<int>(s->h * k), 1, limit);
    SDL_Texture* tex = nullptr;
    if (SDL_Surface* full = SDL_ConvertSurfaceFormat(s, SDL_PIXELFORMAT_ARGB8888, 0)) {
        if (SDL_Surface* small = SDL_CreateRGBSurfaceWithFormat(0, nw, nh, 32, SDL_PIXELFORMAT_ARGB8888)) {
            if (SDL_SoftStretchLinear(full, nullptr, small, nullptr) != 0) SDL_SoftStretch(full, nullptr, small, nullptr);
            tex = SDL_CreateTextureFromSurface(r, small);
            SDL_FreeSurface(small);
        }
        SDL_FreeSurface(full);
    }
    if (!tex) return nullptr;
    SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
    SDL_Log("picture %dx%d over the GPU limit %d: stored at %dx%d", s->w, s->h, limit, nw, nh);
    if (keepLogicalSize) logicalSizes()[tex] = {s->w, s->h};
    return tex;
}

void scaleRectEdges(int x, int y, int w, int h, double sx, double sy, int& ox, int& oy, int& ow, int& oh) {
    // Both edges through the same rounding (review): neighbouring cells share their edge pixel exactly, so a cell never
    // starts 1 px into its neighbour (seam / bleed) when x and w would round different ways.
    const long x0 = std::lround(x * sx), x1 = std::lround((static_cast<double>(x) + w) * sx);
    const long y0 = std::lround(y * sy), y1 = std::lround((static_cast<double>(y) + h) * sy);
    ox = static_cast<int>(x0);
    oy = static_cast<int>(y0);
    ow = static_cast<int>(std::max(1L, x1 - x0));
    oh = static_cast<int>(std::max(1L, y1 - y0));
}

namespace {
// src (in `from`'s logical units) in the pixels of `to` as it is stored.
const SDL_Rect* rectFor(SDL_Texture* from, SDL_Texture* to, const SDL_Rect* src, SDL_Rect& scaled) {
    if (!src) return nullptr;
    int w = 0, h = 0, tw = 0, th = 0;
    textureSize(from, &w, &h);
    SDL_QueryTexture(to, nullptr, nullptr, &tw, &th);
    if (w <= 0 || h <= 0 || (tw == w && th == h)) return src;
    scaleRectEdges(src->x, src->y, src->w, src->h, static_cast<double>(tw) / w, static_cast<double>(th) / h,
                   scaled.x, scaled.y, scaled.w, scaled.h);
    return &scaled;
}
}  // namespace

static SDL_Texture* pick(SDL_Texture* tex, const SDL_Rect* src, SDL_Rect& scaled, const SDL_Rect*& useSrc) {
    if (gDrawLog && tex) gDrawLog->insert(tex);
    useSrc = src;
    if (!tex) return tex;
    auto it = gWorldScale < 2 ? hdPartners().end() : hdPartners().find(tex);
    if (it == hdPartners().end() || !it->second) {
        // No partner: the picture itself, its rect scaled only when it is stored smaller than its file (row 41).
        if (!logicalSizes().empty() && textureShrunk(tex)) useSrc = rectFor(tex, tex, src, scaled);
        return tex;
    }
    int w = 0, h = 0;
    textureSize(tex, &w, &h);
    if (w <= 0 || h <= 0) return tex;
    useSrc = rectFor(tex, it->second, src, scaled);  // by the partner's real size (not always exactly 2x)
    // The partner is drawn in the picture's place: it takes the colour / alpha mod and blend mode callers set on the 1x
    // texture (tints, fades, the derived Marimba Block). Before, an HD style dropped them (row 3: the NSMBU Marimba
    // Block drew as a plain Music Block). The blend mode only when it is a real choice: an RGB-only 1x PNG loads as NONE,
    // and an @2x partner with alpha must keep its own (BLEND) transparency (review).
    Uint8 cr = 255, cg = 255, cb = 255, ca = 255;
    SDL_BlendMode bm = SDL_BLENDMODE_BLEND;
    SDL_GetTextureColorMod(tex, &cr, &cg, &cb);
    SDL_GetTextureAlphaMod(tex, &ca);
    SDL_GetTextureBlendMode(tex, &bm);
    SDL_SetTextureColorMod(it->second, cr, cg, cb);
    SDL_SetTextureAlphaMod(it->second, ca);
    if (bm != SDL_BLENDMODE_NONE) SDL_SetTextureBlendMode(it->second, bm);
    return it->second;
}

namespace {
bool gFree = false;
SDL_Texture* gFreeTarget = nullptr;
double gSubX = 0, gSubY = 0;
SDL_Texture* gWorldTarget = nullptr;
double gLerpX = 0, gLerpY = 0;
// Free transform active for this draw: on, and drawing into the world target (not a preview / thumbnail target).
bool freeNow(SDL_Renderer* r) { return gFree && r && SDL_GetRenderTarget(r) == gFreeTarget; }
// Pixel grid: the interpolation offset in whole game pixels, when drawing into the world target.
bool lerpNow(SDL_Renderer* r) { return (gLerpX != 0 || gLerpY != 0) && gWorldTarget && r && SDL_GetRenderTarget(r) == gWorldTarget; }
SDL_Rect lerped(const SDL_Rect& d) {
    return {d.x + static_cast<int>(std::lround(gLerpX)), d.y + static_cast<int>(std::lround(gLerpY)), d.w, d.h};
}
uint32_t gTint = 0xFFFFFF;
// setWorldTint: the picture's own colour mod times the tint for one copy, put back after (callers' tints keep working).
struct TintApply {
    SDL_Texture* t = nullptr;
    Uint8 r = 255, g = 255, b = 255;
    explicit TintApply(SDL_Texture* tex) {
        if (gTint == 0xFFFFFF || !tex) return;
        t = tex;
        SDL_GetTextureColorMod(t, &r, &g, &b);
        SDL_SetTextureColorMod(t, static_cast<Uint8>(r * ((gTint >> 16) & 255) / 255), static_cast<Uint8>(g * ((gTint >> 8) & 255) / 255),
                               static_cast<Uint8>(b * (gTint & 255) / 255));
    }
    ~TintApply() {
        if (t) SDL_SetTextureColorMod(t, r, g, b);
    }
    TintApply(const TintApply&) = delete;
    TintApply& operator=(const TintApply&) = delete;
};
}  // namespace

void setWorldTint(uint32_t rgb) { gTint = rgb & 0xFFFFFF; }
uint32_t worldTint() { return gTint; }

void setWorldTarget(SDL_Texture* worldTarget) {
    gWorldTarget = worldTarget;
    if (!worldTarget) gLerpX = gLerpY = 0;
}
void setWorldLerp(double ox, double oy) { gLerpX = ox; gLerpY = oy; }
void worldLerp(double& ox, double& oy) { ox = gLerpX; oy = gLerpY; }

void setWorldFree(bool on, SDL_Texture* worldTarget) {
    gFree = on;
    gFreeTarget = worldTarget;
    if (!on) gSubX = gSubY = 0;
}
bool worldFree() { return gFree; }
void setWorldSubpixel(double ox, double oy) { gSubX = ox; gSubY = oy; }
static bool gRough = false;
void setWorldRough(bool on) { gRough = on; }

static int gSpriteLimit = 0, gSpriteCount = 0, gSpriteLast = 0;
static int gFlickerScope = 0;  // 0 none, 1 counted, 2 counted + may flicker
void beginSpriteFrame(int limit) {
    gSpriteLimit = limit > 0 ? limit : 0;
    gSpriteLast = gSpriteCount;
    gSpriteCount = 0;
}
int spriteFrameCount() { return gSpriteLast; }
SpriteFlicker::SpriteFlicker(bool flicker) : prev(gFlickerScope) { gFlickerScope = flicker ? 2 : 1; }
SpriteFlicker::~SpriteFlicker() { gFlickerScope = prev; }
// True: this world picture is skipped this frame (Limit sprite count). Counts it too.
static bool flickerSkip() {
    if (gFlickerScope == 0) return false;
    ++gSpriteCount;
    if (gFlickerScope != 2 || gSpriteLimit <= 0 || gSpriteLast <= gSpriteLimit) return false;
    const float n = static_cast<float>(gSpriteLast);
    // Its own little LCG (review): std::rand() is also the simulation's (Mystery Mushroom costume pick, crate debris), so
    // drawing must not move it, or a live clear run would depend on how often frames are drawn.
    static uint32_t seed = 0x2F6E2B1u;
    seed = seed * 1664525u + 1013904223u;
    return static_cast<float>((seed >> 16) % 100u) < (n - static_cast<float>(gSpriteLimit)) / n * 100.0f;
}
void worldSubpixel(double& ox, double& oy) { ox = gSubX; oy = gSubY; }

static bool gCamOn = false;
static double gCamX = 0, gCamY = 0;
void setWorldCamera(bool on, double fx, double fy) { gCamOn = on; gCamX = fx; gCamY = fy; }
// Round half down: a whole world pixel under a whole-pixel camera (round half away from zero, positive) lands on the tile grid.
int snapScreen(double v) { return gCamOn ? static_cast<int>(std::ceil(v - 0.5)) : static_cast<int>(std::lround(v)); }

int worldScreenX(double x, int cx) { return gCamOn ? snapScreen(x + gLerpX - gCamX) : static_cast<int>(std::lround(x + gLerpX)) - cx; }
int worldScreenY(double y, int cy) { return gCamOn ? snapScreen(y + gLerpY - gCamY) : static_cast<int>(std::lround(y + gLerpY)) - cy; }

WorldDst worldDst(double x, double y, double w, double h, int cx, int cy) {
    WorldDst d;
    if (gCamOn) {
        d.ix = snapScreen(x - gCamX);
        d.iy = snapScreen(y - gCamY);
    } else {
        d.ix = static_cast<int>(std::lround(x)) - cx;
        d.iy = static_cast<int>(std::lround(y)) - cy;
    }
    d.iw = static_cast<int>(std::lround(w));
    d.ih = static_cast<int>(std::lround(h));
    d.fx = static_cast<float>(gCamOn ? x - gCamX : x - cx);
    d.fy = static_cast<float>(gCamOn ? y - gCamY : y - cy);
    d.fw = static_cast<float>(w);
    d.fh = static_cast<float>(h);
    return d;
}

void snapWorldRect(float x, float y, float w, float h, float scaleX, float scaleY, double subX, double subY,
                   float& ox, float& oy, float& ow, float& oh) {
    // Both edges through the same rounding: a shared edge lands on the same target pixel from either side.
    const double x0 = std::floor((x + subX) * scaleX + 0.5), x1 = std::floor((x + w + subX) * scaleX + 0.5);
    const double y0 = std::floor((y + subY) * scaleY + 0.5), y1 = std::floor((y + h + subY) * scaleY + 0.5);
    // Back to world units: SDL multiplies by the renderer scale again, landing on whole target pixels. The 1/64 px bias
    // keeps float error from landing a hair short (534.9999): renderers that truncate the rect (software) would then
    // leave a 1 px seam between tiles; ones that sample pixel centres are not moved by it.
    constexpr double kBias = 1.0 / 64.0;
    ox = static_cast<float>((x0 + kBias) / scaleX);
    oy = static_cast<float>((y0 + kBias) / scaleY);
    ow = static_cast<float>((x1 - x0 + kBias) / scaleX);
    oh = static_cast<float>((y1 - y0 + kBias) / scaleY);
}

static bool snapped(SDL_Renderer* r, float x, float y, float w, float h, SDL_FRect& out) {
    if (!freeNow(r)) return false;
    float sx = 1, sy = 1;
    SDL_RenderGetScale(r, &sx, &sy);
    if (sx <= 0 || sy <= 0) return false;
    if (gRough) {  // x is world - the whole-pixel camera, so flooring it with the offset lands on a whole game pixel
        snapWorldRect(static_cast<float>(std::floor(x + gLerpX)), static_cast<float>(std::floor(y + gLerpY)), w, h, sx, sy, gSubX, gSubY,
                      out.x, out.y, out.w, out.h);
        return true;
    }
    snapWorldRect(x, y, w, h, sx, sy, gSubX + gLerpX, gSubY + gLerpY, out.x, out.y, out.w, out.h);
    return true;
}

int drawWorldRect(SDL_Renderer* r, double x, double y, double w, double h, int cx, int cy, bool fill) {
    SDL_FRect f;
    if (snapped(r, static_cast<float>(x - cx), static_cast<float>(y - cy), static_cast<float>(w), static_cast<float>(h), f))
        return fill ? SDL_RenderFillRectF(r, &f) : SDL_RenderDrawRectF(r, &f);
    const SDL_Rect i{worldScreenX(x, cx), worldScreenY(y, cy), std::max(1, static_cast<int>(std::lround(w))),
                     std::max(1, static_cast<int>(std::lround(h)))};
    return fill ? SDL_RenderFillRect(r, &i) : SDL_RenderDrawRect(r, &i);
}

int drawWorldLine(SDL_Renderer* r, double x0, double y0, double x1, double y1, int cx, int cy) {
    if (freeNow(r))  // exact: the camera's sub-pixel part and the interpolation offset, like the pictures
        return SDL_RenderDrawLineF(r, static_cast<float>(x0 - cx + gSubX + gLerpX), static_cast<float>(y0 - cy + gSubY + gLerpY),
                                   static_cast<float>(x1 - cx + gSubX + gLerpX), static_cast<float>(y1 - cy + gSubY + gLerpY));
    return SDL_RenderDrawLine(r, worldScreenX(x0, cx), worldScreenY(y0, cy), worldScreenX(x1, cx), worldScreenY(y1, cy));
}

// ObjectShadow (beginShadowLayer): the copies drawn inside a ShadowScope while the layer is up, kept to be drawn again as
// shadows (+3, +3, 2.1's colour) under the layer when it ends.
namespace {
struct ShadowCopy {
    SDL_Texture* t;
    SDL_Rect src;
    bool hasSrc;
    SDL_FRect dst;
    double angle;
    int flip;
    Uint8 alpha;  // the picture's own alpha mod as drawn (a fading object casts a fading shadow)
};
std::vector<ShadowCopy> gShadowCopies;
bool gShadowLayer = false;
int gShadowScope = 0;
bool gShadowGrey = false;
SDL_Texture* gLayer = nullptr;
SDL_Texture* gLayerPrev = nullptr;
SDL_FRect rectF(const SDL_Rect& d) {
    return {static_cast<float>(d.x), static_cast<float>(d.y), static_cast<float>(d.w), static_cast<float>(d.h)};
}
void shadowCapture(SDL_Renderer* r, SDL_Texture* t, const SDL_Rect* s, const SDL_FRect& d, double angle, int flip) {
    if (!gShadowLayer || gShadowScope == 0 || !t || !r || SDL_GetRenderTarget(r) != gLayer) return;
    Uint8 a = 255;
    SDL_GetTextureAlphaMod(t, &a);
    if (a == 0) return;
    gShadowCopies.push_back({t, s ? *s : SDL_Rect{}, s != nullptr, d, angle, flip, a});
}
}  // namespace

int drawTexture(SDL_Renderer* r, SDL_Texture* tex, const SDL_Rect* src, const SDL_Rect* dst) {
    if (flickerSkip()) return 0;
    SDL_Rect scaled;
    const SDL_Rect* s = nullptr;
    SDL_Texture* t = pick(tex, src, scaled, s);
    const TintApply tint(t);
    SDL_FRect f;
    if (dst && snapped(r, static_cast<float>(dst->x), static_cast<float>(dst->y), static_cast<float>(dst->w),
                       static_cast<float>(dst->h), f)) {
        shadowCapture(r, t, s, f, 0.0, 0);
        return SDL_RenderCopyF(r, t, s, &f);
    }
    if (dst && lerpNow(r)) {
        const SDL_Rect l = lerped(*dst);
        shadowCapture(r, t, s, rectF(l), 0.0, 0);
        return SDL_RenderCopy(r, t, s, &l);
    }
    if (dst) shadowCapture(r, t, s, rectF(*dst), 0.0, 0);
    return SDL_RenderCopy(r, t, s, dst);
}

int drawUiPicture(SDL_Renderer* r, SDL_Texture* tex, const SDL_Rect* src, const SDL_Rect* dst, bool hd) {
    if (hd && tex) {
        const auto it = hdPartners().find(tex);
        if (it != hdPartners().end() && it->second) {
            SDL_Texture* p = it->second;
            int w = 0, h = 0, hw = 0, hh = 0;
            textureSize(tex, &w, &h);  // the file's size (a picture over the GPU limit is stored smaller)
            SDL_QueryTexture(p, nullptr, nullptr, &hw, &hh);
            if (w > 0 && h > 0 && hw > 0 && hh > 0) {
                Uint8 cr = 255, cg = 255, cb = 255, ca = 255;
                SDL_GetTextureColorMod(tex, &cr, &cg, &cb);
                SDL_GetTextureAlphaMod(tex, &ca);
                SDL_SetTextureColorMod(p, cr, cg, cb);
                SDL_SetTextureAlphaMod(p, ca);
                SDL_SetTextureScaleMode(p, SDL_ScaleModeLinear);  // native-resolution art, drawn smoothly
                SDL_Rect scaled;
                return SDL_RenderCopy(r, p, rectFor(tex, p, src, scaled), dst);  // both edges rounded (rectFor)
            }
        }
    }
    SDL_Rect scaled;
    return SDL_RenderCopy(r, tex, textureShrunk(tex) ? rectFor(tex, tex, src, scaled) : src, dst);
}

// A rotated / flipped copy at the renderer's real resolution (#98, ours). SDL2's software renderer does RenderCopyEx in
// logical units: it scales the source down to the logical rect, rotates / flips that, and only then blows it up by the
// renderer scale (SDL_render_sw.c SW_RenderCopyEx + Blit_to_Screen). An @2x partner drawn that way lost all its detail:
// the right-facing One-Way Wall was sharp and the three rotated ones were 1x pixel blocks, and a flipped HD sprite too.
// Drawing with the scale at 1 and the rect in real pixels gives the same place and size on every renderer and keeps
// the partner's pixels. An unrotated, unflipped copy is a plain copy (the same path as drawTexture).
static int copyExReal(SDL_Renderer* r, SDL_Texture* t, const SDL_Rect* s, const SDL_FRect* f, double angle, int flip) {
    const auto fl = static_cast<SDL_RendererFlip>(flip);
    float sx = 1, sy = 1;
    SDL_RenderGetScale(r, &sx, &sy);
    if (!f || (angle == 0.0 && fl == SDL_FLIP_NONE) || (sx == 1.0f && sy == 1.0f) || sx <= 0 || sy <= 0)
        return SDL_RenderCopyExF(r, t, s, f, angle, nullptr, fl);
    const SDL_FRect real{f->x * sx, f->y * sy, f->w * sx, f->h * sy};
    SDL_RenderSetScale(r, 1.0f, 1.0f);
    const int rc = SDL_RenderCopyExF(r, t, s, &real, angle, nullptr, fl);
    SDL_RenderSetScale(r, sx, sy);
    return rc;
}
static SDL_FRect toF(const SDL_Rect& d) {
    return {static_cast<float>(d.x), static_cast<float>(d.y), static_cast<float>(d.w), static_cast<float>(d.h)};
}

int drawTextureEx(SDL_Renderer* r, SDL_Texture* tex, const SDL_Rect* src, const SDL_Rect* dst, double angle, int flip) {
    if (flickerSkip()) return 0;
    SDL_Rect scaled;
    const SDL_Rect* s = nullptr;
    SDL_Texture* t = pick(tex, src, scaled, s);
    const TintApply tint(t);
    SDL_FRect f;
    if (dst && snapped(r, static_cast<float>(dst->x), static_cast<float>(dst->y), static_cast<float>(dst->w),
                       static_cast<float>(dst->h), f)) {
        shadowCapture(r, t, s, f, angle, flip);
        return copyExReal(r, t, s, &f, angle, flip);
    }
    if (dst && lerpNow(r)) {
        const SDL_FRect l = toF(lerped(*dst));
        shadowCapture(r, t, s, l, angle, flip);
        return copyExReal(r, t, s, &l, angle, flip);
    }
    if (!dst) return SDL_RenderCopyEx(r, t, s, nullptr, angle, nullptr, static_cast<SDL_RendererFlip>(flip));
    const SDL_FRect d = toF(*dst);
    shadowCapture(r, t, s, d, angle, flip);
    return copyExReal(r, t, s, &d, angle, flip);
}

int drawTexture(SDL_Renderer* r, SDL_Texture* tex, const SDL_Rect* src, const WorldDst& d) {
    if (!freeNow(r)) {
        if (lerpNow(r)) {  // round the drawn position (position + offset), not each part
            const SDL_Rect i{snapScreen(d.fx + gLerpX), snapScreen(d.fy + gLerpY), d.iw, d.ih};
            const double keepX = gLerpX, keepY = gLerpY;
            gLerpX = gLerpY = 0;
            const int rc = drawTexture(r, tex, src, &i);
            gLerpX = keepX;
            gLerpY = keepY;
            return rc;
        }
        const SDL_Rect i{d.ix, d.iy, d.iw, d.ih};
        return drawTexture(r, tex, src, &i);
    }
    if (flickerSkip()) return 0;  // (the paths above count in the SDL_Rect overload)
    SDL_Rect scaled;
    const SDL_Rect* s = nullptr;
    SDL_Texture* t = pick(tex, src, scaled, s);
    const TintApply tint(t);
    SDL_FRect f;
    snapped(r, d.fx, d.fy, d.fw, d.fh, f);
    shadowCapture(r, t, s, f, 0.0, 0);
    return SDL_RenderCopyF(r, t, s, &f);
}

int drawTextureEx(SDL_Renderer* r, SDL_Texture* tex, const SDL_Rect* src, const WorldDst& d, double angle, int flip) {
    if (!freeNow(r)) {
        if (lerpNow(r)) {  // round the drawn position (position + offset), not each part
            const SDL_Rect i{snapScreen(d.fx + gLerpX), snapScreen(d.fy + gLerpY), d.iw, d.ih};
            const double keepX = gLerpX, keepY = gLerpY;
            gLerpX = gLerpY = 0;
            const int rc = drawTextureEx(r, tex, src, &i, angle, flip);
            gLerpX = keepX;
            gLerpY = keepY;
            return rc;
        }
        const SDL_Rect i{d.ix, d.iy, d.iw, d.ih};
        return drawTextureEx(r, tex, src, &i, angle, flip);
    }
    if (flickerSkip()) return 0;  // (the paths above count in the SDL_Rect overload)
    SDL_Rect scaled;
    const SDL_Rect* s = nullptr;
    SDL_Texture* t = pick(tex, src, scaled, s);
    const TintApply tint(t);
    SDL_FRect f;
    snapped(r, d.fx, d.fy, d.fw, d.fh, f);
    shadowCapture(r, t, s, f, angle, flip);
    return copyExReal(r, t, s, &f, angle, flip);
}

ShadowScope::ShadowScope(bool on) : on_(on) {
    if (on_) ++gShadowScope;
}
ShadowScope::~ShadowScope() {
    if (on_) --gShadowScope;
}

bool beginShadowLayer(SDL_Renderer* r, bool greyOnBlack) {
    if (gShadowLayer || !r || !gWorldTarget || SDL_GetRenderTarget(r) != gWorldTarget) return false;
    Uint32 fmt = 0;
    int w = 0, h = 0;
    if (SDL_QueryTexture(gWorldTarget, &fmt, nullptr, &w, &h) != 0 || w <= 0 || h <= 0) return false;
    Uint32 lf = 0;
    int lw = 0, lh = 0;
    if (gLayer) SDL_QueryTexture(gLayer, &lf, nullptr, &lw, &lh);
    if (!gLayer || lw != w || lh != h || lf != fmt) {
        if (gLayer) SDL_DestroyTexture(gLayer);
        gLayer = SDL_CreateTexture(r, fmt, SDL_TEXTUREACCESS_TARGET, w, h);
        if (!gLayer) return false;
        SDL_SetTextureScaleMode(gLayer, SDL_ScaleModeNearest);
    }
    float sx = 1, sy = 1;
    SDL_RenderGetScale(r, &sx, &sy);
    if (SDL_SetRenderTarget(r, gLayer) != 0) return false;
    SDL_RenderSetScale(r, sx, sy);  // a new target starts at scale 1 (SDL2)
    SDL_RenderSetViewport(r, nullptr);
    Uint8 cr = 0, cg = 0, cb = 0, ca = 255;
    SDL_GetRenderDrawColor(r, &cr, &cg, &cb, &ca);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 0);
    SDL_RenderClear(r);
    SDL_SetRenderDrawColor(r, cr, cg, cb, ca);
    gLayerPrev = gWorldTarget;
    gWorldTarget = gLayer;
    if (gFree && gFreeTarget == gLayerPrev) gFreeTarget = gLayer;
    gShadowCopies.clear();
    gShadowGrey = greyOnBlack;
    gShadowLayer = true;
    return true;
}

void endShadowLayer(SDL_Renderer* r) {
    if (!gShadowLayer) return;
    gShadowLayer = false;
    float sx = 1, sy = 1;
    SDL_RenderGetScale(r, &sx, &sy);
    SDL_SetRenderTarget(r, gLayerPrev);
    SDL_RenderSetScale(r, sx, sy);
    SDL_RenderSetViewport(r, nullptr);
    if (gFreeTarget == gLayer) gFreeTarget = gLayerPrev;
    gWorldTarget = gLayerPrev;
    // The shadows: each captured copy again, 3 game px right and down, in 2.1's colour (FUN_005a6590 [C]: 0xA0555555 over
    // a black background, else 0x47000000), on the world target under the layer (priority 16: under the tiles).
    const Uint8 c = gShadowGrey ? 0x55 : 0x00, a = gShadowGrey ? 0xA0 : 0x47;
    for (const ShadowCopy& sc : gShadowCopies) {
        Uint8 r0 = 255, g0 = 255, b0 = 255, a0 = 255;
        SDL_BlendMode bm = SDL_BLENDMODE_BLEND;
        SDL_GetTextureColorMod(sc.t, &r0, &g0, &b0);
        SDL_GetTextureAlphaMod(sc.t, &a0);
        SDL_GetTextureBlendMode(sc.t, &bm);
        SDL_SetTextureColorMod(sc.t, c, c, c);
        SDL_SetTextureAlphaMod(sc.t, static_cast<Uint8>(a * sc.alpha / 255));
        SDL_SetTextureBlendMode(sc.t, SDL_BLENDMODE_BLEND);
        SDL_FRect d = sc.dst;
        d.x += 3.0f;
        d.y += 3.0f;
        copyExReal(r, sc.t, sc.hasSrc ? &sc.src : nullptr, &d, sc.angle, sc.flip);
        SDL_SetTextureColorMod(sc.t, r0, g0, b0);
        SDL_SetTextureAlphaMod(sc.t, a0);
        SDL_SetTextureBlendMode(sc.t, bm);
    }
    gShadowCopies.clear();
    // The layer over it, premultiplied (it was drawn onto transparent black, so its colours already carry their alpha):
    // the same result as drawing straight onto the world target, additive copies included. A renderer without custom
    // blend modes falls back to plain blending (semi-transparent edges a little darker).
    static const SDL_BlendMode kPremultiplied =
        SDL_ComposeCustomBlendMode(SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_BLENDOPERATION_ADD, SDL_BLENDFACTOR_ONE,
                                   SDL_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_BLENDOPERATION_ADD);
    if (SDL_SetTextureBlendMode(gLayer, kPremultiplied) != 0) SDL_SetTextureBlendMode(gLayer, SDL_BLENDMODE_BLEND);
    SDL_RenderSetScale(r, 1.0f, 1.0f);
    SDL_RenderCopy(r, gLayer, nullptr, nullptr);
    SDL_RenderSetScale(r, sx, sy);
}

bool shadowLayerActive() { return gShadowLayer; }

void releaseShadowLayer() {
    if (gShadowLayer || !gLayer) return;  // never mid-frame
    SDL_DestroyTexture(gLayer);
    gLayer = nullptr;
    gShadowCopies.clear();
    gShadowCopies.shrink_to_fit();
}

TextureCache::~TextureCache() { forgetTextures(); }

void TextureCache::forgetTextures() {
    forgetTextures("", "");
    cache_.clear();
    hdCount_ = 0;  // (counts the @2x partners loaded; they went with their pictures)
}

void TextureCache::forgetTextures(const std::string& prefix, const std::string& keep) {
    for (auto it = cache_.begin(); it != cache_.end();) {
        const std::string& name = it->first;
        SDL_Texture* tex = it->second;
        if (name.rfind(prefix, 0) != 0 || (!keep.empty() && name.rfind(keep, 0) == 0)) { ++it; continue; }
        it = cache_.erase(it);
        if (!tex) continue;
        if (auto hd = hdPartners().find(tex); hd != hdPartners().end()) {
            if (hd->second) { SDL_DestroyTexture(hd->second); --hdCount_; }
            hdPartners().erase(hd);
        }
        coverage().erase(tex);
        sources().erase(tex);
        logicalSizes().erase(tex);
        SDL_DestroyTexture(tex);
    }
}

void TextureCache::setSearchTiers(std::vector<std::vector<std::string>> tiers) {
    tiers_ = std::move(tiers);
    dirs_.clear();
    for (const auto& t : tiers_)
        for (const auto& d : t)
            if (std::find(dirs_.begin(), dirs_.end(), d) == dirs_.end()) dirs_.push_back(d);
    exists_.clear();
    themed_.clear();
}

std::string TextureCache::pathOf(const std::string& name) const {
    for (const auto& dir : dirsFor(name)) {
        const auto p = std::filesystem::path(dir) / (name + ".png");
        if (vfs::exists(p)) return p.string();
    }
    return "";
}

bool TextureCache::exists(const std::string& name) const {
    if (auto it = cache_.find(name); it != cache_.end()) return it->second != nullptr;
    if (auto it = exists_.find(name); it != exists_.end()) return it->second;
    bool found = false;
    for (const auto& dir : dirsFor(name))
        if (vfs::exists(std::filesystem::path(dir) / (name + ".png"))) { found = true; break; }
    exists_[name] = found;
    return found;
}

TextureCache::Found TextureCache::findThemed(const std::string& base, const std::vector<std::string>& suffixes,
                                             const std::string& plain, const std::string& sep, const std::string& fitsTag,
                                             const DirCheck& fits) const {
    std::string key = fits ? fitsTag : std::string();
    key += '\x1d';
    key += base;
    key += '\x1f';
    for (const auto& s : suffixes) { key += s; key += '\x1e'; }
    key += '\x1f';
    key += plain;
    key += '\x1f';
    key += sep;
    if (auto it = themed_.find(key); it != themed_.end()) return it->second;
    return themed_[key] = findThemedUncached(base, suffixes, plain, sep, fits);
}

TextureCache::Found TextureCache::findThemedUncached(const std::string& base, const std::vector<std::string>& suffixes,
                                                     const std::string& plain, const std::string& sep, const DirCheck& fits) const {
    // Overworld and plain sheets recur for every theme. Cache file probes by
    // folder as well as name so a frame filter cannot leak across tiers.
    auto in = [this](const std::vector<std::string>& dirs, const std::string& name) {
        for (const auto& dir : dirs) {
            const std::string key = dir + '\0' + name;
            auto [it, fresh] = exists_.try_emplace(key, false);
            if (fresh) it->second = vfs::exists(std::filesystem::path(dir) / (name + ".png"));
            if (it->second) return true;
        }
        return false;
    };
    for (size_t t = 0; t < tiers_.size(); ++t) {
        std::vector<std::string> filtered;
        if (fits)
            for (const auto& dir : tiers_[t])
                if (fits(dir)) filtered.push_back(dir);
        const auto& tier = fits ? filtered : tiers_[t];
        for (size_t i = 0; i < suffixes.size(); ++i)
            if (!suffixes[i].empty() && in(tier, base + sep + suffixes[i])) return {base + sep + suffixes[i], static_cast<int>(i), static_cast<int>(t)};
        if (in(tier, base + sep + "Overworld")) return {base + sep + "Overworld", -1, static_cast<int>(t)};
        if (!plain.empty() && in(tier, plain)) return {plain, -2, static_cast<int>(t)};
    }
    // N-30: no fitting folder has any picture (SMWE: its Enemy.sprite sits beside EnemySnow / Castle / GhostHouse only, its
    // Overworld comes from SMW with another table): a picture with odd frames beats an invisible enemy, so the old answer.
    if (fits) return findThemedUncached(base, suffixes, plain, sep, {});
    return {};
}

// Fallback for styles with no colored pipe atlas. NES swatches supply hue;
// the current style supplies silhouette, saturation, luminance and alpha.
SDL_Texture* TextureCache::pipeTint(const std::string& name, int color) {
    if (color < 1 || color > 3) return get(name);
    const std::string key = "#pipe:" + std::to_string(color) + ":" + name;
    if (auto it = cache_.find(key); it != cache_.end()) return it->second;
    // Colour 1 / 2 / 3 = orange / blue / red, the order of Demo 2.1's Pipe.png [C] (the first version had green / red / blue: a guess).
    constexpr int swatches[][3] = {{255, 160, 48}, {40, 56, 255}, {240, 48, 24}};
    const auto& swatch = swatches[color - 1];
    const int swatchMin = std::min({swatch[0], swatch[1], swatch[2]});
    const int swatchRange = std::max({swatch[0], swatch[1], swatch[2]}) - swatchMin;
    auto tint = [&](const std::filesystem::path& path) -> SDL_Texture* {
        SDL_Surface* raw = vfs::loadSurface(path);
        if (!raw) return nullptr;
        SDL_Surface* pixels = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_RGBA32, 0);
        SDL_FreeSurface(raw);
        if (!pixels) return nullptr;
        for (int y = 0; y < pixels->h; ++y) {
            auto* row = static_cast<Uint8*>(pixels->pixels) + y * pixels->pitch;
            for (int x = 0; x < pixels->w; ++x) {
                auto* p = row + x * 4;
                if (!p[3]) continue;
                const int low = std::min({p[0], p[1], p[2]});
                const int range = std::max({p[0], p[1], p[2]}) - low;
                for (int c = 0; c < 3; ++c)
                    p[c] = static_cast<Uint8>(low + (range * (swatch[c] - swatchMin) + swatchRange / 2) / swatchRange);
            }
        }
        SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer_, pixels);
        SDL_FreeSurface(pixels);
        return texture;
    };
    SDL_Texture* result = nullptr;
    for (const auto& dir : dirs_) {
        const auto path = std::filesystem::path(dir) / (name + ".png");
        if (!vfs::exists(path)) continue;
        result = tint(path);
        const auto hdPath = std::filesystem::path(dir) / (name + "@2x.png");
        if (result && hd_ && vfs::exists(hdPath))
            if (SDL_Texture* partner = tint(hdPath)) hdPartners()[result] = partner;
        break;
    }
    cache_[key] = result;
    return result;
}

// A surface as RGBA8 pixels (empty on failure).
static slopeart::Image toImage(SDL_Surface* raw) {
    slopeart::Image im;
    if (!raw) return im;
    SDL_Surface* s = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_RGBA32, 0);
    if (!s) return im;
    im.w = s->w;
    im.h = s->h;
    im.px.resize(static_cast<size_t>(s->w) * s->h * 4);
    for (int y = 0; y < s->h; ++y)
        std::copy_n(static_cast<const Uint8*>(s->pixels) + static_cast<size_t>(y) * s->pitch, static_cast<size_t>(s->w) * 4,
                    im.px.begin() + static_cast<size_t>(y) * s->w * 4);
    SDL_FreeSurface(s);
    return im;
}

static SDL_Texture* toTexture(SDL_Renderer* r, const slopeart::Image& im) {
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, im.w, im.h, 32, SDL_PIXELFORMAT_RGBA32);
    if (!s) return nullptr;
    for (int y = 0; y < im.h; ++y)
        std::copy_n(im.px.begin() + static_cast<size_t>(y) * im.w * 4, static_cast<size_t>(im.w) * 4,
                    static_cast<Uint8*>(s->pixels) + static_cast<size_t>(y) * s->pitch);
    SDL_Texture* t = SDL_CreateTextureFromSurface(r, s);
    SDL_FreeSurface(s);
    return t;
}

SDL_Texture* TextureCache::slopeSheet(const std::string& key, const std::string& tileImage) {
    if (auto it = cache_.find(key); it != cache_.end()) return it->second;
    if (exists(key)) return get(key);  // hand-made art wins
    SDL_Texture* result = nullptr;
    for (const auto& dir : dirs_) {
        const auto path = std::filesystem::path(dir) / (tileImage + ".png");
        if (!vfs::exists(path)) continue;
        const slopeart::Image sheet = toImage(vfs::loadSurface(path));
        if (sheet.empty()) break;
        slopeart::Analysis a = slopeart::analyse(sheet, 1);
        slopeart::overrideFor(key, a);
        result = toTexture(renderer_, slopeart::makeSheet(sheet, 1, a));
        const auto hdPath = std::filesystem::path(dir) / (tileImage + "@2x.png");
        if (result && hd_ && vfs::exists(hdPath)) {
            const slopeart::Image hd = toImage(vfs::loadSurface(hdPath));
            const int scale = hd.empty() ? 0 : std::max(1, (hd.w + 128) / 256);  // a 16-tile sheet: 256 px at 1x
            if (scale >= 2)
                if (SDL_Texture* partner = toTexture(renderer_, slopeart::makeSheet(hd, scale, a))) hdPartners()[result] = partner;
        }
        break;
    }
    cache_[key] = result;
    return result;
}

static bool loadPipeImage(const std::string& path, pipegen::Image& out) {
    SDL_Surface* raw = vfs::loadSurface(path);
    if (!raw) return false;
    SDL_Surface* s = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_RGBA32, 0);
    SDL_FreeSurface(raw);
    if (!s) return false;
    out.w = s->w;
    out.h = s->h;
    out.px.resize(static_cast<size_t>(s->w) * s->h * 4);
    for (int y = 0; y < s->h; ++y)
        std::copy_n(static_cast<const Uint8*>(s->pixels) + static_cast<size_t>(y) * s->pitch, static_cast<size_t>(s->w) * 4,
                    out.px.begin() + static_cast<size_t>(y) * s->w * 4);
    SDL_FreeSurface(s);
    return true;
}

bool TextureCache::pipeFileFollowsOrder(const std::string& file) {
    const std::string key = "#pipeorder:" + file;
    if (auto it = exists_.find(key); it != exists_.end()) return it->second;
    pipegen::Image im;
    const bool ok = !file.empty() && loadPipeImage(file, im) && pipegen::followsColourOrder(im);
    exists_[key] = ok;
    return ok;
}

bool TextureCache::hasHdPartner(SDL_Texture* tex) {
    const auto it = hdPartners().find(tex);
    return it != hdPartners().end() && it->second;
}

SDL_Texture* TextureCache::pipeGenerated(const std::string& sheet, const std::string& refFile, int color, bool* hasCrossing) {
    const std::string& refSheet = refFile;
    const std::string key = "#pipegen:" + std::to_string(color) + ":" + refSheet + ":" + sheet;
    const std::string crossKey = "#pipegen-cross:" + key;
    if (auto it = cache_.find(key); it != cache_.end()) {
        if (hasCrossing) { const auto c = exists_.find(crossKey); *hasCrossing = c != exists_.end() && c->second; }
        return it->second;
    }
    // One image (the 1x sheet or its @2x partner): crossing built when missing, recoloured when asked, as a texture.
    pipegen::Image ref;
    bool refLoaded = false;
    auto build = [&](const std::string& path, bool& crossing) -> SDL_Texture* {
        pipegen::Image im;
        if (path.empty() || !loadPipeImage(path, im)) return nullptr;
        pipegen::addCrossing(im);
        crossing = true;
        for (int t : pipegen::kCrossTiles) crossing = crossing && !pipegen::tileEmpty(im, t);
        bool ok = color == 0;
        if (color >= 1 && color <= 3 && !refSheet.empty()) {
            if (!refLoaded) refLoaded = loadPipeImage(refSheet, ref);
            ok = refLoaded && pipegen::recolour(im, ref, color);
        }
        if (!ok) return nullptr;
        SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, im.w, im.h, 32, SDL_PIXELFORMAT_RGBA32);
        if (!s) return nullptr;
        for (int y = 0; y < im.h; ++y)
            std::copy_n(im.px.begin() + static_cast<size_t>(y) * im.w * 4, static_cast<size_t>(im.w) * 4,
                        static_cast<Uint8*>(s->pixels) + static_cast<size_t>(y) * s->pitch);
        SDL_Texture* t = SDL_CreateTextureFromSurface(renderer_, s);
        SDL_FreeSurface(s);
        return t;
    };
    bool crossing = false;
    const std::string path = pathOf(sheet);
    SDL_Texture* result = build(path, crossing);
    if (result && hd_ && path.size() > 4) {  // the @2x partner, like pipeTint: recoloured / crossing-built the same way, registered
        const std::string hdPath = path.substr(0, path.size() - 4) + "@2x.png";
        if (vfs::exists(hdPath)) {
            bool hdCrossing = false;
            if (SDL_Texture* partner = build(hdPath, hdCrossing)) hdPartners()[result] = partner;
        }
    }
    cache_[key] = result;  // (a failed one is remembered too: the caller falls back)
    exists_[crossKey] = result && crossing;
    if (hasCrossing) *hasCrossing = result && crossing;
    return result;
}

bool TextureCache::tilesAreGrey(const std::string& name, std::initializer_list<int> tileIds) {
    for (const auto& dir : dirs_) {
        const auto path = std::filesystem::path(dir) / (name + ".png");
        if (!vfs::exists(path)) continue;
        SDL_Surface* raw = vfs::loadSurface(path);
        if (!raw) return false;
        SDL_Surface* pixels = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_RGBA32, 0);
        SDL_FreeSurface(raw);
        if (!pixels) return false;
        const int ts = std::max(1, pixels->w / 16);
        bool seen = false, hued = false;
        for (int id : tileIds) {
            const int x0 = (id % 16) * ts, y0 = (id / 16) * ts;
            if (x0 + ts > pixels->w || y0 + ts > pixels->h) continue;
            for (int y = y0; y < y0 + ts && !hued; ++y) {
                const auto* row = static_cast<const Uint8*>(pixels->pixels) + y * pixels->pitch;
                for (int x = x0; x < x0 + ts; ++x) {
                    const Uint8* p = row + x * 4;
                    if (p[3] <= 8) continue;
                    seen = true;
                    if (std::max({p[0], p[1], p[2]}) - std::min({p[0], p[1], p[2]}) > 24) { hued = true; break; }
                }
            }
        }
        SDL_FreeSurface(pixels);
        return seen && !hued;
    }
    return false;
}

bool TextureCache::tileHasArt(const std::string& name, int tileId) {
    const std::string prefix = "#tile:" + name + ":";
    const std::string key = prefix + std::to_string(tileId);
    if (auto it = exists_.find(key); it != exists_.end()) return it->second;
    if (exists_.find(prefix) != exists_.end()) return false;
    exists_[prefix] = true;
    for (const auto& dir : dirs_) {
        const auto path = std::filesystem::path(dir) / (name + ".png");
        if (!vfs::exists(path)) continue;
        SDL_Surface* raw = vfs::loadSurface(path);
        if (!raw) break;
        SDL_Surface* pixels = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_RGBA32, 0);
        SDL_FreeSurface(raw);
        if (!pixels) break;
        const int ts = std::max(1, pixels->w / 16);  // the real tile size: 16 columns per sheet (an HD sheet has bigger tiles)
        for (int row = 0; row < pixels->h / ts; ++row) {
            for (int col = 0; col < std::min(16, pixels->w / ts); ++col) {
                bool visible = false;
                for (int y = 0; y < ts && !visible; ++y) {
                    const auto* p = static_cast<const Uint8*>(pixels->pixels) + (row * ts + y) * pixels->pitch + col * ts * 4;
                    for (int x = 0; x < ts; ++x) if (p[x * 4 + 3] > 8) { visible = true; break; }
                }
                exists_[prefix + std::to_string(row * 16 + col)] = visible;
            }
        }
        SDL_FreeSurface(pixels);
        break;
    }
    const auto it = exists_.find(key);
    return it != exists_.end() && it->second;
}

SDL_Texture* TextureCache::get(const std::string& name) {
    if (auto it = cache_.find(name); it != cache_.end()) return it->second;
    static const bool timing = std::getenv("MVR_TIMING") != nullptr;  // log what a first use costs (decode + upload)
    const Uint64 t0 = timing ? SDL_GetPerformanceCounter() : 0;
    struct Log {
        bool on; Uint64 t0; const std::string& name;
        ~Log() { if (on) SDL_Log("  texture %s: %.1f ms", name.c_str(), (SDL_GetPerformanceCounter() - t0) * 1000.0 / SDL_GetPerformanceFrequency()); }
    } log{timing, t0, name};
    SDL_Texture* tex = nullptr;
    for (const auto& dir : dirsFor(name)) {
        auto p = std::filesystem::path(dir) / (name + ".png");
        if (!vfs::exists(p)) continue;
        // Row 41: a picture over the GPU's size limit is stored smaller (textureFromSurfaceFitted) instead of failing; the
        // 3DS keeps its own path (vfs::loadTexture: make_3ds_data.py pre-shrunk files at their original size).
#ifdef __3DS__
        auto load = [&](const std::filesystem::path& f, bool) { return vfs::loadTexture(renderer_, f); };
        auto upload = [&](SDL_Surface* s) { return SDL_CreateTextureFromSurface(renderer_, s); };
#else
        auto load = [&](const std::filesystem::path& f, bool keepLogical) -> SDL_Texture* {
            SDL_Surface* s = vfs::loadSurface(f);
            if (!s) return nullptr;
            SDL_Texture* t = textureFromSurfaceFitted(renderer_, s, keepLogical);
            if (keepLogical) rememberCoverage(t, s, name);
            SDL_FreeSurface(s);
            return t;
        };
        auto upload = [&](SDL_Surface* s) { return textureFromSurfaceFitted(renderer_, s, true); };
#endif
        if (!hd_)  // decoded in the background by the theme picker (TexturePrefetch): only the upload is left
            if (SDL_Surface* pre = prefetch::take(p)) {
                tex = upload(pre);
                rememberCoverage(tex, pre, name);
                SDL_FreeSurface(pre);
            }
        if (!tex) tex = load(p, true);
        if (tex) sources()[tex] = p.string();
        if (!tex) SDL_Log("IMG_LoadTexture failed for %s: %s", p.string().c_str(), IMG_GetError());
        else if (hd_) {
            // Same folder only: an @2x file belongs to the image next to it. A partner over the GPU limit is stored
            // smaller with no logical size: pick scales rects by the partner's real size, so it still lines up.
            const auto hdPath = std::filesystem::path(dir) / (name + "@2x.png");
            if (vfs::exists(hdPath))
                if (SDL_Texture* hd = load(hdPath, false)) {
                    hdPartners()[tex] = hd;
                    ++hdCount_;
                }
        }
        break;
    }
    if (!tex) SDL_Log("Texture not found: %s", name.c_str());
    cache_[name] = tex;
    if (tex) loading::pump();  // b6-loadfix: a level load reads dozens of pictures; the loading card keeps moving between them
    return tex;
}

}  // namespace mvr
