#include "engine/render/TextureCache.h"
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
static SDL_Texture* pick(SDL_Texture* tex, const SDL_Rect* src, SDL_Rect& scaled, const SDL_Rect*& useSrc) {
    useSrc = src;
    if (gWorldScale < 2 || !tex) return tex;
    auto it = hdPartners().find(tex);
    if (it == hdPartners().end() || !it->second) return tex;
    int w = 0, h = 0, hw = 0, hh = 0;
    SDL_QueryTexture(tex, nullptr, nullptr, &w, &h);
    SDL_QueryTexture(it->second, nullptr, nullptr, &hw, &hh);
    if (w <= 0 || h <= 0) return tex;
    if (src) {
        const double sx = static_cast<double>(hw) / w, sy = static_cast<double>(hh) / h;
        scaled = {static_cast<int>(std::lround(src->x * sx)), static_cast<int>(std::lround(src->y * sy)),
                  static_cast<int>(std::lround(src->w * sx)), static_cast<int>(std::lround(src->h * sy))};
        useSrc = &scaled;
    }
    return it->second;
}

namespace {
bool gFree = false;
SDL_Texture* gFreeTarget = nullptr;
double gSubX = 0, gSubY = 0;
// Free transform active for this draw: on, and drawing into the world target (not a preview / thumbnail target).
bool freeNow(SDL_Renderer* r) { return gFree && r && SDL_GetRenderTarget(r) == gFreeTarget; }
}  // namespace

void setWorldFree(bool on, SDL_Texture* worldTarget) {
    gFree = on;
    gFreeTarget = worldTarget;
    if (!on) gSubX = gSubY = 0;
}
bool worldFree() { return gFree; }
void setWorldSubpixel(double ox, double oy) { gSubX = ox; gSubY = oy; }
void worldSubpixel(double& ox, double& oy) { ox = gSubX; oy = gSubY; }

WorldDst worldDst(double x, double y, double w, double h, int cx, int cy) {
    WorldDst d;
    d.ix = static_cast<int>(std::lround(x)) - cx;
    d.iy = static_cast<int>(std::lround(y)) - cy;
    d.iw = static_cast<int>(std::lround(w));
    d.ih = static_cast<int>(std::lround(h));
    d.fx = static_cast<float>(x - cx);
    d.fy = static_cast<float>(y - cy);
    d.fw = static_cast<float>(w);
    d.fh = static_cast<float>(h);
    return d;
}

void snapWorldRect(float x, float y, float w, float h, float scaleX, float scaleY, double subX, double subY,
                   float& ox, float& oy, float& ow, float& oh) {
    // Both edges through the same rounding: a shared edge lands on the same target pixel from either side.
    const double x0 = std::floor((x + subX) * scaleX + 0.5), x1 = std::floor((x + w + subX) * scaleX + 0.5);
    const double y0 = std::floor((y + subY) * scaleY + 0.5), y1 = std::floor((y + h + subY) * scaleY + 0.5);
    // Back to world units: SDL multiplies by the renderer scale again, landing on whole target pixels.
    ox = static_cast<float>(x0 / scaleX);
    oy = static_cast<float>(y0 / scaleY);
    ow = static_cast<float>((x1 - x0) / scaleX);
    oh = static_cast<float>((y1 - y0) / scaleY);
}

static bool snapped(SDL_Renderer* r, float x, float y, float w, float h, SDL_FRect& out) {
    if (!freeNow(r)) return false;
    float sx = 1, sy = 1;
    SDL_RenderGetScale(r, &sx, &sy);
    if (sx <= 0 || sy <= 0) return false;
    snapWorldRect(x, y, w, h, sx, sy, gSubX, gSubY, out.x, out.y, out.w, out.h);
    return true;
}

int drawTexture(SDL_Renderer* r, SDL_Texture* tex, const SDL_Rect* src, const SDL_Rect* dst) {
    SDL_Rect scaled;
    const SDL_Rect* s = nullptr;
    SDL_Texture* t = pick(tex, src, scaled, s);
    SDL_FRect f;
    if (dst && snapped(r, static_cast<float>(dst->x), static_cast<float>(dst->y), static_cast<float>(dst->w),
                       static_cast<float>(dst->h), f))
        return SDL_RenderCopyF(r, t, s, &f);
    return SDL_RenderCopy(r, t, s, dst);
}

