#include "game/screens/Screenshot.h"
#include <SDL.h>
#include <SDL_image.h>
#include <ctime>
#include <filesystem>
#include "game/states/GalleryData.h"

namespace mvr {

namespace fs = std::filesystem;

std::string screenshotFileName(long long unixSeconds) {
    std::time_t t = static_cast<std::time_t>(unixSeconds);
    std::tm tmv{};
    if (const std::tm* lt = std::localtime(&t)) tmv = *lt;
    char buf[64];
    std::strftime(buf, sizeof buf, "MultiverseRevival_%Y%m%d_%H%M%S", &tmv);
    return std::string(buf) + ".png";
}

std::string saveScreenshot(SDL_Renderer* r) {
    if (!r) return {};
    int w = 0, h = 0;
    if (SDL_GetRendererOutputSize(r, &w, &h) != 0 || w <= 0 || h <= 0) return {};
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!s) return {};
    std::string out;
    if (SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch) == 0) {
        std::error_code ec;
        const fs::path dir = gallery::shotsDir();
        fs::create_directories(dir, ec);
        const std::string base = screenshotFileName(static_cast<long long>(std::time(nullptr)));
        fs::path p = dir / base;
        for (int n = 2; fs::exists(p, ec) && n < 100; ++n) p = dir / (base.substr(0, base.size() - 4) + "_" + std::to_string(n) + ".png");
        if (IMG_SavePNG(s, p.string().c_str()) == 0) out = p.generic_string();
    }
    SDL_FreeSurface(s);
    return out;
}

}  // namespace mvr
