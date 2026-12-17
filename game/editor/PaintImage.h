#pragma once
#include "game/editor/PixelArtEditor.h"
#include <SDL_image.h>
#include <algorithm>
#include <memory>

namespace mvr::pixelart {
using PaintSurface = std::unique_ptr<SDL_Surface, decltype(&SDL_FreeSurface)>;

// Pixel centers, transparent padding and no blending, including on partially transparent edges.
inline std::optional<Bitmap> importPicture(const std::string& path, int w, int h) {
    if (w < 1 || h < 1 || w > kMaxSide || h > kMaxSide) return {};
    PaintSurface raw(IMG_Load(path.c_str()), SDL_FreeSurface);
    if (!raw || raw->w < 1 || raw->h < 1) return {};
    PaintSurface src(SDL_ConvertSurfaceFormat(raw.get(), SDL_PIXELFORMAT_RGBA32, 0), SDL_FreeSurface);
    if (!src) return {};
    const double scale = std::min(double(w) / src->w, double(h) / src->h);
    const int dw = std::clamp(int(src->w * scale + .5), 1, w);
    const int dh = std::clamp(int(src->h * scale + .5), 1, h);
    Bitmap result(w, h);
    for (int y = 0; y < dh; ++y) {
        const int sy = int((y + .5) * src->h / dh);
        const auto* row = static_cast<const uint8_t*>(src->pixels) + size_t(sy) * src->pitch;
        for (int x = 0; x < dw; ++x) {
            const auto* p = row + size_t((x + .5) * src->w / dw) * 4;
            result.set((w - dw) / 2 + x, (h - dh) / 2 + y, rgba(p[0], p[1], p[2], p[3]));
        }
    }
    return result;
}

inline bool exportPicture(const std::string& path, Bitmap& b) {
    if (b.w < 1 || b.h < 1 || b.px.size() != size_t(b.w) * b.h * 4) return false;
    PaintSurface s(SDL_CreateRGBSurfaceWithFormatFrom(b.px.data(), b.w, b.h, 32, b.w * 4, SDL_PIXELFORMAT_RGBA32), SDL_FreeSurface);
    return s && IMG_SavePNG(s.get(), path.c_str()) == 0;
}
} // namespace mvr::pixelart
