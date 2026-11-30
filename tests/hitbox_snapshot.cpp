// Hitbox overlay shots (ours): opens real levels, optionally puts Mario into a form / ducking at a spot, turns Show hitboxes
// on and saves a PNG per line of a spec file.
// Run: build/mvr_hitbox_snapshot <out folder> <spec file> <game data folder> [more folders]      (or: ... list <data folders> to print the level labels)
// Spec line:  name|level label substring|feetX|feetY|form|duck|walkTicks|settleTicks|overlay
//   feetX / feetY  pixels, -1 = the level's start; form  None / Fire / ... (powerup name) or Big (plain mushroom);
//   duck 1 = hold Down;  walkTicks = ticks holding Right first;  settleTicks = ticks after;  overlay 0 / 1.
// The PNGs show the original art: keep them local (build/ is git-ignored).
#include <SDL.h>
#include <SDL_image.h>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include "game/player/Costume.h"
#include "game/player/PowerUp.h"
#include "game/states/LevelViewer.h"

namespace fs = std::filesystem;
using namespace mvr;

int main(int argc, char** argv) {
    if (argc < 4) { std::printf("usage: mvr_hitbox_snapshot <out folder> <spec file|list> <data folder>...\n"); return 2; }
    const std::string outDir = argv[1], specPath = argv[2];
    std::vector<std::string> dirs(argv + 3, argv + argc);
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("hitbox snapshot", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 416, 240);
    fs::create_directories(outDir);
    LevelViewer v(r, dirs);

    if (specPath == "list") {
        for (size_t i = 0; i < v.levelCount(); ++i) std::printf("%zu\t%s\n", i, v.levelLabel(i).c_str());
        return 0;
    }

    if (specPath == "costumes") {  // every costume standing and ducking on flat ground with the overlay: two contact sheets
        size_t pick = 0;
        for (size_t i = 0; i < v.levelCount(); ++i)
            if (v.levelLabel(i).find("Classic/1-1") != std::string::npos) { pick = i; break; }
        const std::vector<int> ids = costume::available(dirs);
        constexpr int kCols = 16, kTileW = 40, kTileH = 56;
        const int rows = (static_cast<int>(ids.size()) + kCols - 1) / kCols;
        for (int duck = 0; duck < 2; ++duck) {
            SDL_Surface* sheet = SDL_CreateRGBSurfaceWithFormat(0, kCols * kTileW, std::max(1, rows) * kTileH, 32, SDL_PIXELFORMAT_ARGB8888);
            SDL_FillRect(sheet, nullptr, 0xFF303030);
            int n = 0;
            for (int id : ids) {
                v.openLevel(pick);
                v.setShowHitboxes(true);
                v.startPlaytest();
                for (int t = 0; t < 30; ++t) v.tick();
                v.wearCostume(id);
                if (duck) v.setTestInput([] { PlayerInput in; in.down = true; return in; }());
                for (int t = 0; t < 12; ++t) v.tick();
                SDL_SetRenderTarget(r, target);
                v.render(1.0);
                SDL_Surface* s0 = SDL_CreateRGBSurfaceWithFormat(0, 416, 240, 32, SDL_PIXELFORMAT_ARGB8888);
                SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s0->pixels, s0->pitch);
                SDL_SetRenderTarget(r, nullptr);
                // Mario's box is the magenta outline: crop around its bottom centre.
                int minX = 416, maxX = -1, maxY = -1;
                for (int y = 0; y < 240; ++y)
                    for (int x = 0; x < 416; ++x)
                        if ((static_cast<Uint32*>(s0->pixels)[y * (s0->pitch / 4) + x] & 0xFFFFFF) == 0xFF00FF) { minX = std::min(minX, x); maxX = std::max(maxX, x); maxY = std::max(maxY, y); }
                if (maxX >= 0) {
                    SDL_Rect src{(minX + maxX) / 2 - kTileW / 2, maxY + 4 - kTileH, kTileW, kTileH};
                    SDL_Rect dst{(n % kCols) * kTileW, (n / kCols) * kTileH, kTileW, kTileH};
                    SDL_BlitSurface(s0, &src, sheet, &dst);
                } else std::printf("costume %d: no box drawn%s", id, "\n");
                SDL_FreeSurface(s0);
                v.setTestInput(PlayerInput{});
                v.stopPlaytest();
                ++n;
            }
            const std::string out = (fs::path(outDir) / (duck ? "costumes_ducking.png" : "costumes_standing.png")).string();
            IMG_SavePNG(sheet, out.c_str());
            SDL_FreeSurface(sheet);
            std::printf("%d costumes -> %s%s", n, out.c_str(), "\n");
        }
        return 0;
    }
    if (specPath == "themes") {  // the style (gameTheme) of every level, to pick an SMW / NSMB / SMB one
        for (size_t i = 0; i < v.levelCount(); ++i) {
            v.openLevel(i);
            std::printf("%zu\t%s\t%s\n", i, v.levelLabel(i).c_str(), v.level().gameTheme.c_str());
        }
        return 0;
    }
    if (specPath.rfind("gaps:", 0) == 0) {  // one-tile gaps (solid floor, 1 empty row, solid ceiling) in the first level matching the label
        const std::string want = specPath.substr(5);
        for (size_t i = 0; i < v.levelCount(); ++i) {
            if (v.levelLabel(i).find(want) == std::string::npos) continue;
            v.openLevel(i);
            const Level& L = v.level();
            std::printf("%s (%dx%d)\n", v.levelLabel(i).c_str(), L.widthTiles, L.heightTiles);
            int shown = 0;
            for (int tx = 0; tx < L.widthTiles && shown < 12; ++tx)
                for (int ty = 2; ty < L.heightTiles - 1 && shown < 12; ++ty)
                    if (L.tileAt(tx, ty) && !L.tileAt(tx, ty - 1) && L.tileAt(tx, ty - 2) && L.tileAt(tx + 1, ty) && !L.tileAt(tx + 1, ty - 1) && L.tileAt(tx + 1, ty - 2)) {
                        std::printf("  gap at tile x=%d, floor row %d -> feetX %d feetY %d\n", tx, ty, tx * 16 + 16, ty * 16);
                        ++shown;
                    }
            break;
        }
        return 0;
    }

    auto key = [&](SDL_Keycode k, bool down) {
        SDL_Event e{};
        e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
        e.key.keysym.sym = k;
        e.key.keysym.scancode = SDL_GetScancodeFromKey(k);
        v.handleEvent(e);
    };
    auto shoot = [&](const std::string& name) {
        SDL_SetRenderTarget(r, target);
        v.render(1.0);
        v.renderHud();
        SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, 416, 240, 32, SDL_PIXELFORMAT_ARGB8888);
        SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
        SDL_SetRenderTarget(r, nullptr);
        IMG_SavePNG(s, (fs::path(outDir) / (name + ".png")).string().c_str());
        SDL_FreeSurface(s);
    };

    std::ifstream in(specPath);
    std::string line;
    int shots = 0;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        std::vector<std::string> f;
        std::stringstream ss(line);
        for (std::string part; std::getline(ss, part, '|');) f.push_back(part);
        if (f.size() < 9) { std::printf("bad spec line: %s\n", line.c_str()); continue; }
        size_t pick = v.levelCount();
        for (size_t i = 0; i < v.levelCount(); ++i)
            if (v.levelLabel(i).find(f[1]) != std::string::npos) { pick = i; break; }
        if (pick == v.levelCount()) { std::printf("%s: no level matching '%s'\n", f[0].c_str(), f[1].c_str()); continue; }
        v.openLevel(pick);
        v.setShowHitboxes(f[8] == "1");
        v.startPlaytest(static_cast<float>(std::atof(f[2].c_str())), static_cast<float>(std::atof(f[3].c_str())));
        for (int t = 0; t < 30; ++t) v.tick();  // land
        if (f[4] == "Big") v.giveBig();
        else if (f[4] != "None") {
            for (int i = 0; i < static_cast<int>(powerup::Form::Count); ++i)
                if (f[4] == powerup::info(static_cast<powerup::Form>(i)).name) v.giveForm(static_cast<powerup::Form>(i));
        }
        for (int t = 0; t < 10; ++t) v.tick();
        const int walk = std::atoi(f[6].c_str()), settle = std::atoi(f[7].c_str());
        if (walk > 0) { key(SDLK_RIGHT, true); for (int t = 0; t < walk; ++t) v.tick(); key(SDLK_RIGHT, false); }
        if (f[5] == "1") key(SDLK_DOWN, true);
        for (int t = 0; t < settle; ++t) v.tick();
        shoot(f[0]);
        key(SDLK_DOWN, false);
        v.stopPlaytest();
        std::printf("%s -> %s\n", f[0].c_str(), v.levelLabel(pick).c_str());
        ++shots;
    }
    std::printf("%d shots in %s\n", shots, outDir.c_str());
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
