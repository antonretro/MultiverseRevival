// Renders the D13 group-D screens (Classic Adventure save files, Select World, What's new / Welcome, tip pop-up, the adventure
// world map with its HUD / level card / menu) offscreen at 720p / 1080p / 400x240 in three styles (SMB, SMW, NSMBU accents).
// Time is stepped by hand (60 fps), so frames are repeatable. The backdrop is a stand-in stage (the real game shows through in play).
// Run: build/mvr_d13_menus_d_preview <game data folder (has Resources/Sprite)> <out folder> [more data/ours folders for the map art]
// The sprites are the game's original art: keep the output out of git.
#include <SDL.h>
#include <SDL_image.h>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>
#include "engine/platform/Screen.h"
#include "engine/render/TextureCache.h"
#include "engine/ui/Anim.h"
#include "engine/ui/Kit.h"
#include "engine/ui/UiKit.h"
#include "game/levels/Adventure.h"
#include "game/levels/WorldMap.h"
#include "game/profile/AvatarPresets.h"
#include "game/states/AdventureScreens.h"
#include "game/states/WorldMapScreen.h"
#include "game/ui/Changelog.h"

using namespace mvr;
namespace fs = std::filesystem;

int main(int argc, char** argv) {
    if (argc < 3) {
        std::printf("usage: mvr_d13_menus_d_preview <game data folder> <out folder> [data/ours folders]\n");
        return 2;
    }
    const std::string dataDir = argv[1], out = argv[2];
    const std::string spriteDir = (fs::path(dataDir) / "Resources" / "Sprite").string();
    std::vector<std::string> ours;
    for (int i = 3; i < argc; ++i) ours.push_back(argv[i]);
    ours.push_back((fs::current_path() / "data" / "ours").string());
    fs::create_directories(out);
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("d13 group d preview", 0, 0, 640, 360, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_TARGETTEXTURE);
    if (!r) r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    int rc = 0;
    {
        TextureCache tex(r);
        tex.setSearchPaths({spriteDir});
        UiSkin skin = UiSkin::load(tex, spriteDir);

        // Adventure data: the Classic pack's 8 worlds of 4 courses, three save files.
        StagePackInfo pack;
        pack.name = "Classic";
        for (int w = 1; w <= 8; ++w)
            for (int l = 1; l <= 4; ++l) pack.stages.push_back("Map/Classic/" + std::to_string(w) + "-" + std::to_string(l) + ".map");
        const adventure::Path path = adventure::buildPath(pack);
        const fs::path tmp = fs::temp_directory_path() / "mvr_d13d_preview";
        fs::remove_all(tmp);
        adventure::SaveStore store(tmp.string());
        const auto presets = profile::avatarPresets({spriteDir});
        profile::Profile a;
        a.name = "AntonRetro";
        a.avatarBg = 6;
        a.avatar = presets.size() > 20 ? presets[20].bitmap : pixelart::Bitmap(16, 16);
        adventure::Slot s1 = adventure::newSlot(a, path);
        for (int i = 0; i < 9; ++i) adventure::clearCourse(s1, path, i);
        s1.lives = 7; s1.coins = 42; s1.score = 123450; s1.playSeconds = 4321; s1.lastPlayed = 1795555833;
        store.slot(0) = s1;
        profile::Profile b;
        b.name = "Luigi fan";
        adventure::Slot s2 = adventure::newSlot(b, path);
        for (int i = 0; i < 31; ++i) adventure::clearCourse(s2, path, i);
        s2.finished = true; s2.lives = 99; s2.coins = 80; s2.score = 4200000; s2.playSeconds = 36000; s2.lastPlayed = 1795400000;
        store.slot(1) = s2;
        const pixelart::Bitmap face = profile::characterFace({spriteDir}, "Mario");

        std::vector<changelog::Entry> changes;
        for (const std::string& d : ours) {
            changes = changelog::load({d});
            if (!changes.empty()) break;
        }
        worldmap::Map map;
        // MVR_MAP_ID=smbdx: a data-driven map from the game data folder (argv[1]) instead of our classic.json.
        const char* mapId = std::getenv("MVR_MAP_ID");
        const bool haveMap = mapId ? worldmap::loadById({dataDir}, mapId, map) : worldmap::load(ours, "classic.json", map);
        if (!haveMap) std::printf("no classic.json found in the given folders\n");

        const struct {
            const char* style;
            uint32_t sky0, sky1, ground;
        } styles[] = {{"SMB", 0x5C94FC, 0x9CC4FF, 0xB86F32}, {"SMW", 0x6CB4FF, 0xA9D6FF, 0x9C6A3A}, {"NSMBU", 0x3C9CF0, 0x9EE0FF, 0xC47E3C}};
        const struct {
            int w, h;
            const char* tag;
        } sizes[] = {{1280, 720, "720p"}, {1920, 1080, "1080p"}, {400, 240, "3ds"}};
        for (const auto& st : styles)
            for (const auto& sz : sizes) {
                kit::setStyle(st.style);
                anim::setReduceMotion(false);
                screenLayout() = ScreenLayout{};
                screenLayout().update(sz.w, sz.h);
                SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, sz.w, sz.h);
                SDL_SetRenderTarget(r, target);
                auto backdrop = [&] {
                    kit::begin(r);
                    const kit::Canvas& c = kit::canvas();
                    kit::roundGradient(r, {0, 0, c.w, c.h}, 0, kit::argb(st.sky0), kit::argb(st.sky1));
                    kit::roundFill(r, {c.w * 0.12f, c.h * 0.16f, 40, 16}, 8, kit::argb(0xFFFFFF));
                    kit::roundFill(r, {c.w * 0.70f, c.h * 0.12f, 52, 18}, 9, kit::argb(0xFFFFFF));
                    kit::circle(r, c.w * 0.14f, c.h - 28, 80, kit::argb(0x3E9A4A));
                    kit::circle(r, c.w * 0.84f, c.h - 28, 95, kit::argb(0x3E9A4A));
                    kit::fill(r, {0, c.h - 28, c.w, 28}, kit::argb(st.ground));
                    kit::end(r);
                };
                auto save = [&](const std::string& name) {
                    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, sz.w, sz.h, 32, SDL_PIXELFORMAT_ARGB8888);
                    SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
                    const std::string p = out + "/d13d-" + name + "-" + st.style + "-" + sz.tag + ".png";
                    if (IMG_SavePNG(s, p.c_str()) != 0) rc = 1;
                    std::printf("%s\n", p.c_str());
                    SDL_FreeSurface(s);
                };
                // `n` frames of a screen at 60 fps; `act(i)` runs before each frame.
                auto run = [&](int n, auto&& drawScreen, auto&& act) {
                    for (int i = 0; i < n; ++i) {
                        anim::tick(1.0f / 60);
                        act(i);
                        backdrop();
                        drawScreen();
                    }
                };
                const UiInput none;
                UiInput down, right, up;
                down.down = true;
                right.right = true;
                up.up = true;

                {  // save files: file 1 selected (painted icon), file 2 (all clear), file 3 (empty)
                    AdventureSlotScreen slots;
                    slots.setFallbackAvatar(face);
                    slots.open(store, path, 0);
                    run(60, [&] { slots.draw(r, skin); }, [&](int) { slots.update(none); });
                    save("saves-1");
                    run(40, [&] { slots.draw(r, skin); }, [&](int i) { slots.update(i == 0 ? down : none); });
                    save("saves-2");
                    run(40, [&] { slots.draw(r, skin); }, [&](int i) { slots.update(i == 0 ? down : none); });
                    save("saves-3-empty");
                    run(40, [&] { slots.draw(r, skin); }, [&](int i) { slots.update(i == 0 ? up : none); if (i == 20) slots.update(right); });
                    save("saves-2-worlds");
                }
                {  // world select: the slot with 9 courses cleared (world 3 open), a locked world focused
                    WorldSelectScreen worlds;
                    worlds.open(store.slot(0), path);
                    run(60, [&] { worlds.draw(r, skin); }, [&](int) { worlds.update(none); });
                    save("worlds");
                    run(40, [&] { worlds.draw(r, skin); }, [&](int i) { if (i == 0 || i == 10) worlds.update(down); else worlds.update(none); });
                    save("worlds-locked");
                }
                if (!changes.empty()) {
                    ChangelogScreen cl;
                    cl.open(ChangelogScreen::Mode::Welcome, "1.0 Beta 4", changelog::since(changes, "", "1.0 Beta 4"));
                    run(60, [&] { cl.draw(r, skin); }, [&](int) { cl.update(none); });
                    save("changelog-welcome");
                    cl.open(ChangelogScreen::Mode::History, "1.0 Beta 4", changes);
                    run(60, [&] { cl.draw(r, skin); }, [&](int) { cl.update(none); });
                    save("changelog-history");
                    run(60, [&] { cl.draw(r, skin); }, [&](int i) { if (i % 6 == 0) cl.update(down); else cl.update(none); });
                    save("changelog-history-scrolled");
                }
                {  // the tutorial tip over the game
                    run(30, [&] {
                        drawTipBox(r, skin, "Jump", "Press the jump key to hop over the Goomba. Hold it longer to jump higher.", "Tutorial 2/9", 34);
                    }, [](int) {});
                    save("tipbox");
                }
                if (haveMap) {
                    WorldMapScreen ms;
                    ms.loadArt(r, ours);
                    ms.loadMario(spriteDir);
                    ms.setPreview([](const std::string& stem) { return "Classic " + stem + "  by neoarc"; });
                    worldmap::Progress prog;
                    ms.open(map, prog, {"MARIO", 3, 12, 4200});
                    ms.setHud({"MARIO", 3, 12, 4200});
                    auto drawMap = [&] {
                        ms.drawSea(r, screenLayout().uiW, screenLayout().uiH, screenLayout().menuX, screenLayout().menuY);
                        ms.draw(r, skin);
                    };
                    run(60, drawMap, [&](int) { ms.update(none); });
                    save("map");
                    UiInput esc;
                    esc.cancel = true;
                    run(40, drawMap, [&](int i) { ms.update(i == 0 ? esc : none); });
                    save("map-menu");
                }
                SDL_SetRenderTarget(r, nullptr);
                SDL_DestroyTexture(target);
            }
    }
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return rc;
}
