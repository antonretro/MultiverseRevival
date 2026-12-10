// Smooth-mode lift proof (Beta 6, Anthony: "lifts and stuff when they move ... are still like pixelated"): where a moving
// lift's deck is DRAWN on consecutive frames with Options > Pixel grid = Smooth, and a strip of those frames.
// Run: build/mvr_smooth_lift_proof <out folder> <game data folder>...
// Finds the first level with a side-to-side sine lift (types 4 / 6 / 12 / 14) that is on screen from the start while
// Mario stands still, then draws 6 consecutive 144 Hz frames (sub-tick alphas) and 6 consecutive 60 Hz frames at 2x
// (832x480, the free transform). The deck's drawn x comes from the real SDL copy calls (--wrap, like mvr_draw_dump).
// Prints "frame tick alpha exact_x drawn_x" (screen x in world px) and writes <out>/lift_frames.png (the 6 sub-tick
// frames, cropped around the deck). The PNG shows the original art: keep it local.
#include <SDL.h>
#include <SDL_image.h>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>
#include "engine/platform/Screen.h"
#include "engine/render/TextureCache.h"
#include "game/states/LevelViewer.h"

namespace fs = std::filesystem;
using namespace mvr;

namespace {
struct Copy { SDL_Texture* t; SDL_Rect s; float x, y, w, h; };  // dst in real target pixels
std::vector<Copy> gCopies;
bool gRec = false;
void rec(SDL_Renderer* r, SDL_Texture* t, const SDL_Rect* s, float x, float y, float w, float h) {
    if (!gRec || !s) return;
    float sx = 1, sy = 1;
    SDL_RenderGetScale(r, &sx, &sy);
    gCopies.push_back({t, *s, x * sx, y * sy, w * sx, h * sy});
}
}  // namespace

extern "C" {
int __real_SDL_RenderCopy(SDL_Renderer*, SDL_Texture*, const SDL_Rect*, const SDL_Rect*);
int __wrap_SDL_RenderCopy(SDL_Renderer* r, SDL_Texture* t, const SDL_Rect* s, const SDL_Rect* d) {
    if (d) rec(r, t, s, static_cast<float>(d->x), static_cast<float>(d->y), static_cast<float>(d->w), static_cast<float>(d->h));
    return __real_SDL_RenderCopy(r, t, s, d);
}
int __real_SDL_RenderCopyF(SDL_Renderer*, SDL_Texture*, const SDL_Rect*, const SDL_FRect*);
int __wrap_SDL_RenderCopyF(SDL_Renderer* r, SDL_Texture* t, const SDL_Rect* s, const SDL_FRect* d) {
    if (d) rec(r, t, s, d->x, d->y, d->w, d->h);
    return __real_SDL_RenderCopyF(r, t, s, d);
}
struct Box { float x, y, w, h; Uint8 r, g, b; };  // outlines (hitboxes), real target pixels
std::vector<Box> gBoxes;
static void recBox(SDL_Renderer* r, float x, float y, float w, float h) {
    if (!gRec) return;
    float sx = 1, sy = 1;
    SDL_RenderGetScale(r, &sx, &sy);
    Uint8 cr = 0, cg = 0, cb = 0, ca = 0;
    SDL_GetRenderDrawColor(r, &cr, &cg, &cb, &ca);
    gBoxes.push_back({x * sx, y * sy, w * sx, h * sy, cr, cg, cb});
}
int __real_SDL_RenderDrawRect(SDL_Renderer*, const SDL_Rect*);
int __wrap_SDL_RenderDrawRect(SDL_Renderer* r, const SDL_Rect* d) {
    if (d) recBox(r, static_cast<float>(d->x), static_cast<float>(d->y), static_cast<float>(d->w), static_cast<float>(d->h));
    return __real_SDL_RenderDrawRect(r, d);
}
int __real_SDL_RenderDrawRectF(SDL_Renderer*, const SDL_FRect*);
int __wrap_SDL_RenderDrawRectF(SDL_Renderer* r, const SDL_FRect* d) {
    if (d) recBox(r, d->x, d->y, d->w, d->h);
    return __real_SDL_RenderDrawRectF(r, d);
}
int __real_SDL_RenderCopyExF(SDL_Renderer*, SDL_Texture*, const SDL_Rect*, const SDL_FRect*, double, const SDL_FPoint*, SDL_RendererFlip);
int __wrap_SDL_RenderCopyExF(SDL_Renderer* r, SDL_Texture* t, const SDL_Rect* s, const SDL_FRect* d, double a, const SDL_FPoint* c, SDL_RendererFlip f) {
    if (d) rec(r, t, s, d->x, d->y, d->w, d->h);
    return __real_SDL_RenderCopyExF(r, t, s, d, a, c, f);
}
}