int drawTextureEx(SDL_Renderer* r, SDL_Texture* tex, const SDL_Rect* src, const SDL_Rect* dst, double angle, int flip) {
    SDL_Rect scaled;
    const SDL_Rect* s = nullptr;
    SDL_Texture* t = pick(tex, src, scaled, s);
    SDL_FRect f;
    if (dst && snapped(r, static_cast<float>(dst->x), static_cast<float>(dst->y), static_cast<float>(dst->w),
                       static_cast<float>(dst->h), f))
        return SDL_RenderCopyExF(r, t, s, &f, angle, nullptr, static_cast<SDL_RendererFlip>(flip));
    return SDL_RenderCopyEx(r, t, s, dst, angle, nullptr, static_cast<SDL_RendererFlip>(flip));
}

int drawTexture(SDL_Renderer* r, SDL_Texture* tex, const SDL_Rect* src, const WorldDst& d) {
    if (!freeNow(r)) {
        const SDL_Rect i{d.ix, d.iy, d.iw, d.ih};
        return drawTexture(r, tex, src, &i);
    }
    SDL_Rect scaled;
    const SDL_Rect* s = nullptr;
    SDL_Texture* t = pick(tex, src, scaled, s);
    SDL_FRect f;
    snapped(r, d.fx, d.fy, d.fw, d.fh, f);
    return SDL_RenderCopyF(r, t, s, &f);
}

int drawTextureEx(SDL_Renderer* r, SDL_Texture* tex, const SDL_Rect* src, const WorldDst& d, double angle, int flip) {
    if (!freeNow(r)) {
        const SDL_Rect i{d.ix, d.iy, d.iw, d.ih};
        return drawTextureEx(r, tex, src, &i, angle, flip);
    }
    SDL_Rect scaled;
    const SDL_Rect* s = nullptr;
    SDL_Texture* t = pick(tex, src, scaled, s);
    SDL_FRect f;
    snapped(r, d.fx, d.fy, d.fw, d.fh, f);
    return SDL_RenderCopyExF(r, t, s, &f, angle, nullptr, static_cast<SDL_RendererFlip>(flip));
}

TextureCache::~TextureCache() {
    for (auto& [name, tex] : cache_) {
        if (!tex) continue;
        if (auto it = hdPartners().find(tex); it != hdPartners().end()) {
            if (it->second) SDL_DestroyTexture(it->second);
            hdPartners().erase(it);
        }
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
}

bool TextureCache::exists(const std::string& name) const {
    if (auto it = cache_.find(name); it != cache_.end()) return it->second != nullptr;
    if (auto it = exists_.find(name); it != exists_.end()) return it->second;
    bool found = false;
    for (const auto& dir : dirs_)
        if (std::filesystem::exists(std::filesystem::path(dir) / (name + ".png"))) { found = true; break; }
    exists_[name] = found;
    return found;
}

TextureCache::Found TextureCache::findThemed(const std::string& base, const std::vector<std::string>& suffixes,
                                             const std::string& plain, const std::string& sep) const {
    auto in = [](const std::vector<std::string>& dirs, const std::string& name) {
        for (const auto& dir : dirs)
            if (std::filesystem::exists(std::filesystem::path(dir) / (name + ".png"))) return true;
        return false;
    };
    for (size_t t = 0; t < tiers_.size(); ++t) {
        for (size_t i = 0; i < suffixes.size(); ++i)
            if (!suffixes[i].empty() && in(tiers_[t], base + sep + suffixes[i])) return {base + sep + suffixes[i], static_cast<int>(i), static_cast<int>(t)};
        if (in(tiers_[t], base + sep + "Overworld")) return {base + sep + "Overworld", -1, static_cast<int>(t)};
        if (!plain.empty() && in(tiers_[t], plain)) return {plain, -2, static_cast<int>(t)};
    }
    return {};
}

SDL_Texture* TextureCache::get(const std::string& name) {
    if (auto it = cache_.find(name); it != cache_.end()) return it->second;
    SDL_Texture* tex = nullptr;
    for (const auto& dir : dirs_) {
        auto p = std::filesystem::path(dir) / (name + ".png");
        if (!std::filesystem::exists(p)) continue;
        tex = IMG_LoadTexture(renderer_, p.string().c_str());
        if (!tex) SDL_Log("IMG_LoadTexture failed for %s: %s", p.string().c_str(), IMG_GetError());
        else if (hd_) {
            // Same folder only: an @2x file belongs to the image next to it.
            const auto hdPath = std::filesystem::path(dir) / (name + "@2x.png");
            if (std::filesystem::exists(hdPath))
                if (SDL_Texture* hd = IMG_LoadTexture(renderer_, hdPath.string().c_str())) {
                    hdPartners()[tex] = hd;
                    ++hdCount_;
                }
        }
        break;
    }
    if (!tex) SDL_Log("Texture not found: %s", name.c_str());
    cache_[name] = tex;
    return tex;
}

}  // namespace mvr
