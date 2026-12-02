// Doors 6023, keys 2025 and P-switches 6020 in real levels: plays each level that places them for 10 s (crash / error
// check), then puts Mario in front of the first few of each object and saves a PNG. P-switches get a second shot after
// Mario steps on them (pressed frame 56 + the stage timer).
// Run: build/mvr_door_snapshot <out folder> <game data folder> [more folders]
// The PNGs show the original art: keep them local (build/ is git-ignored).
#include <SDL.h>
#include <SDL_image.h>
#include <cstdio>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include "engine/platform/Screen.h"
#include "engine/render/TextureCache.h"
#include "game/states/LevelViewer.h"

namespace fs = std::filesystem;
using namespace mvr;

static constexpr int kMaxShotsPerType = 6;

static std::string safe(std::string s) {
    for (char& c : s)
        if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_' || c == '.')) c = '_';
    return s;
}

int main(int argc, char** argv) {
    if (argc < 3) { std::printf("usage: mvr_door_snapshot <out folder> <data folder>...\n"); return 2; }
    const std::string outDir = argv[1];
    std::vector<std::string> dirs(argv + 2, argv + argc);
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("door snapshot", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 416, 240);
    fs::create_directories(outDir);

    LevelViewer v(r, dirs);
    int levels = 0, shots = 0, errors = 0, doors = 0, switches = 0;
    std::map<int, int> perType;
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
        struct Hit { int type; double x, y; };
        std::vector<Hit> hits;
        auto it = raw.find("EventObject");
        if (it == raw.end() || !it->is_array()) continue;
        for (const auto& o : *it) {
            if (!o.is_object()) continue;
            const int type = o.value("Type", 0);
            if (type != 6023 && type != 6020) continue;
            hits.push_back({type, o.value("X", 0.0), o.value("Y", 0.0)});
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
        for (const Hit& h : hits) { if (h.type == 6023) ++doors; else ++switches; }
        std::printf("%s  %zu doors/switches%s\n", label.c_str(), hits.size(), bad ? ("  " + st).c_str() : "");
        // One shot per object type in this level, then pressed P-switch shots.
        std::set<int> done;
        int pressed = 0;
        for (const Hit& h : hits) {
            if (done.count(h.type) || perType[h.type] >= kMaxShotsPerType) continue;
            done.insert(h.type);
            ++perType[h.type];
            v.startPlaytest(static_cast<float>(h.x - 72), static_cast<float>(h.y + 16));
            for (int t = 0; t < 60; ++t) {
                v.tick();
                if (v.takeEvent() != LevelViewer::Event::None) v.continueAfterDeath();
            }
            shoot(safe(label) + "_" + std::to_string(h.type));
            if (h.type == 6020 && pressed < 3) {
                ++pressed;
                v.startPlaytest(static_cast<float>(h.x), static_cast<float>(h.y - 24));  // drop onto it: a stomp presses it
                for (int t = 0; t < 20; ++t) v.tick();
                shoot(safe(label) + "_6020_pressed");
            }
        }
        v.stopPlaytest();
    }
    std::printf("\n%d levels (%d doors, %d P-switches), %d shots, %d with errors\n", levels, doors, switches, shots, errors);
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return errors ? 1 : 0;
}
