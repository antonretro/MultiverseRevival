#include "game/screens/Screenshot.h"
#include <SDL.h>
#include <SDL_image.h>
#include <ctime>
#include <filesystem>
#include "game/states/GalleryData.h"
#ifdef __WII__
#include <ogc/system.h>
#include <ogc/video.h>
#endif

namespace mvr {

namespace fs = std::filesystem;

#ifdef __WII__
// Wii: SDL's Wii renderer can't read pixels back, so the shot is the TV picture libogc is showing (the external frame
// buffer: YUY2, two pixels in 4 bytes Y0 U Y1 V), turned into RGB (BT.601). It is the frame before this one.
static bool readWiiFramebuffer(SDL_Surface* s) {
    const auto* fb = static_cast<const uint8_t*>(VIDEO_GetCurrentFramebuffer());
    GXRModeObj* mode = VIDEO_GetPreferredMode(nullptr);
    if (!fb || !mode) return false;
    // The shown frame buffer's address may come back physical or with other high bits (Dolphin saw reads wrap to
    // 0x00xxxxxx): keep the physical part (MEM1 / MEM2 sit below 0x20000000) and read it uncached (0xCxxxxxxx).
    const u32 phys = reinterpret_cast<u32>(fb) & 0x1FFFFFFFu;
    SDL_Log("Screenshot: frame buffer %p -> physical 0x%08x", static_cast<const void*>(fb), static_cast<unsigned>(phys));
    fb = static_cast<const uint8_t*>(MEM_PHYSICAL_TO_K1(phys));
    const int fbW = mode->fbWidth, fbH = mode->xfbHeight;
    const int w = s->w < fbW ? s->w : fbW, h = s->h < fbH ? s->h : fbH;
    auto clamp = [](int v) { return static_cast<Uint32>(v < 0 ? 0 : v > 255 ? 255 : v); };
    for (int y = 0; y < h; ++y) {
        const uint8_t* row = fb + static_cast<size_t>(y) * fbW * 2;
        auto* out = reinterpret_cast<Uint32*>(static_cast<uint8_t*>(s->pixels) + static_cast<size_t>(y) * s->pitch);
        for (int x = 0; x + 1 < w; x += 2) {
            const int y0 = row[x * 2] - 16, u = row[x * 2 + 1] - 128, y1 = row[x * 2 + 2] - 16, v = row[x * 2 + 3] - 128;
            for (int k = 0; k < 2; ++k) {
                const int c = 298 * (k ? y1 : y0);
                out[x + k] = 0xFF000000u | clamp((c + 409 * v + 128) >> 8) << 16 | clamp((c - 100 * u - 208 * v + 128) >> 8) << 8 |
                             clamp((c + 516 * u + 128) >> 8);
            }
        }
    }
    return true;
}
#endif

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
#ifdef __WII__
    const bool read = readWiiFramebuffer(s);
#else
    const bool read = SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch) == 0;
#endif
    if (read) {
        std::error_code ec;
        const fs::path dir = gallery::shotsDir();
        fs::create_directories(dir, ec);
        const std::string base = screenshotFileName(static_cast<long long>(std::time(nullptr)));
        fs::path p = dir / base;
        for (int n = 2; fs::exists(p, ec) && n < 100; ++n) p = dir / (base.substr(0, base.size() - 4) + "_" + std::to_string(n) + ".png");
        if (IMG_SavePNG(s, p.string().c_str()) == 0) out = p.generic_string();
        else SDL_Log("Screenshot: %s: %s", p.string().c_str(), SDL_GetError());
    } else {
        SDL_Log("Screenshot: reading the frame failed: %s", SDL_GetError());
    }
    SDL_FreeSurface(s);
    return out;
}

}  // namespace mvr
