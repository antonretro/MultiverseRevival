// Mario never starts inside solid tiles. A stage with no Starting Point starts at x 24 on the row three tiles above the bottom; when that
// spot is ground (1-3 Bullet Bill Heights has no start point and ground there) he starts at the first free spot straight up. A start
// on open ground is not moved.
// Run: build/mvr_spawn_tests <game data folder> [more folders]
#include <SDL.h>
#include <SDL_image.h>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include "game/states/LevelViewer.h"

using namespace mvr;

static int failures = 0;
#define CHECK(c, msg)                                             \
    do {                                                          \
        if (!(c)) { ++failures; std::printf("FAIL: %s\n", msg); } \
    } while (0)

static bool inSolid(const LevelViewer& v) {
    const float x = v.playerX(), y = v.playerY();
    const int h = v.playerBig() ? 32 : 16;
    for (int tx = static_cast<int>(std::floor((x - 6) / 16)); tx <= static_cast<int>(std::floor((x + 5.9f) / 16)); ++tx)
        for (int ty = static_cast<int>(std::floor((y - h) / 16)); ty <= static_cast<int>(std::floor((y - 1) / 16)); ++ty)
            if (v.beatCollision(tx, ty) == TileCollision::Solid) return true;
    return false;
}

int main(int argc, char** argv) {
    std::vector<std::string> dirs;
    std::string outDir;
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--out" && i + 1 < argc) outDir = argv[++i];
        else dirs.push_back(argv[i]);
    }
    if (dirs.empty()) { std::printf("usage: mvr_spawn_tests <data folder>...\n"); return 2; }
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("spawn", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 416, 240);
    {
        LevelViewer v(r, dirs);
        v.newLevel("Spawn test");
        v.applySettings();
        const float feet = static_cast<float>((v.level().heightTiles - 3) * 16);
        v.startPlaytest();
        const float openX = v.playerX();
        CHECK(std::fabs(v.playerY() - feet) < 0.01f, "Open start: Mario stays on the default spot");
        CHECK(!inSolid(v), "Open start: not inside solid tiles");
        v.stopPlaytest();

        // Ground over the default spot: bricks from 6 rows above the spot down to the stage bottom, at tiles 0..3
        const int top = v.level().heightTiles - 3 - 6;
        for (int tx = 0; tx <= 3; ++tx)
            for (int ty = top; ty < v.level().heightTiles; ++ty) v.editTile(tx, ty, 1);
        v.startPlaytest();
        CHECK(!inSolid(v), "Start inside ground: Mario is moved clear of the solid tiles");
        CHECK(v.playerY() <= static_cast<float>(top * 16) + 0.01f && v.playerY() > static_cast<float>(top * 16) - 2.0f,
              "Start inside ground: Mario stands on top of the ground (first free spot straight up)");
        CHECK(std::fabs(v.playerX() - openX) < 0.01f, "Start inside ground: x is unchanged");
        if (!outDir.empty()) {  // the shot: Mario on top of the ground column
            SDL_SetRenderTarget(r, target);
            v.setCamera(0, 1e9);
            v.render(1.0);
            std::vector<uint32_t> px(416 * 240);
            SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, px.data(), 416 * 4);
            SDL_SetRenderTarget(r, nullptr);
            SDL_Surface* sf = SDL_CreateRGBSurfaceWithFormatFrom(px.data(), 416, 240, 32, 416 * 4, SDL_PIXELFORMAT_ARGB8888);
            IMG_SavePNG(sf, (outDir + "/spawn_in_ground.png").c_str());
            SDL_FreeSurface(sf);
        }
        v.stopPlaytest();

        // (Also here: the level's own sky colour.) BackgroundColor is a signed ARGB int: black is -16777216 and must give a black sky;
        // a positive colour is used as it is; no key = the style's colour.
        v.newLevel("Sky colour");
        v.applySettings();
        const int styleSky = v.themeReport().bgColor;
        v.levelData()["BackgroundColor"] = -16777216;
        v.applySettings();
        CHECK(v.themeReport().bgColor == 0, "BackgroundColor -16777216 (opaque black) gives a black sky");
        v.levelData()["BackgroundColor"] = 0xB56B00 | 0;
        v.applySettings();
        CHECK(v.themeReport().bgColor == 0xB56B00, "A positive BackgroundColor is used as it is");
        v.levelData().erase("BackgroundColor");
        v.applySettings();
        CHECK(v.themeReport().bgColor == styleSky, "No BackgroundColor: the style's sky");
    }
    {  // Rain 6039 is an area: the counter rises 1 per 20 ticks while Mario is inside, falls outside
        LevelViewer v(r, dirs);
        v.newLevel("Rain area");
        v.applySettings();
        v.levelData()["EventObject"].push_back({{"Type", 6039}, {"X", 24.0}, {"Y", 1000.0}, {"Width", 10}});         // around Mario's start, no Height
        v.levelData()["EventObject"].push_back({{"Type", 6039}, {"X", 2000.0}, {"Y", 1000.0}, {"Width", 4}, {"Height", 5}});  // far away
        v.objectsChanged();
        v.startPlaytest();
        CHECK(v.rainNow() == 0, "Rain: nothing falls before Mario has been in the area a while");
        for (int i = 0; i < 41; ++i) v.tick();
        CHECK(v.rainNow() >= 1 && v.rainNow() <= 3, "Rain: the counter climbs 1 per 20 ticks while Mario is inside");
        for (int i = 0; i < 400; ++i) v.tick();
        CHECK(v.rainNow() == 10, "Rain: it tops out at 10 (full rain, sky fully dark)");
        {  // Anthony: "falling one way, but it's pointing in one way". v7.8 drops fall DOWN-LEFT (vx -3..-2, vy 6..8), the way
           // their Effect.sprite frames 0x7a / 0x7b lean; the old streaks leaned left but scrolled right.
            int drops = 0;
            bool allDownLeft = true, framesOk = true;
            for (const RainDrop& d : v.rainDrops()) {
                if (d.splash) { framesOk = framesOk && (d.frame() == 0x7c || d.frame() == 0x7d); continue; }
                ++drops;
                allDownLeft = allDownLeft && d.vx >= -3.0f && d.vx <= -2.0f && d.vy >= 6.0f && d.vy <= 8.0f;
                framesOk = framesOk && (d.frame() == 0x7a || d.frame() == 0x7b);
            }
            CHECK(drops > 50, "Rain: full rain keeps a screenful of drops falling");
            CHECK(allDownLeft, "Rain: every drop moves down-left (vx -3..-2, vy 6..8), matching the sprite's lean");
            CHECK(framesOk, "Rain: drops are Effect frames 0x7a / 0x7b, splashes 0x7c / 0x7d");
            const std::vector<RainDrop> before = v.rainDrops();
            v.tick();
            int moved = 0;
            for (const RainDrop& a : before) {
                if (a.splash) continue;
                for (const RainDrop& d : v.rainDrops())
                    if (!d.splash && d.age == a.age + 1 && d.vx == a.vx && d.vy == a.vy &&
                        std::fabs(d.x - (a.x + a.vx)) < 0.01f && std::fabs(d.y - (a.y + a.vy)) < 0.01f) { ++moved; break; }
            }
            CHECK(moved > 20, "Rain: drops move by their own velocity each tick (down-left, along their slant)");
        }
        v.stopPlaytest();
    }
    // (And the environments' dark layer, Demo 2.1 FUN_00583ba0: 1 Dark cave max(65, 95 - n)%, 6 less max(45, 75 - n)%, 2 Lighthouse sine.)
    CHECK(LevelViewer::darknessAlpha(1, 0, 0) == 95 * 255 / 100 && LevelViewer::darknessAlpha(1, 1, 0) == 94 * 255 / 100 && LevelViewer::darknessAlpha(1, 60, 0) == 65 * 255 / 100,
          "Dark cave: 95% black with no light, one point less per light, never under 65%");
    CHECK(LevelViewer::darknessAlpha(6, 0, 0) == 75 * 255 / 100 && LevelViewer::darknessAlpha(6, 100, 0) == 45 * 255 / 100, "Dark cave (less): 75% down to 45%");
    CHECK(LevelViewer::darknessAlpha(2, 0, 0) == 95 * 255 / 100 && LevelViewer::darknessAlpha(2, 40, 0) == 165 && LevelViewer::darknessAlpha(0, 5, 0) == 0,
          "Lighthouse: 95% at the sine's zero, 165 when the lights pull it under 65%; Normal has no dark layer");
    std::printf(failures ? "\n%d FAILED\n" : "\nall passed\n", failures);
    std::fflush(stdout);
    std::_Exit(failures ? 1 : 0);
}
