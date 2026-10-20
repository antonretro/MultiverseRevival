// Renders the HUD and a sample menu with the original art, without opening a window.
// Run: build/mvr_ui_preview <game folder containing Resources> [out dir = build]
// Writes ui_preview.png (modern HUD + menu) and ui_preview_classic.png (classic HUD, which is
// the one that shows the world name), both 416x240 scaled 3x. Falls back to .bmp if PNG saving
// is unavailable.
#include <cstdio>
#include <filesystem>
#include <string>
#define SDL_MAIN_HANDLED  // plain console main(), no SDL2main
#include <SDL.h>
#include <SDL_image.h>
#include "engine/render/TextureCache.h"
#include "engine/ui/UiKit.h"
#include "game/ui/Hud.h"

using namespace mvr;

namespace {

constexpr int kW = Hud::kScreenW, kH = Hud::kScreenH, kScale = 3;

bool save(SDL_Surface* frame, const std::string& base) {
    SDL_Surface* big = SDL_CreateRGBSurfaceWithFormat(0, kW * kScale, kH * kScale, 32, SDL_PIXELFORMAT_ARGB8888);
    SDL_Rect dst{0, 0, kW * kScale, kH * kScale};
    SDL_SetSurfaceBlendMode(frame, SDL_BLENDMODE_NONE);
    SDL_BlitScaled(frame, nullptr, big, &dst);  // nearest-neighbour
    bool ok = IMG_SavePNG(big, (base + ".png").c_str()) == 0;
    if (ok) std::printf("wrote %s.png\n", base.c_str());
    else {
        ok = SDL_SaveBMP(big, (base + ".bmp").c_str()) == 0;
        if (ok) std::printf("wrote %s.bmp\n", base.c_str());
    }
    SDL_FreeSurface(big);
    return ok;
}

void clear(SDL_Renderer* r) {
    SDL_SetRenderDrawColor(r, 0x5C, 0x94, 0xFC, 0xFF);  // overworld sky
    SDL_RenderClear(r);
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::printf("usage: mvr_ui_preview <game folder containing Resources> [out dir]\n");
        return 2;
    }
    const std::string spriteDir = (std::filesystem::path(argv[1]) / "Resources" / "Sprite").string();
    const std::string outDir = argc > 2 ? argv[2] : "build";
    SDL_SetMainReady();
    if (SDL_Init(0) != 0) { std::printf("SDL_Init: %s\n", SDL_GetError()); return 1; }
    IMG_Init(IMG_INIT_PNG);

    SDL_Surface* frame = SDL_CreateRGBSurfaceWithFormat(0, kW, kH, 32, SDL_PIXELFORMAT_ARGB8888);
    SDL_Renderer* r = SDL_CreateSoftwareRenderer(frame);
    if (!r) { std::printf("renderer: %s\n", SDL_GetError()); return 1; }
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);

    int rc = 0;
    try {
        TextureCache tex(r);
        tex.setSearchPaths({spriteDir});
        const Hud hud = Hud::load(spriteDir);
        const UiSkin skin = UiSkin::load(tex, spriteDir);

        HudValues v;
        v.lives = 3; v.coins = 12; v.score = 1200; v.time = 300; v.worldName = "1-1";
        v.pMeter = 30;

        // Modern HUD + a pause-style menu.
        clear(r);
        hud.draw(r, tex, v, 0);
        UiMenu menu;
        menu.add("Continue");
        menu.add("Retry");
        menu.add("Exit Level");
        menu.layoutCentered(skin.font(), kW / 2, 98);
        menu.setFocus(0);
        const UiRect b = menu.bounds();
        drawWindow(r, skin, {b.x - 20, b.y - 18, b.w + 40, b.h + 32}, "WORLD 1-1");
        menu.draw(r, skin);
        // The four original 9-slice styles along the bottom, for reference.
        const PanelStyle styles[] = {PanelStyle::Brown, PanelStyle::Block, PanelStyle::Raised, PanelStyle::Navy};
        for (int i = 0; i < 4; ++i) skin.panel(r, {64 + i * 76, 196, 60, 28}, styles[i]);
        SDL_RenderPresent(r);
        if (!save(frame, outDir + "/ui_preview")) rc = 1;

        // Classic HUD (shows MARIO / WORLD / TIME).
        clear(r);
        hud.draw(r, tex, v, 0, Hud::Layout::Classic);
        SDL_RenderPresent(r);
        if (!save(frame, outDir + "/ui_preview_classic")) rc = 1;
    } catch (const std::exception& e) {
        std::printf("error: %s\n", e.what());
        rc = 1;
    }
    SDL_DestroyRenderer(r);
    SDL_FreeSurface(frame);
    IMG_Quit();
    SDL_Quit();
    return rc;
}
