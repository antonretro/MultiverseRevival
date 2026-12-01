// D13 group A preview: renders the redesigned Credits, Stage select, Confirm, Controls, Update, Server and What's new screens
// offscreen at 720p / 1080p / 400x240 in three styles, for checking them against the design system. Time is stepped by hand
// (60 fps), so frames are repeatable.
// Run: build/mvr_d13a_preview <Resources/Sprite> <out folder> <data/ours folder> [game data folders...]`n// With game data folders the Stage select shots show those real levels with their pictures (cached in <out>/.thumbs).
// The output shows the game's own UI only over a stand-in backdrop; keep it out of git anyway.
#include <cstdlib>
#include "game/editor/EditorLook.h"
#include <SDL.h>
#include <SDL_image.h>
#include <cstdio>
#include <functional>
#include <string>
#include "engine/platform/Screen.h"
#include "engine/render/TextureCache.h"
#include "engine/ui/Anim.h"
#include "engine/ui/Kit.h"
#include "engine/ui/UiKit.h"
#include <memory>
#include "game/levels/LevelThumbnails.h"
#include "game/states/AdventureScreens.h"
#include "game/states/LevelViewer.h"
#include "game/states/MenuScreens.h"
#include "game/states/ServerScreen.h"
#include "game/states/UpdateScreen.h"
#include "game/ui/Changelog.h"

using namespace mvr;

