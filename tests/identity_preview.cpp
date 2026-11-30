// Renders the player-identity screens to PNG for eyeballing: the icon grid, the name screen with its on-screen keyboard and
// the Classic Adventure save files (one painted avatar, one character face, one empty).
// Run: build/mvr_identity_preview <out folder> <game data folder> [more folders]   (the first folder's Sprite = the UI skin)
#include <SDL.h>
#include <SDL_image.h>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>
#include "engine/render/TextureCache.h"
#include "engine/ui/Kit.h"
#include "engine/ui/UiKit.h"
#include "game/levels/Adventure.h"
#include "game/profile/AvatarPresets.h"
#include "game/states/AdventureScreens.h"
#include "game/states/AvatarScreens.h"
#include "game/states/WorldMapScreen.h"
#include "game/levels/WorldMap.h"

using namespace mvr;
namespace fs = std::filesystem;

int main(int argc, char** argv) {
    if (argc < 3) { std::printf("usage: mvr_identity_preview <out folder> <game data folder>...\n"); return 2; }
    const std::string out = argv[1];
    std::vector<std::string> sprites;
    for (int i = 2; i < argc; ++i) sprites.push_back((fs::path(argv[i]) / "Resources" / "Sprite").string());
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    const int W = 416, H = 240;
    SDL_Window* win = SDL_CreateWindow("identity preview", 0, 0, W, H, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, W, H);
    SDL_SetRenderTarget(r, target);
    fs::create_directories(out);
    int rc = 0;
    {
        TextureCache tex(r);
        tex.setSearchPaths({sprites.front()});
        UiSkin skin = UiSkin::load(tex, sprites.front());
        auto shot = [&](const char* name, const std::function<void()>& draw) {
            SDL_SetRenderDrawColor(r, 92, 148, 252, 255);
            SDL_RenderClear(r);
            skin.dim(r, W, H);
            draw();
            SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, W, H, 32, SDL_PIXELFORMAT_ARGB8888);
            SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
            const std::string path = (fs::path(out) / (std::string(name) + ".png")).string();
            if (IMG_SavePNG(s, path.c_str()) != 0) rc = 1;
            SDL_FreeSurface(s);
            std::printf("%s\n", path.c_str());
        };
        const auto presets = profile::avatarPresets(sprites);
        std::vector<std::pair<std::string, pixelart::Bitmap>> icons;
        for (const auto& p : presets) icons.emplace_back(p.name, p.bitmap);
        std::printf("%zu icons\n", icons.size());
        if (icons.size() < 24) rc = 1;

        AvatarPickScreen pick;
        pick.open(icons, icons.empty() ? pixelart::Bitmap(16, 16) : icons[5].second);
        shot("icon_grid", [&] { pick.draw(r, skin); });
        // C1b: three saved avatars (made from real icons), the second one in use and focused: the Edit / Copy / Delete buttons show.
        if (icons.size() > 14) {
            pick.open(icons, icons[8].second, {icons[3].second, icons[8].second, icons[14].second}, 1);
            shot("icon_grid_slots", [&] { pick.draw(r, skin); });
            pick.key(SDLK_DELETE);
            pick.update(UiInput{});
            shot("icon_grid_delete_ask", [&] { pick.draw(r, skin); });
        }

        NamePromptScreen name;
        name.open("Player", true);
        for (SDL_Keycode k : {SDLK_a, SDLK_n, SDLK_t, SDLK_o, SDLK_n}) name.typeKey(k, k == SDLK_a);
        UiInput right;
        right.right = true;
        for (int i = 0; i < 3; ++i) name.update(right);
        shot("name_prompt", [&] { name.draw(r, skin); });

        // Save files: a painted avatar, a blank one (shows the character face), an empty file.
        StagePackInfo pack;
        pack.name = "Classic";
        for (int w = 1; w <= 8; ++w)
            for (int l = 1; l <= 4; ++l) pack.stages.push_back("Map/Classic/" + std::to_string(w) + "-" + std::to_string(l) + ".map");
        const adventure::Path path = adventure::buildPath(pack);
        const fs::path tmp = fs::temp_directory_path() / "mvr_identity_preview";
        adventure::SaveStore store(tmp.string());
        profile::Profile a;
        a.name = "Anton";
        a.avatarBg = 6;  // sky blue behind the icon
        a.avatar = icons.size() > 20 ? icons[20].second : pixelart::Bitmap(16, 16);
        adventure::Slot s1 = adventure::newSlot(a, path);
        for (int i = 0; i < 9; ++i) adventure::clearCourse(s1, path, i);
        s1.lives = 7; s1.coins = 42; s1.score = 123450; s1.playSeconds = 4321; s1.lastPlayed = 1795555833;
        store.slot(0) = s1;
        profile::Profile b;
        b.name = "Luigi fan";
        adventure::Slot s2 = adventure::newSlot(b, path);
        s2.lastPlayed = 1795400000;
        store.slot(1) = s2;
        AdventureSlotScreen slots;
        slots.setFallbackAvatar(profile::characterFace(sprites, "Mario"));
        slots.open(store, path, 0);
        shot("save_files", [&] { slots.draw(r, skin); });
        UiInput down;
        down.down = true;
        slots.update(down);
        shot("save_files_2", [&] { slots.draw(r, skin); });

        // The world map (snapshot): the Classic map's World 1, Mario on the start node, drawn the way the game draws it.
        worldmap::Map map;
        const std::vector<std::string> ours = {(fs::current_path() / "data" / "ours").string()};
        if (worldmap::load(ours, "classic.json", map)) {
            WorldMapScreen ms;
            ms.loadArt(r, ours);
            ms.loadMario(sprites.front());
            worldmap::Progress prog;
            ms.open(map, prog, {"MARIO", 3, 12, 4200});
            shot("world_map", [&] { ms.draw(r, skin); });
        } else {
            std::printf("no data/ours/WorldMap/classic.json (run from the repo root)\n");
            rc = 1;
        }
    }
    mvr::kit::shutdown();  // the kit's icon fonts must go before the renderer (an access violation at exit otherwise)
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    return rc;
}
