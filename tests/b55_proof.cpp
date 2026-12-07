// Proof shots for the b55 loading spinner, the respawning-platform grow-in and the smoothed talk prompt (offscreen, software).
// Run: build/mvr_b55_proof <out folder> <game data folder> [more folders]
// Writes (each at 1280x720 and 400x240 where it makes sense):
//   loading_level_blocking_<tag>.png / loading_theme_blocking_<tag>.png   the centred panel the blocking waits paint first
//   loading_previews_corner_<tag>.png                                      the corner spinner (theme previews loading)
//   lift_type10_grow_<tag>.png / lift_type9_grow_<tag>.png                 frame strips: the lift growing back in after it respawned
//   talk_prompt_<tag>.png                                                  frame strip: the prompt fading in, then out
// The PNGs show the original art: keep them local.
#include <SDL.h>
#include <SDL_image.h>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>
#include "engine/platform/Screen.h"
#include "engine/render/TextureCache.h"
#include "engine/ui/Anim.h"
#include "engine/ui/Kit.h"
#include "engine/ui/Loading.h"
#include "engine/ui/UiKit.h"
#include "game/states/LevelViewer.h"
#include "game/ui/DialogueBox.h"

namespace fs = std::filesystem;
using namespace mvr;

static SDL_Renderer* gR = nullptr;
static std::string gOut;

static SDL_Surface* grab(SDL_Renderer* r, int w, int h) {
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
    SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
    return s;
}

static void savePng(SDL_Surface* s, const std::string& name) {
    const std::string p = (fs::path(gOut) / (name + ".png")).string();
    IMG_SavePNG(s, p.c_str());
    std::printf("%s\n", p.c_str());
}

// A flat stand-in backdrop for the UI-only shots.
static void backdrop(SDL_Renderer* r) {
    kit::begin(r);
    const kit::Canvas& c = kit::canvas();
    kit::roundGradient(r, {0, 0, c.w, c.h}, 0, kit::argb(0x5C94FC), kit::argb(0x9CC4FF));
    kit::fill(r, {0, c.h - 28, c.w, 28}, kit::argb(0xB86F32));
    kit::fill(r, {0, c.h - 28, c.w, 4}, kit::argb(0x59C25B));
    kit::end(r);
}

