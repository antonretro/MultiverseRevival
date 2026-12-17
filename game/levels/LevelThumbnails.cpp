#include "game/levels/LevelThumbnails.h"
#include "app/Version.h"
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <filesystem>
#include "engine/platform/Screen.h"
#include "engine/render/RenderTarget.h"
#include "engine/render/TextureCache.h"
#include "game/states/LevelViewer.h"

namespace mvr {

namespace fs = std::filesystem;

LevelThumbnails::LevelThumbnails(SDL_Renderer* r, std::string cacheDir) : r_(r), dir_(std::move(cacheDir)) {}

LevelThumbnails::~LevelThumbnails() {
    for (auto& [k, v] : tex_) SDL_DestroyTexture(v.first);
    if (target_) SDL_DestroyTexture(target_);
}

std::string LevelThumbnails::cachePath(const LevelInfo& lv) const { return (fs::path(dir_) / (key(lv) + ".png")).string(); }

std::string LevelThumbnails::key(const LevelInfo& lv) {
    // FNV-1a 64 over path + size + time.
    uint64_t h = 1469598103934665603ull;
    auto mix = [&](const void* p, size_t n) {
        for (size_t i = 0; i < n; ++i) { h ^= static_cast<const unsigned char*>(p)[i]; h *= 1099511628211ull; }
    };
    mix(lv.path.data(), lv.path.size());
    mix(&lv.bytes, sizeof lv.bytes);
    mix(&lv.mtime, sizeof lv.mtime);
    const int version = kCacheVersion * 1000 + kW;  // a new size / version: new files (the old small ones are not reused)
    mix(&version, sizeof version);
    // A-97: an unchanged level can render differently after an engine update.
    // Refresh only generated previews as their cards become visible, never the author's image.
    mix(MVR_VERSION, sizeof(MVR_VERSION) - 1);
    char buf[24];
    SDL_snprintf(buf, sizeof buf, "%016llx", static_cast<unsigned long long>(h));
    return buf;
}

void LevelThumbnails::downscale(const uint32_t* src, int sw, int sh, uint32_t* dst, int dw, int dh) {
    for (int y = 0; y < dh; ++y)
        for (int x = 0; x < dw; ++x) {
            const int x0 = x * sw / dw, x1 = std::max(x0 + 1, (x + 1) * sw / dw);
            const int y0 = y * sh / dh, y1 = std::max(y0 + 1, (y + 1) * sh / dh);
            uint32_t a = 0, rr = 0, g = 0, b = 0, n = 0;
            for (int yy = y0; yy < y1; ++yy)
                for (int xx = x0; xx < x1; ++xx) {
                    const uint32_t p = src[static_cast<size_t>(yy) * sw + xx];
                    a += p >> 24; rr += (p >> 16) & 0xff; g += (p >> 8) & 0xff; b += p & 0xff; ++n;
                }
            dst[static_cast<size_t>(y) * dw + x] = ((a / n) << 24) | ((rr / n) << 16) | ((g / n) << 8) | (b / n);
        }
}

SDL_Texture* LevelThumbnails::touch(const std::string& k) {
    auto it = tex_.find(k);
    if (it == tex_.end()) return nullptr;
    lru_.splice(lru_.begin(), lru_, it->second.second);
    return it->second.first;
}

void LevelThumbnails::insert(const std::string& k, SDL_Texture* t) {
    lru_.push_front(k);
    tex_[k] = {t, lru_.begin()};
    while (tex_.size() > kMaxTextures) {
        const std::string old = lru_.back();
        lru_.pop_back();
        SDL_DestroyTexture(tex_[old].first);
        tex_.erase(old);
    }
}

SDL_Texture* LevelThumbnails::get(const LevelInfo& lv, int maxLoads) {
    const std::string k = key(lv);
    if (SDL_Texture* t = touch(k)) return t;
    if (failed_.count(k)) return nullptr;
    asked_.insert(k);
    const fs::path png = fs::path(dir_) / (k + ".png");
    std::error_code ec;
    if (fs::exists(png, ec)) {
        if (loadsThisFrame_ >= std::min(maxLoads, kLoadsPerFrame)) return nullptr;  // next frame
        ++loadsThisFrame_;
        if (SDL_Texture* t = IMG_LoadTexture(r_, png.string().c_str())) {
            SDL_SetTextureScaleMode(t, SDL_ScaleModeLinear);  // drawn a little smaller than its size on most cards: smooth
            insert(k, t);
            return t;
        }
    }
    if (std::none_of(queue_.begin(), queue_.end(), [&](const auto& q) { return q.first == k; }))
        queue_.emplace_back(k, lv.path);
    return nullptr;
}

void LevelThumbnails::work(LevelViewer& viewer, int count) {
    // Only what was on screen since the last call stays queued.
    std::erase_if(queue_, [&](const auto& q) { return !asked_.count(q.first); });
    asked_.clear();
    constexpr int W = ScreenLayout::kWorldW, H = ScreenLayout::kWorldH;  // the view, in game pixels
    constexpr int RW = W * kRenderScale, RH = H * kRenderScale;            // the render, in real pixels
    for (; count > 0 && !queue_.empty(); --count) {
        const auto [k, path] = queue_.front();
        queue_.erase(queue_.begin());
        if (!target_) target_ = SDL_CreateTexture(r_, kRenderTargetFormat, SDL_TEXTUREACCESS_TARGET, RW, RH);
        if (!target_) { failed_.insert(k); continue; }
        // The viewer reads the world size from the shared layout: the original 416x240 view for every picture, drawn at
        // kRenderScale real pixels per game pixel (as the game does in the pixel-perfect mode: sharp pixels, @2x art).
        ScreenLayout& layout = screenLayout();
        const ScreenLayout saved = layout;
        layout.worldW = W;
        layout.worldH = H;
        const int savedHd = worldHdScale();
        setWorldHdScale(kRenderScale);
        setWorldFree(false, nullptr);  // Window::beginWorld sets these again for the game's own frame
        setWorldTarget(target_);
        bool ok = false;
        SDL_Surface* full = SDL_CreateRGBSurfaceWithFormat(0, RW, RH, 32, SDL_PIXELFORMAT_ARGB8888);
        SDL_Surface* small = SDL_CreateRGBSurfaceWithFormat(0, kW, kH, 32, SDL_PIXELFORMAT_ARGB8888);
        if (full && small) {
            viewer.setPlaceholderDrawer([](const PlacedObject&, int, int) { return true; });  // no outline boxes
            const size_t index = viewer.addLevelFile(path);
            viewer.openLevel(index);
            viewer.setPlaying(false);
            if (viewer.status().find(" ERROR: ") == std::string::npos) {
                SDL_SetRenderTarget(r_, target_);
                SDL_RenderSetScale(r_, static_cast<float>(kRenderScale), static_cast<float>(kRenderScale));
                SDL_RenderSetViewport(r_, nullptr);
                viewer.render(1.0);
                ok = SDL_RenderReadPixels(r_, nullptr, SDL_PIXELFORMAT_ARGB8888, full->pixels, full->pitch) == 0;
                SDL_SetRenderTarget(r_, nullptr);
            }
            if (ok) {
                downscale(static_cast<const uint32_t*>(full->pixels), RW, RH, static_cast<uint32_t*>(small->pixels), kW, kH);
                for (int i = 0; i < kW * kH; ++i) static_cast<uint32_t*>(small->pixels)[i] |= 0xFF000000u;  // opaque
                std::error_code ec;
                fs::create_directories(dir_, ec);
                IMG_SavePNG(small, (fs::path(dir_) / (k + ".png")).string().c_str());
                if (SDL_Texture* t = SDL_CreateTextureFromSurface(r_, small)) {
                    SDL_SetTextureScaleMode(t, SDL_ScaleModeLinear);
                    insert(k, t);
                } else {
                    ok = false;
                }
            }
        }
        if (full) SDL_FreeSurface(full);
        if (small) SDL_FreeSurface(small);
        layout = saved;
        setWorldHdScale(savedHd);
        setWorldTarget(nullptr);
        if (!ok) failed_.insert(k);
    }
}

}  // namespace mvr
