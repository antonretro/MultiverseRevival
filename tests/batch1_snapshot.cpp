// Batch 1 objects in real levels: finds every level that places 2037-2039 / 3006 / 3007 / 3015 / 3024 / 3025 / 6018-6022, plays it
// for 10 s from the start (crash / error check), then puts Mario next to each such object, runs 1.5 s and saves a PNG.
// Run: build/mvr_batch1_snapshot <out folder> <game data folder> [more folders]
// The PNGs show the original art: keep them local (build/ is git-ignored).
#include <SDL.h>
#include <SDL_image.h>
#include <cstdio>
#include <filesystem>
#include <set>
#include <string>
#include "engine/platform/Screen.h"
#include "engine/render/TextureCache.h"
#include "game/states/LevelViewer.h"

namespace fs = std::filesystem;
using namespace mvr;

static const std::set<int> kIds = {2037, 2038, 2039, 3006, 3007, 3015, 3024, 3025, 6018, 6019, 6021, 6022};

static std::string safe(std::string s) {
    for (char& c : s)
        if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_' || c == '.')) c = '_';
    return s;
}

int main(int argc, char** argv) {
    if (argc < 3) { std::printf("usage: mvr_batch1_snapshot <out folder> <data folder>...\n"); return 2; }
    const std::string outDir = argv[1];
    std::vector<std::string> dirs(argv + 2, argv + argc);
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("batch 1 snapshot", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 416, 240);
    fs::create_directories(outDir);

    LevelViewer v(r, dirs);
    int levels = 0, shots = 0, errors = 0;
    auto shoot = [&](const std::string& name) {
        SDL_SetRenderTarget(r, target);
        v.render(1.0);
        v.renderHud();
        SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, 416, 240, 32, SDL_PIXELFORMAT_ARGB8888);
        SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
        SDL_SetRenderTarget(r, nullptr);
        IMG_SavePNG(s, (fs::path(outDir) / (name + ".png")).string().c_str());
        SDL_FreeSurface(s);
        ++shots;
    };
    for (size_t i = 0; i < v.levelCount(); ++i) {
        v.openLevel(i);
        const nlohmann::json& raw = v.level().raw;
        struct Hit { std::string group; int type; double x, y; };
        std::vector<Hit> hits;
        for (const char* g : {"Enemy", "EventObject", "Item"}) {
            auto it = raw.find(g);
            if (it == raw.end() || !it->is_array()) continue;
            for (const auto& o : *it) {
                if (!o.is_object() || !kIds.count(o.value("Type", 0))) continue;
                Hit h{g, o.value("Type", 0), o.value("X", 0.0), o.value("Y", 0.0)};
                if (h.group == "Item") {  // inside a block: Index = ty * width + tx
                    const int idx = o.value("Index", 0), w = std::max(1, v.level().widthTiles);
                    const int tx = idx % w, ty = idx / w;
                    h.x = tx * 16 + 8;
                    h.y = (ty + 2) * 16;  // head right under the block: the first jump tick hits it
                }
                hits.push_back(h);
            }
        }
        if (hits.empty()) continue;
        ++levels;
        const std::string label = v.levelLabel(i);
        // Play 10 s from the start, standing still and then running right with jumps (input through events).
        v.startPlaytest();
        auto key = [&](SDL_Keycode k, bool down) {
            SDL_Event e{};
            e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
            e.key.keysym.sym = k;
            e.key.keysym.scancode = SDL_GetScancodeFromKey(k);
            v.handleEvent(e);
        };
        key(SDLK_RIGHT, true);
        for (int t = 0; t < 600; ++t) {
            if (t % 40 == 0) key(SDLK_z, true);
            if (t % 40 == 20) key(SDLK_z, false);
            v.tick();
            if (v.takeEvent() != LevelViewer::Event::None) { v.continueAfterDeath(); key(SDLK_RIGHT, true); }
        }
        key(SDLK_RIGHT, false);
        key(SDLK_z, false);
        const std::string st = v.status();
        const bool bad = st.find("ERROR") != std::string::npos;
        errors += bad;
        std::printf("%s  %zu objects%s\n", label.c_str(), hits.size(), bad ? ("  " + st).c_str() : "");
        // One shot per object type in this level.
        std::set<int> done;
        for (const Hit& h : hits) {
            if (done.count(h.type)) continue;
            done.insert(h.type);
            const bool onTop = h.type == 6018 || h.type == 6019 || h.type == 6021 || h.type == 6022 || h.group == "Item";
            v.startPlaytest(static_cast<float>(onTop ? h.x : h.x - 72), static_cast<float>(h.y));
            for (int t = 0; t < (h.group == "Item" ? 45 : 90); ++t) {
                if (h.group == "Item" && t == 0) key(SDLK_z, true);  // jump into the block above
                if (h.group == "Item" && t == 30) key(SDLK_z, false);
                v.tick();
                if (v.takeEvent() != LevelViewer::Event::None) v.continueAfterDeath();
            }
            shoot(safe(label) + "_" + std::to_string(h.type));
        }
        v.stopPlaytest();
    }
    std::printf("\n%d levels, %d shots, %d with errors\n", levels, shots, errors);
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return errors ? 1 : 0;
}