int main(int argc, char** argv) {
    if (argc < 3) { std::printf("usage: mvr_smooth_lift_proof <out folder> <data folder>...\n"); return 2; }
    const std::string out = argv[1];
    const std::vector<std::string> dirs(argv + 2, argv + argc);
    fs::create_directories(out);
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    constexpr int W = 1664, H = 960;
    constexpr float K = 4.0f;  // real px per world px
    constexpr int CW = 320, CH = 120;  // crop around the deck (real px)
    SDL_Window* win = SDL_CreateWindow("lift proof", 0, 0, W, H, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, W, H);
    LevelViewer v(r, dirs);

    auto draw = [&](double alpha) {
        screenLayout() = ScreenLayout{};
        screenLayout().pixelPerfect = false;
        screenLayout().update(W, H);
        SDL_SetRenderTarget(r, target);
        SDL_RenderSetViewport(r, nullptr);
        SDL_RenderSetScale(r, static_cast<float>(W) / ScreenLayout::kWorldW, static_cast<float>(H) / ScreenLayout::kWorldH);
        setWorldFree(true, target);
        setWorldTarget(target);
        gCopies.clear();
        gBoxes.clear();
        gRec = true;
        v.render(alpha);
        gRec = false;
        setWorldTarget(nullptr);
        setWorldFree(false, nullptr);
        SDL_RenderSetScale(r, 1, 1);
    };

    auto grabCrop = [&](int x, int y) {
        SDL_Surface* full = SDL_CreateRGBSurfaceWithFormat(0, W, H, 32, SDL_PIXELFORMAT_ARGB8888);
        SDL_SetRenderTarget(r, target);
        SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, full->pixels, full->pitch);
        SDL_SetRenderTarget(r, nullptr);
        SDL_Surface* crop = SDL_CreateRGBSurfaceWithFormat(0, CW, CH, 32, SDL_PIXELFORMAT_ARGB8888);
        SDL_Rect src{x, y, CW, CH};
        SDL_BlitSurface(full, &src, crop, nullptr);
        SDL_FreeSurface(full);
        return crop;
    };
    auto saveStrip = [&](std::vector<SDL_Surface*>& crops, const char* name) {
        SDL_Surface* strip = SDL_CreateRGBSurfaceWithFormat(0, CW * static_cast<int>(crops.size()), CH, 32, SDL_PIXELFORMAT_ARGB8888);
        for (size_t f = 0; f < crops.size(); ++f) {
            SDL_Rect d{static_cast<int>(f) * CW, 0, CW, CH};
            SDL_BlitSurface(crops[f], nullptr, strip, &d);
            SDL_FreeSurface(crops[f]);
        }
        crops.clear();
        const std::string p = (fs::path(out) / name).string();
        IMG_SavePNG(strip, p.c_str());
        std::printf("%s\n", p.c_str());
        SDL_FreeSurface(strip);
    };

    // ---- Hitboxes (Options > Show hitboxes): a walking enemy's red box vs its sprite on 144 Hz frames ----
    v.setShowHitboxes(true);
    for (size_t li = 0; li < v.levelCount(); ++li) {
        v.setStopAtGoal(true);
        v.openLevel(li);
        v.startPlaytest();
        int idx = -1;
        for (int t = 0; t < 40 && idx < 0; ++t) {
            v.tick();
            if (t < 20) continue;
            for (size_t i = 0; i < v.enemies().size(); ++i) {
                const Enemy& e = v.enemies()[i];
                const double sx = e.x() - v.cameraX(), sy = e.y() - v.cameraY();
                if (std::fabs(e.vx()) > 0.2f && sx > 60 && sx < 356 && sy > 40 && sy < 220) { idx = static_cast<int>(i); break; }
            }
        }
        if (idx < 0) { v.stopPlaytest(); continue; }
        std::printf("hitboxes: level %zu, enemy %d\n", li, idx);
        std::vector<SDL_Surface*> crops;
        int cropX = 0, cropY = 0, ticked = 0;
        SDL_Texture* spTex = nullptr;
        std::printf("-- 144 Hz frames, Smooth: red box left vs the enemy sprite's left (screen, world px) --\n");
        for (int k = 0; k < 6; ++k) {
            const double ts = k / 144.0 * 60.0;
            const int needTick = static_cast<int>(std::floor(ts)) + 1;
            while (ticked < needTick) { v.tick(); ++ticked; }
            const double alpha = ts - std::floor(ts);
            draw(alpha);
            if (static_cast<size_t>(idx) >= v.enemies().size()) break;
            const Enemy& e = v.enemies()[static_cast<size_t>(idx)];
            const double ex = e.x() - e.halfWidth() - v.cameraX(), ey = e.y() - e.height() - v.cameraY();
            const Box* bb = nullptr;
            double bd = 1e9;
            for (const Box& b : gBoxes)
                if (b.r == 255 && b.g == 40 && b.b == 40) {
                    const double d = std::fabs(b.x / K - ex) + std::fabs(b.y / K - ey);
                    if (d < bd) { bd = d; bb = &b; }
                }
            const Copy* sp = nullptr;
            double sd = 1e9;
            for (const Copy& c : gCopies) {
                if (spTex && c.t != spTex) continue;
                const double d = std::fabs((c.x + c.w / 2) / K - (ex + e.halfWidth())) + std::fabs((c.y + c.h) / K - (ey + e.height()));
                if (d < sd) { sd = d; sp = &c; }
            }
            if (!bb || !sp) { std::printf("frame %d: box or sprite not found\n", k); continue; }
            if (!spTex) spTex = sp->t;
            std::printf("frame %d  tick %d  alpha %.3f  box_x %8.3f  sprite_x %8.3f  box-sprite %+.3f\n", k, ticked, alpha, bb->x / K,
                        sp->x / K, (bb->x - sp->x) / K);
            if (crops.empty()) { cropX = static_cast<int>(bb->x) - 120; cropY = static_cast<int>(bb->y) - 40; }
            crops.push_back(grabCrop(cropX, cropY));
        }
        saveStrip(crops, "hitbox_frames.png");
        v.stopPlaytest();
        break;
    }
    v.setShowHitboxes(false);

    for (size_t li = 0; li < v.levelCount(); ++li) {
        v.setStopAtGoal(true);
        v.openLevel(li);
        v.startPlaytest();
        int idx = -1;
        for (int t = 0; t < 90 && idx < 0; ++t) {
            v.tick();
            if (t < 60) continue;
            for (size_t i = 0; i < v.platforms().lifts.size(); ++i) {
                const Lift& l = v.platforms().lifts[i];
                const int ty = l.type();
                const double sxp = l.left() - v.cameraX(), syp = l.top() - v.cameraY();
                if ((ty == 4 || ty == 6) && std::fabs(l.dx()) > 0.05f && std::fabs(l.dx()) < 0.95f && sxp > 40 && sxp + l.width() < 376 &&
                    syp > 30 && syp < 210) { idx = static_cast<int>(i); break; }
            }
        }
        if (idx < 0) { v.stopPlaytest(); continue; }
        std::printf("level %zu, lift %d type %d, width %.0f\n", li, idx, v.platforms().lifts[static_cast<size_t>(idx)].type(),
                    v.platforms().lifts[static_cast<size_t>(idx)].width());
        SDL_Texture* deckTex = nullptr;
        SDL_Rect deckSrc{};
        std::vector<SDL_Surface*> crops;
        int cropX = 0, cropY = 0;
        double prevLeft = 0, prevCam = 0;
        auto step = [&]() {
            prevLeft = v.platforms().lifts[static_cast<size_t>(idx)].left();
            prevCam = v.cameraX();
            v.tick();
        };
        auto measure = [&](int frame, int tick, double alpha, bool keep) {
            const uint64_t t0 = SDL_GetTicks64();
            draw(alpha);
            const Lift& l = v.platforms().lifts[static_cast<size_t>(idx)];
            // The exact (interpolated) deck left and camera between the last two ticks, in world px.
            const double exactW = prevLeft + (l.left() - prevLeft) * alpha;
            const double camW = prevCam + (v.cameraX() - prevCam) * alpha;
            const double exact = exactW - camW;
            const double ey = l.top() - v.cameraY();
            const Copy* best = nullptr;
            double bestD = 1e9;
            for (const Copy& c : gCopies) {
                if (deckTex && (c.t != deckTex || c.s.x != deckSrc.x || c.s.y != deckSrc.y || c.s.w != deckSrc.w)) continue;
                const double d = std::fabs(c.x / K - exact) + std::fabs(c.y / K - ey);
                if (d < bestD) { bestD = d; best = &c; }
            }
            if (!best) { std::printf("no deck draw found\n"); return; }
            if (!deckTex) { deckTex = best->t; deckSrc = best->s; }
            std::printf("frame %d  tick %d  alpha %.3f  lift world x: exact %8.3f  drawn %8.3f  (screen %8.3f, %llums)\n", frame, tick,
                        alpha, exactW, best->x / K + camW, best->x / K, static_cast<unsigned long long>(SDL_GetTicks64() - t0));
            if (keep) {
                if (crops.empty()) { cropX = static_cast<int>(best->x) - 60; cropY = static_cast<int>(best->y) - 70; }
                SDL_Surface* full = SDL_CreateRGBSurfaceWithFormat(0, W, H, 32, SDL_PIXELFORMAT_ARGB8888);
                SDL_SetRenderTarget(r, target);
                SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, full->pixels, full->pitch);
                SDL_Surface* crop = SDL_CreateRGBSurfaceWithFormat(0, CW, CH, 32, SDL_PIXELFORMAT_ARGB8888);
                SDL_Rect src{cropX, cropY, CW, CH};
                SDL_BlitSurface(full, &src, crop, nullptr);
                SDL_FreeSurface(full);
                crops.push_back(crop);
            }
            SDL_SetRenderTarget(r, nullptr);
        };
        // 144 Hz: frame k at k / 144 s; the logic ticks at 60 Hz.
        std::printf("-- 144 Hz frames (Frame rate = monitor), Smooth --\n");
        int ticked = 0;
        for (int k = 0; k < 6; ++k) {
            const double ts = k / 144.0 * 60.0;  // in ticks
            const int needTick = static_cast<int>(std::floor(ts)) + 1;
            while (ticked < needTick) { step(); ++ticked; }
            measure(k, ticked, ts - std::floor(ts), true);
        }
        std::printf("-- 60 Hz frames (one per tick), Smooth --\n");
        for (int k = 0; k < 6; ++k) { step(); ++ticked; measure(k, ticked, 1.0, false); }
        SDL_Surface* strip = SDL_CreateRGBSurfaceWithFormat(0, CW * 6, CH, 32, SDL_PIXELFORMAT_ARGB8888);
        for (size_t f = 0; f < crops.size(); ++f) {
            SDL_Rect d{static_cast<int>(f) * CW, 0, CW, CH};
            SDL_BlitSurface(crops[f], nullptr, strip, &d);
            SDL_FreeSurface(crops[f]);
        }
        const std::string p = (fs::path(out) / "lift_frames.png").string();
        IMG_SavePNG(strip, p.c_str());
        std::printf("%s\n", p.c_str());
        SDL_FreeSurface(strip);
        return 0;
    }
    std::printf("no level with a side-to-side lift on screen at the start\n");
    return 1;
}
