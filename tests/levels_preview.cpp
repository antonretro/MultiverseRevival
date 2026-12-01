// Levels hub (D13): renders the kit screen offscreen (tabs, pop-ups, three game styles, three sizes) with real level
// pictures. Run: build/mvr_levels_preview <Resources/Sprite> <out folder> <game data folder> [more folders]
// MyLevels and the offline online list are made under <out>. The output shows original art: keep it out of git.
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>
#include "engine/platform/GamePad.h"
#include "engine/platform/Screen.h"
#include "engine/render/TextureCache.h"
#include "engine/ui/Anim.h"
#include "engine/ui/Kit.h"
#include "engine/ui/UiKit.h"
#include "game/levels/LevelLibrary.h"
#include "game/levels/LevelThumbnails.h"
#include "game/levels/StageService.h"
#include "game/states/LevelViewer.h"
#include "game/states/LevelsHub.h"

using namespace mvr;
namespace fs = std::filesystem;

static UiInput press(bool UiInput::*key) {
    UiInput in;
    in.*key = true;
    return in;
}

int main(int argc, char** argv) {
    if (argc < 4) {
        std::printf("usage: mvr_levels_preview <Resources/Sprite> <out folder> <game data folder> [more]\n");
        return 2;
    }
    const std::string spriteDir = argv[1], out = argv[2];
    const std::vector<std::string> dataDirs(argv + 3, argv + argc);
    fs::create_directories(out);
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("levels preview", 0, 0, 640, 360, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_TARGETTEXTURE);
    if (!r) r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    int rc = 0;
    {
        TextureCache tex(r);
        tex.setSearchPaths({spriteDir});
        UiSkin skin = UiSkin::load(tex, spriteDir);
        // MyLevels: a few real levels copied from different styles.
        const fs::path my = fs::path(out) / "MyLevels", mock = fs::path(out) / "online_mock";
        fs::remove_all(my);
        fs::create_directories(my);
        {
            std::vector<LevelInfo> game = scanGameLevels(dataDirs);
            for (LevelInfo& lv : game) loadMeta(lv);
            std::vector<std::string> seen;
            int copied = 0;
            for (const LevelInfo& lv : game) {
                if (lv.broken || lv.style.empty() || std::find(seen.begin(), seen.end(), lv.style) != seen.end()) continue;
                seen.push_back(lv.style);
                copyToMyLevels(lv.path, my.string());
                if (++copied >= 7) break;
            }
        }
        MockStageService::seed(mock.string());
        LevelViewer viewer(r, dataDirs);
        LevelThumbnails thumbs(r, (my / ".thumbs").string());
        const char* styles[] = {"SMB", "SMW", "NSMB"};
        const struct { int w, h; const char* tag; } sizes[] = {{1280, 720, "720p"}, {1920, 1080, "1080p"}, {400, 240, "3ds"}, {540, 960, "phone"}};
        for (const auto& sz : sizes) {
            for (const char* style : styles) {
                if ((std::string(sz.tag) == "3ds" || std::string(sz.tag) == "phone") && std::string(style) != "SMW") continue;
                screenLayout() = ScreenLayout{};
                screenLayout().update(sz.w, sz.h);
                kit::setStyle(style);
                SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, sz.w, sz.h);
                LevelsHub hub(my.string(), dataDirs, std::make_shared<MockStageService>(mock.string()));
                hub.setThumbnails(&thumbs);
                hub.open();
                auto frame = [&](int n) {
                    for (int i = 0; i < n; ++i) {
                        anim::tick(1.0f / 60);
                        hub.update(UiInput{});
                        thumbs.work(viewer, 2);
                        SDL_SetRenderTarget(r, target);
                        SDL_RenderSetViewport(r, nullptr);
                        SDL_RenderSetScale(r, 1, 1);
                        SDL_RenderSetClipRect(r, nullptr);
                        SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
                        SDL_RenderClear(r);
                        hub.draw(r, skin);
                    }
                };
                auto save = [&](const std::string& name) {
                    SDL_Surface* surf = SDL_CreateRGBSurfaceWithFormat(0, sz.w, sz.h, 32, SDL_PIXELFORMAT_ARGB8888);
                    SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, surf->pixels, surf->pitch);
                    const std::string path = out + "/" + name + "-" + style + "-" + sz.tag + ".png";
                    if (IMG_SavePNG(surf, path.c_str()) != 0) rc = 1;
                    else std::printf("%s\n", path.c_str());
                    SDL_FreeSurface(surf);
                };
                hub.loadMetaNow();
                frame(80);
                hub.update(press(&UiInput::down));
                frame(60);
                save("mine");
                hub.update(press(&UiInput::confirm));  // actions pop-up
                frame(50);
                save("mine-actions");
                hub.runAction("Back");
                hub.setTab(LevelsHub::Tab::Game);
                hub.loadMetaNow(40);
                frame(100);
                save("game");
                hub.padButton(PadButton::Y);  // filters
                frame(40);
                save("game-filter");
                hub.runAction("Back");
                hub.setTab(LevelsHub::Tab::Online);
                frame(80);
                save("online");
                hub.update(press(&UiInput::confirm));  // detail
                frame(50);
                save("online-detail");
                hub.runAction("Back to stage list");
                hub.setTab(LevelsHub::Tab::Mine);
                hub.padButton(PadButton::X);  // search keyboard
                frame(40);
                save("search");
                SDL_SetRenderTarget(r, nullptr);
                SDL_DestroyTexture(target);
            }
        }
    }
    return rc;
}
