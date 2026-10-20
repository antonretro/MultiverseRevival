#include "engine/render/TextureCache.h"
#include <SDL.h>
#include <SDL_image.h>
#include <filesystem>

namespace mvr {

TextureCache::~TextureCache() {
    for (auto& [name, tex] : cache_)
        if (tex) SDL_DestroyTexture(tex);
}

SDL_Texture* TextureCache::get(const std::string& name) {
    if (auto it = cache_.find(name); it != cache_.end()) return it->second;
    SDL_Texture* tex = nullptr;
    for (const auto& dir : dirs_) {
        auto p = std::filesystem::path(dir) / (name + ".png");
        if (!std::filesystem::exists(p)) continue;
        tex = IMG_LoadTexture(renderer_, p.string().c_str());
        if (!tex) SDL_Log("IMG_LoadTexture failed for %s: %s", p.string().c_str(), IMG_GetError());
        break;
    }
    if (!tex) SDL_Log("Texture not found: %s", name.c_str());
    cache_[name] = tex;
    return tex;
}

}  // namespace mvr