int main(int argc, char** argv) {
    if (argc < 4) {
        std::printf("usage: mvr_d13a_preview <Resources/Sprite> <out folder> <data/ours>\n");
        return 2;
    }
    const std::string spriteDir = argv[1], out = argv[2], oursDir = argv[3];
    const std::vector<std::string> dataDirs(argv + 4, argv + argc);
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("d13a preview", 0, 0, 640, 360, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_TARGETTEXTURE);
    if (!r) r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    int rc = 0;
    {
        TextureCache tex(r);
        tex.setSearchPaths({spriteDir});
        UiSkin skin = UiSkin::load(tex, spriteDir);
        const std::vector<changelog::Entry> changes = changelog::load({oursDir});
        std::unique_ptr<LevelThumbnails> thumbs;
        std::unique_ptr<LevelViewer> viewer;
        if (!dataDirs.empty()) {
            thumbs = std::make_unique<LevelThumbnails>(r, out + "/.thumbs");
            viewer = std::make_unique<LevelViewer>(r, dataDirs);
        }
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
                if (sz.w != 1280 && std::string(st.style) != "SMB") continue;
                kit::setStyle(st.style);
                kit::setArea(kit::Area::Options);  // the area colour (design pass)
                if (const char* th = std::getenv("MVR_UI_THEME")) edlook::applyToKit(std::atoi(th));  // UI theme shots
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
                    kit::fill(r, {0, c.h - 28, c.w, 4}, kit::argb(0x59C25B));
                    kit::end(r);
                };
                auto save = [&](const std::string& name) {
                    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, sz.w, sz.h, 32, SDL_PIXELFORMAT_ARGB8888);
                    SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
                    const std::string path = out + "/d13a-" + name + "-" + st.style + "-" + sz.tag + ".png";
                    if (IMG_SavePNG(s, path.c_str()) != 0) rc = 1;
                    std::printf("%s\n", path.c_str());
                    SDL_FreeSurface(s);
                };
                // Runs `n` frames: update with `in` on the first, draw each.
                auto run = [&](auto& screen, const UiInput& in, int n) {
                    for (int i = 0; i < n; ++i) {
                        anim::tick(1.0f / 60);
                        screen.update(i == 0 ? in : UiInput{});
                        backdrop();
                        screen.draw(r, skin);
                    }
                };
                UiInput down, up, left, right, confirm;
                down.down = up.up = left.left = right.right = confirm.confirm = true;

                {  // Stage select: the top, then scrolled to a level in the middle (real levels + pictures when game data is given)
                    StageSelectScreen s;
                    std::vector<std::string> levels, paths;
                    if (viewer) {
                        for (size_t i = 0; i < viewer->levelCount(); ++i) {
                            levels.push_back(std::to_string(i + 1) + ". " + viewer->levelLabel(i));
                            paths.push_back(viewer->levelPath(i));
                        }
                    } else {
                        const char* names[] = {"SMB/1-1", "SMB/1-2", "SMW/Donut Plains 1", "NSMBU/Acorn Plains", "SMB3/Desert Hill", "Custom/My first stage"};
                        for (int i = 0; i < 640; ++i) levels.push_back(std::to_string(i + 1) + ". " + names[i % 6]);
                    }
                    s.open(levels, 0);
                    if (viewer) s.setSource(paths, thumbs.get());
                    auto pump = [&](int frames) {
                        for (int i = 0; i < frames; ++i) {
                            if (thumbs && thumbs->busy()) {
                                thumbs->work(*viewer, 1);
                                SDL_SetRenderTarget(r, target);
                            }
                            run(s, {}, 1);
                        }
                    };
                    pump(viewer ? 300 : 40);
                    save("stageselect");
                    for (int i = 0; i < 20; ++i) run(s, down, 1);
                    pump(viewer ? 300 : 30);
                    save("stageselect-scrolled");
                }                {  // Confirm: the safe No, then Yes
                    ConfirmDialog c;
                    c.open("ARE YOU SURE TO RESTART ?!?");
                    run(c, {}, 40);
                    save("confirm");
                    run(c, right, 30);
                    save("confirm-yes");
                    ConfirmDialog c2;
                    c2.open("Delete this save file? This cannot be undone and everything on it is lost for good.", "Keep it", "Delete");
                    run(c2, {}, 40);
                    save("confirm-long");
                }
                {  // Controls: keyboard, gamepad, waiting for a key
                    ControlsScreen c;
                    c.open();
                    run(c, {}, 40);
                    save("controls-keyboard");
                    for (int i = 0; i < 4; ++i) run(c, down, 1);
                    run(c, confirm, 30);
                    save("controls-waiting");
                    c.capture(SDLK_ESCAPE);
                    run(c, right, 40);
                    save("controls-gamepad");
                }
                {  // Credits: the top, and part-way down
                    CreditsScreen c;
                    c.open();
                    run(c, {}, 40);
                    save("credits");
                    for (int i = 0; i < 6; ++i) run(c, down, 1);
                    run(c, {}, 40);
                    save("credits-scrolled");
                    for (int i = 0; i < 60; ++i) run(c, down, 1);
                    run(c, {}, 60);
                    save("credits-end");
                }
                {  // Update available
                    UpdateScreen u;
                    update::Info info;
                    info.version = "1.0 Beta 5";
                    info.title = "The kit menus";
                    info.date = "2026-12-01";
                    info.changes = {"Every menu is redesigned with the new UI kit: same components, same look everywhere.",
                                    "Credits scroll smoothly and list everyone.",
                                    "Stage select scrolls with the wheel and a draggable bar.",
                                    "Controls shows each binding as a key cap.",
                                    "Server and Update screens are rebuilt.",
                                    "A lot of small fixes."};
                    u.open(info, "https://github.com/AntonRetro/MultiverseRevival/releases", true);
                    run(u, {}, 40);
                    save("update");
                    UpdateScreen u2;
                    u2.open(info, "https://github.com/AntonRetro/MultiverseRevival/releases/latest", false);
                    run(u2, {}, 40);
                    save("update-nobrowser");
                }
                {  // Server: list, then typing an address
                    ServerScreen s;
                    s.open({{"Official", "https://levels.antonretro.com"}, {"Community", "https://community.example.com"}, {"Home", "http://192.168.1.5:8080"}},
                           "https://levels.antonretro.com");
                    s.setStatus("OK: the server answered in 42 ms.");
                    run(s, {}, 40);
                    save("server");
                    s.setCurrent("http://192.168.1.5:8080");
                    s.setStatus("Could not reach the server: connection refused.");
                    run(s, down, 30);
                    save("server-error");
                    for (int i = 0; i < 8 && s.menu().focus() != 3; ++i) run(s, down, 1);
                    run(s, confirm, 1);
                    s.typeText("levels.example.com/mvr");
                    run(s, {}, 40);
                    save("server-typing");
                }
                {  // What's new: welcome and the history
                    ChangelogScreen c;
                    c.open(ChangelogScreen::Mode::Welcome, "1.0 Beta 5", changes);
                    run(c, {}, 60);
                    save("changelog-welcome");
                    c.open(ChangelogScreen::Mode::History, "1.0 Beta 5", changes);
                    run(c, {}, 40);
                    save("changelog");
                    for (int i = 0; i < 6; ++i) run(c, down, 1);
                    run(c, {}, 40);
                    save("changelog-scrolled");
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
