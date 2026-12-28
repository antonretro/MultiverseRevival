// Things coming out of a block never show under it: for every block content on the palette (2xxx item types), a "?"
// block and a brick holding it are hit from below and 40 ticks are drawn; the rows just under the block's bottom
// edge must stay exactly as they were before the hit (the bump lifts the block up to 4 px; what rises must not show
// in that gap). Also checks Yoshi Eggs and vines start on the block's top edge.
// Run: build/mvr_emerge_clip_tests <game data folder> [more folders]
#include <SDL.h>
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>
#include "game/editor/Palette.h"
#include "game/states/LevelViewer.h"

using namespace mvr;

static int failures = 0;
#define CHECK(c, msg)                                   \
    do {                                                \
        if (!(c)) { ++failures; std::printf("FAIL: %s\n", msg); } \
    } while (0)

static std::vector<Uint32> grab(SDL_Renderer* r, SDL_Rect rc) {
    std::vector<Uint32> px(static_cast<size_t>(rc.w * rc.h));
    SDL_RenderReadPixels(r, &rc, SDL_PIXELFORMAT_ARGB8888, px.data(), rc.w * 4);
    return px;
}

int main(int argc, char** argv) {
    std::vector<std::string> dirs(argv + 1, argv + argc);
    if (dirs.empty()) { std::printf("usage: mvr_emerge_clip_tests <data folder>...\n"); return 2; }
    SDL_Init(SDL_INIT_VIDEO);
    SDL_Window* win = SDL_CreateWindow("emerge clip", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 416, 240);

    std::vector<int> contents;
    for (const auto& tab : paletteTabs())
        for (const auto& panel : tab.panels)
            for (const auto& button : panel.buttons)
                for (const auto& v : button.variants)
                    if (v.type >= 2000 && v.type < 3000 && std::find(contents.begin(), contents.end(), v.type) == contents.end())
                        contents.push_back(v.type);

    LevelViewer v(r, dirs);
    const int bx = 12, by = 8;  // block tile; nothing else near it
    int checked = 0;
    for (const char* style : {"SMB", "SMB3", "SMW"}) {
        for (int c : contents) {
            for (uint16_t tile : {uint16_t(2), uint16_t(1)}) {  // "?" block, brick
                v.newLevel("Emerge clip");
                v.levelData()["GameTheme"] = style;
                v.applySettings();
                v.startPlaytest(40.0f, static_cast<float>((v.level().heightTiles - 3) * 16));  // Mario far away
                v.testPlaceBlock(bx, by, tile, c);
                v.setCamera(0, 0);
                for (int k = 0; k < 2; ++k) v.tick();
                // The strip under the block: its width, from its bottom edge down 6 px (the bump is at most 4).
                SDL_SetRenderTarget(r, target);
                v.setCamera(0, 0);
                v.render(1.0);
                const SDL_Rect strip{bx * 16 - 4, (by + 1) * 16, 24, 6};
                const std::vector<Uint32> before = grab(r, strip);
                SDL_SetRenderTarget(r, nullptr);
                v.testHitBlock(bx, by);
                bool clean = true;
                for (int t = 0; t < 40 && clean; ++t) {
                    v.tick();
                    SDL_SetRenderTarget(r, target);
                    v.setCamera(0, 0);
                    v.render(1.0);
                    clean = grab(r, strip) == before;
                    SDL_SetRenderTarget(r, nullptr);
                    if (!clean) std::printf("  %s content %d tile %d: drawn under the block at tick %d\n", style, c, tile, t + 1);
                }
                CHECK(clean, "nothing shows under the block while its content comes out");
                ++checked;
            }
        }
    }
    // Yoshi Egg and vine start on the block's top edge (they never rise through it).
    {
        v.newLevel("Emerge clip");
        v.applySettings();
        v.startPlaytest(40.0f, static_cast<float>((v.level().heightTiles - 3) * 16));
        v.testPlaceBlock(bx, by, 2, 2019);
        v.testHitBlock(bx, by);
        CHECK(!v.finalObjects().eggs.empty() && v.finalObjects().eggs.back().y() <= by * 16.0f, "Yoshi Egg sits on the block's top");
        v.testPlaceBlock(bx + 3, by, 2, 2017);
        v.testHitBlock(bx + 3, by);
        CHECK(!v.finalObjects().growing.empty() && v.finalObjects().growing.back().vine.y() <= by * 16.0f, "Vine grows from the block's top");
        CHECK(v.finalObjects().growing.back().vine.maxTiles() == std::min(by, GrowingVine::kDefaultTiles), "a vine without a Length keeps the default");
        v.testPlaceBlock(bx + 5, by, 2, 2017, 3);  // the Item entry's own Length (Until Death Do Us Part: 38 and 45 tiles)
        v.testHitBlock(bx + 5, by);
        CHECK(v.finalObjects().growing.size() == 2 && v.finalObjects().growing.back().vine.maxTiles() == 3, "a vine grows as long as its Length says");
    }
    std::printf("%zu block contents x 3 styles x 2 blocks = %d hits drawn\n", contents.size(), checked);
    std::printf(failures ? "\n%d FAILED\n" : "\nall passed\n", failures);
    std::fflush(stdout);
    std::_Exit(failures ? 1 : 0);
}
