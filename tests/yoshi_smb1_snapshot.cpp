// Yoshi in an SMB1-style stage: Mario riding Yoshi (green, red, blue, yellow) plus a baby Yoshi, drawn by the real renderer.
// Run: build/mvr_yoshi_smb1_snapshot <out png> <game data folder>...   (art is Nintendo's: keep the PNG local)
#include <SDL.h>
#include <SDL_image.h>
#include <cstdio>
#include <string>
#include <vector>
#include "game/objects/Vehicles.h"
#include "game/states/LevelViewer.h"

using namespace mvr;

int main(int argc, char** argv) {
    if (argc < 3) { std::printf("usage: mvr_yoshi_smb1_snapshot <out png> <data folder>...\n"); return 2; }
    std::vector<std::string> dirs(argv + 2, argv + argc);
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("yoshi smb1", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    SDL_Texture* t = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 416, 240);
    LevelViewer v(r, dirs);
    v.newLevel("yoshi smb1");
    auto put = [&](nlohmann::json o) {
        nlohmann::json& list = v.levelData()["Vehicle"];
        if (!list.is_array()) list = nlohmann::json::array();
        list.push_back(std::move(o));
        v.objectsChanged();
    };
    put({{"Type", 8001}, {"Hatched", true}, {"X", 100.0}, {"Y", 208.0}});                       // green, ridden
    put({{"Type", 8005}, {"Hatched", true}, {"X", 190.0}, {"Y", 208.0}});                       // red
    put({{"Type", 8006}, {"Hatched", true}, {"X", 230.0}, {"Y", 208.0}});                       // yellow
    put({{"Type", 8007}, {"Hatched", true}, {"X", 270.0}, {"Y", 208.0}});                       // blue
    put({{"Type", 8001}, {"Hatched", true}, {"X", 320.0}, {"Y", 208.0}, {"IsBaby", true}});     // baby
    v.startPlaytest(100, 150);
    for (int i = 0; i < 90 && v.batch3().yoshiRider < 0; ++i) v.tick();
    std::printf("mounted: %d\n", v.batch3().yoshiRider);
    SDL_SetRenderTarget(r, t);
    v.render(1.0);
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, 416, 240, 32, SDL_PIXELFORMAT_ARGB8888);
    SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
    IMG_SavePNG(s, argv[1]);
    SDL_FreeSurface(s);
    return 0;
}
