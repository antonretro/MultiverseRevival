// Renders the "Slope test" level (ours; no original build has slope art) so the slope look can be checked per style.
// Run: build/mvr_slope_snapshot <out.png> <game data folder> [style]
// The PNG contains original theme art: keep it local (build/ and temp/ are git-ignored).
#include <SDL.h>
#include <SDL_image.h>
#include <cstdio>
#include <string>
#include "engine/assets/GroundAutoTile.h"
#include "engine/assets/Level.h"
#include "engine/assets/LevelWriter.h"
#include "game/states/LevelViewer.h"

using namespace mvr;

static Level makeLevel(const std::string& style) {
    Level lv;
    lv.widthTiles = 16 * Level::kPageTiles;
    lv.heightTiles = Level::kPageTiles;
    lv.tiles.assign(static_cast<size_t>(lv.widthTiles) * lv.heightTiles, 0);
    auto set = [&](int x, int y, int id) { lv.tiles[static_cast<size_t>(y) * lv.widthTiles + x] = static_cast<uint16_t>(id); };
    const int g = lv.heightTiles - 3;
    for (int y = g; y < lv.heightTiles; ++y)
        for (int x = 0; x < lv.widthTiles; ++x) set(x, y, GroundAutoTile::kGround);
    auto fill = [&](int x0, int x1, int top) {
        for (int x = x0; x <= x1; ++x)
            for (int y = top; y < g; ++y) set(x, y, GroundAutoTile::kGround);
    };
    set(10, g - 1, 0x300); set(11, g - 2, 0x300); set(12, g - 3, 0x300);
    fill(11, 11, g - 1); fill(12, 12, g - 2);
    fill(13, 18, g - 3);
    set(19, g - 3, 0x301); set(20, g - 2, 0x301); set(21, g - 1, 0x301);
    fill(19, 19, g - 2); fill(20, 20, g - 1);
    set(28, g - 1, 0x302); set(29, g - 1, 0x303);
    fill(30, 36, g - 1);
    set(37, g - 1, 0x304); set(38, g - 1, 0x305);
    lv.gameTheme = style;
    lv.theme = "Overworld";
    lv.title = "Slope test";
    lv.raw = {{"Version", "Neoarc's Mario Map v2.4"}, {"Title", lv.title}, {"Creator", "Multiverse Revival"},
              {"GameTheme", lv.gameTheme}, {"Theme", lv.theme}, {"MaxPage", 16}, {"MaxVerticalPage", 1}, {"Time", 300},
              {"MapObject", nlohmann::json::array({{{"Type", 1003}, {"X", 3}, {"Y", lv.heightTiles - 4}}})}};
    return lv;
}

int main(int argc, char** argv) {
    if (argc < 3) { std::printf("usage: mvr_slope_snapshot <out.png> <data folder> [style]\n"); return 2; }
    const std::string out = argv[1];
    const std::string style = argc > 3 ? argv[3] : "SMB";
    const std::string tmp = "temp/slope_shot_" + style + ".sfmb_map";
    saveLevel(makeLevel(style), tmp);

    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("slope shot", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 416, 240);
    int rc = 0;
    {
        LevelViewer v(r, {argv[2]});
        const size_t i = v.addLevelFile(tmp);
        v.openLevel(i);
        v.startPlaytest(150, 208);
        for (int t = 0; t < 20; ++t) v.tick();
        SDL_SetRenderTarget(r, target);
        v.render(1.0);
        SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, 416, 240, 32, SDL_PIXELFORMAT_ARGB8888);
        SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
        SDL_SetRenderTarget(r, nullptr);
        SDL_Surface* big = SDL_CreateRGBSurfaceWithFormat(0, 416 * 3, 240 * 3, 32, SDL_PIXELFORMAT_ARGB8888);
        SDL_BlitScaled(s, nullptr, big, nullptr);
        IMG_SavePNG(big, out.c_str());
        SDL_FreeSurface(big);
        SDL_FreeSurface(s);
        std::printf("saved %s\n", out.c_str());
    }
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return rc;
}
