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

int drawTexture(SDL_Renderer* r, SDL_Texture* tex, const SDL_Rect* src, const SDL_Rect* dst) {
    SDL_Rect scaled;
    const SDL_Rect* s = nullptr;
    SDL_Texture* t = pick(tex, src, scaled, s);
    return SDL_RenderCopy(r, t, s, dst);
}

int drawTextureEx(SDL_Renderer* r, SDL_Texture* tex, const SDL_Rect* src, const SDL_Rect* dst, double angle, int flip) {
    SDL_Rect scaled;
    const SDL_Rect* s = nullptr;
    SDL_Texture* t = pick(tex, src, scaled, s);
    return SDL_RenderCopyEx(r, t, s, dst, angle, nullptr, static_cast<SDL_RendererFlip>(flip));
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