int main(int argc, char** argv) {
    if (argc < 3) { std::printf("usage: mvr_b55_proof <out folder> <data folder>...\n"); return 2; }
    gOut = argv[1];
    const std::vector<std::string> dirs(argv + 2, argv + argc);
    fs::create_directories(gOut);
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("b55 proof", 0, 0, 640, 360, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    gR = r;
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    const std::string spriteDir = (fs::path(dirs.front()) / "Resources" / "Sprite").string();
    TextureCache tex(r);
    tex.setSearchPaths({spriteDir});
    UiSkin skin = UiSkin::load(tex, spriteDir);
    LevelViewer v(r, dirs);
    SDL_Texture* world = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 416, 240);
    anim::setReduceMotion(false);

    const struct { int w, h; const char* tag; } sizes[] = {{1280, 720, "1280x720"}, {400, 240, "400x240"}};

    // ---- A: the loading panels (blocking centred panel, corner spinner) ----
    for (const auto& sz : sizes) {
        screenLayout() = ScreenLayout{};
        screenLayout().update(sz.w, sz.h);
        SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, sz.w, sz.h);
        SDL_SetRenderTarget(r, target);
        kit::setStyle("SMB");
        kit::loadFonts(r);
        kit::setPixelFont(&skin);  // the game sets this before it draws (small canvases use the bitmap font)
        auto shot = [&](const char* name, const char* label, bool blocking) {
            LoadingIndicator& li = LoadingIndicator::get();
            li.reset();
            const int id = li.begin(label, blocking);
            li.visible(LoadingIndicator::nowSec() + 1.0);  // past the 150 ms delay
            for (int phase = 0; phase < 3; ++phase) {
                backdrop(r);
                if (blocking) loading::drawBlocking(r); else loading::drawOverlay(r);
                SDL_Surface* s = grab(r, sz.w, sz.h);
                savePng(s, std::string(name) + "_" + sz.tag + "_" + std::to_string(phase));
                SDL_FreeSurface(s);
                SDL_Delay(110);  // the spinner is wall-clock: another phase of the turn
            }
            li.end(id);
            li.reset();
        };
        shot("loading_level_blocking", "Loading level", true);
        shot("loading_theme_blocking", "Loading theme", true);
        shot("loading_previews_corner", "Loading previews", false);
        SDL_SetRenderTarget(r, nullptr);
        SDL_DestroyTexture(target);
    }

    // ---- B: the grow-in strips for lift type 10 and 9 ----
    for (int type : {10, 9}) {
        bool done = false;
        for (size_t li = 0; li < v.levelCount() && !done; ++li) {
            v.openLevel(li);
            v.startPlaytest();
            int idx = -1;
            for (size_t i = 0; i < v.platforms().lifts.size(); ++i)
                if (v.platforms().lifts[i].type() == type && v.platforms().lifts[i].params().respawnMode != 2) { idx = static_cast<int>(i); break; }
            if (idx < 0) { v.stopPlaytest(); continue; }
            const Lift l0 = v.platforms().lifts[static_cast<size_t>(idx)];
            v.startPlaytest(static_cast<float>(l0.x() - 64), static_cast<float>(l0.y() - 24));
            if (v.platforms().lifts.size() <= static_cast<size_t>(idx)) continue;
            v.platformsForTest().lifts[static_cast<size_t>(idx)].drop();
            std::vector<SDL_Surface*> frames;
            std::vector<float> scales;
            std::vector<int> ticksAt;
            int growStart = -1;
            for (int t = 0; t < 900 && !done; ++t) {
                v.tick();
                if (v.takeEvent() != LevelViewer::Event::None) v.continueAfterDeath();  // (a reset ends this try)
                const Lift& l = v.platforms().lifts[static_cast<size_t>(idx)];
                if (growStart < 0 && !l.solid() && !l.fallen()) growStart = t;
                if (growStart >= 0) {
                    const int g = t - growStart;
                    if (g % 3 == 0 || l.solid()) {
                        SDL_SetRenderTarget(r, world);
                        v.render(1.0);
                        // Crop around the deck.
                        const int cx = static_cast<int>(l.x() - v.cameraX()), cy = static_cast<int>(l.top() - v.cameraY());
                        SDL_Surface* full = grab(r, 416, 240);
                        SDL_Surface* crop = SDL_CreateRGBSurfaceWithFormat(0, 112, 56, 32, SDL_PIXELFORMAT_ARGB8888);
                        SDL_Rect src{cx - 56, cy - 28, 112, 56}, dst{0, 0, 112, 56};
                        SDL_FillRect(crop, nullptr, 0xFF000000);
                        SDL_BlitSurface(full, &src, crop, &dst);
                        SDL_FreeSurface(full);
                        SDL_SetRenderTarget(r, nullptr);
                        frames.push_back(crop);
                        scales.push_back(l.growScale());
                        ticksAt.push_back(g);
                    }
                    if (l.solid()) {
                        for (size_t k = 0; k < scales.size(); ++k) std::printf("type %d: tick +%d scale %.2f\n", type, ticksAt[k], scales[k]);
                        for (const auto& sz : sizes) {
                            const int k = sz.w == 1280 ? 3 : 1;
                            SDL_Surface* strip = SDL_CreateRGBSurfaceWithFormat(0, 112 * k * static_cast<int>(frames.size()), 56 * k, 32, SDL_PIXELFORMAT_ARGB8888);
                            for (size_t f = 0; f < frames.size(); ++f) {
                                SDL_Rect d{static_cast<int>(f) * 112 * k, 0, 112 * k, 56 * k};
                                SDL_BlitScaled(frames[f], nullptr, strip, &d);
                            }
                            savePng(strip, "lift_type" + std::to_string(type) + "_grow_" + sz.tag);
                            SDL_FreeSurface(strip);
                        }
                        done = true;
                        break;
                    }
                }
            }
            for (SDL_Surface* f : frames) SDL_FreeSurface(f);
            v.stopPlaytest();
            if (!done) std::printf("type %d: level %zu: no grow seen, trying the next\n", type, li);
        }
        if (!done) std::printf("type %d: no level with a usable lift\n", type);
    }

    // ---- C: the talk prompt fading in and out, over a real world frame ----
    v.openLevel(0);
    v.startPlaytest();
    for (int t = 0; t < 30; ++t) v.tick();
    for (const auto& sz : sizes) {
        screenLayout() = ScreenLayout{};
        screenLayout().update(sz.w, sz.h);
        kit::setStyle("SMB");
        SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, sz.w, sz.h);
        const float alphas[] = {0.0f, 0.25f, 0.5f, 0.75f, 1.0f, 1.0f, 0.75f, 0.5f, 0.25f, 0.0f};
        const int n = static_cast<int>(sizeof alphas / sizeof alphas[0]);
        const int cw = sz.w == 1280 ? 360 : 140, ch = sz.w == 1280 ? 200 : 70;
        SDL_Surface* strip = SDL_CreateRGBSurfaceWithFormat(0, cw * n, ch, 32, SDL_PIXELFORMAT_ARGB8888);
        for (int i = 0; i < n; ++i) {
            SDL_SetRenderTarget(r, world);
            v.render(1.0);
            SDL_SetRenderTarget(r, target);
            const ScreenLayout& s = screenLayout();
            SDL_Rect dst{s.worldX, s.worldY, s.screenW, s.screenH};
            SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
            SDL_RenderClear(r);
            SDL_RenderCopy(r, world, nullptr, &dst);
            // The prompt over the middle of the view (a fixed spot: a speaker is not needed to see the fade and the rise).
            drawTalkPrompt(r, skin, 208.0f, 120.0f, "Up", i * 6, false, alphas[i]);
            SDL_Surface* full = grab(r, sz.w, sz.h);
            const int midX = static_cast<int>((s.worldX + 208 * s.worldPx) / s.uiScale * s.uiScale), midY = static_cast<int>((s.worldY + 120 * s.worldPx));
            SDL_Rect src{midX - cw / 2, midY - ch + 20, cw, ch}, d{i * cw, 0, cw, ch};
            SDL_BlitSurface(full, &src, strip, &d);
            SDL_FreeSurface(full);
        }
        SDL_SetRenderTarget(r, nullptr);
        savePng(strip, std::string("talk_prompt_") + sz.tag);
        SDL_FreeSurface(strip);
        SDL_DestroyTexture(target);
    }
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
