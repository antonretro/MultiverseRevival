// Stage Pack / Challenge / Planet / Summary / Revival Workshop screens (D13, group C) over a real stage of each style,
// drawn offscreen at 1280x720, 1920x1080 and the 3DS's 400x240.
// Run: build/mvr_playmode_preview <Resources/Sprite> <out folder> <game data folder> [more folders]
// The output shows original art: keep it out of git.
#include <SDL.h>
#include <SDL_image.h>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>
#include "engine/platform/Screen.h"
#include "engine/render/TextureCache.h"
#include "engine/ui/Anim.h"
#include "engine/ui/Kit.h"
#include "engine/ui/UiKit.h"
#include "game/states/LevelViewer.h"
#include "game/states/PlayModeScreens.h"
#include "game/states/RoadmapHub.h"

using namespace mvr;

int main(int argc, char** argv) {
    if (argc < 4) {
        std::printf("usage: mvr_playmode_preview <Resources/Sprite> <out folder> <game data folder> [more]\n");
        return 2;
    }
    const std::string spriteDir = argv[1], out = argv[2];
    const std::vector<std::string> dataDirs(argv + 3, argv + argc);
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("playmode preview", 0, 0, 640, 360, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_TARGETTEXTURE);
    if (!r) r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    int rc = 0;
    {
        TextureCache tex(r);
        tex.setSearchPaths({spriteDir});
        UiSkin skin = UiSkin::load(tex, spriteDir);
        LevelViewer viewer(r, dataDirs);
        RoadmapHub hub(viewer, dataDirs);
        std::vector<StagePackInfo> packs = scanStagePacks(dataDirs, "");
        if (packs.size() > 14) packs.resize(14);
        ChallengeRecords records;
        records.submit(ChallengeDifficulty::Easy, ChallengeLifeMode::Lives, 7, "2026-11-02");
        records.submit(ChallengeDifficulty::Normal, ChallengeLifeMode::Lives, 4, "2026-11-21");
        records.submit(ChallengeDifficulty::Hard, ChallengeLifeMode::Lives, 2, "2026-11-25");
        const char* styles[] = {"SMB", "SMW", "NSMB"};
        const struct {
            int w, h;
            const char* tag;
        } sizes[] = {{1280, 720, "720p"}, {1920, 1080, "1080p"}, {400, 240, "3ds"}, {320, 240, "3ds-bottom"}};  // + the 3DS bottom screen (review)
        for (const char* style : styles) {
            size_t level = viewer.levelCount();
            for (size_t i = 0; i < viewer.levelCount() && i < 600; ++i) {
                viewer.openLevel(i);
                if (viewer.styleName() == style) { level = i; break; }
            }
            if (level == viewer.levelCount()) { std::printf("no %s level\n", style); rc = 1; continue; }
            viewer.newGame();
            viewer.setPlaying(false);
            viewer.setPlaceholderDrawer([](const PlacedObject&, int, int) { return true; });
            kit::setStyle(style);
            for (const auto& sz : sizes) {
                screenLayout() = ScreenLayout{};
                screenLayout().update(sz.w, sz.h);
                const ScreenLayout& s = screenLayout();
                SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, sz.w, sz.h);
                SDL_Texture* world = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, s.worldW, s.worldH);
                SDL_SetTextureScaleMode(world, SDL_ScaleModeNearest);
                viewer.setCamera(96, viewer.cameraY());
                auto frame = [&](const std::function<void()>& draw) {
                    anim::tick(1.0f / 60);
                    SDL_SetRenderTarget(r, world);
                    SDL_RenderSetViewport(r, nullptr);
                    SDL_RenderSetScale(r, 1, 1);
                    viewer.render(1.0);
                    SDL_SetRenderTarget(r, target);
                    SDL_RenderSetScale(r, 1, 1);
                    SDL_RenderSetViewport(r, nullptr);
                    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
                    SDL_RenderClear(r);
                    const SDL_Rect dst{s.worldX, s.worldY, s.screenW, s.screenH};
                    SDL_RenderCopy(r, world, nullptr, &dst);
                    draw();
                };
                auto save = [&](const std::string& name) {
                    SDL_Surface* surf = SDL_CreateRGBSurfaceWithFormat(0, sz.w, sz.h, 32, SDL_PIXELFORMAT_ARGB8888);
                    SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, surf->pixels, surf->pitch);
                    const std::string path = out + "/" + name + "-" + style + "-" + sz.tag + ".png";
                    if (IMG_SavePNG(surf, path.c_str()) != 0) rc = 1;
                    else std::printf("%s\n", path.c_str());
                    SDL_FreeSurface(surf);
                };
                auto settle = [&](int n, const std::function<void()>& draw) { for (int i = 0; i < n; ++i) frame(draw); };

                StagePackScreen ps;
                ps.open(packs, packs.size() > 2 ? 2 : 0);
                kit::setArea(kit::Area::StagePack);  // the area colour (design pass)
                settle(40, [&] { ps.draw(r, skin); });
                save("stagepack");

                ChallengeScreen cs;
                cs.open(&records);
                kit::setArea(kit::Area::Challenge);
                settle(40, [&] { cs.draw(r, skin); });
                save("challenge");
                if (std::string(style) == "SMB") {
                    cs.setChoice(ChallengeDifficulty::Hell, ChallengeLifeMode::OneLife);
                    UiInput up;
                    up.up = true;
                    cs.update(up);
                    settle(40, [&] { cs.draw(r, skin); });
                    save("challenge-hell");
                }

                ChallengeRun run;
                run.start({"1-1", "1-2", "1-3"}, ChallengeDifficulty::Normal, ChallengeLifeMode::Lives, 1);
                ChallengePlanetScreen pl;
                run.cleared();
                pl.open(run, true);
                settle(40, [&] { pl.draw(r, skin); });
                save("planet");
                UiInput down;
                down.down = true;
                pl.update(down);
                pl.update(down);
                UiInput ok;
                ok.confirm = true;
                pl.update(ok);  // Quit asks first
                settle(40, [&] { pl.draw(r, skin); });
                save("planet-warning");

                RunSummaryScreen sum;
                sum.open("STAGE PACK CLEAR!", {"Classic SuperMarioBros. StagePack", "Score 12345", "Coins 42   Lives 3"});
                for (int i = 0; i < 40; ++i) sum.update({});
                settle(40, [&] { sum.draw(r, skin); });
                save("summary");

                if (std::string(style) != "NSMB" || sz.h == 720) {
                    hub.open();
                    const char* names[] = {"worlds", "tracks", "gallery", "characters"};
                    hub.key(SDLK_1);
                    hub.key(SDLK_e);
                    for (int k = 0; k < 6; ++k) hub.key(SDLK_a);
                    hub.key(SDLK_e);
                    for (int t = 0; t < 4; ++t) {
                        hub.key(SDLK_1 + t);
                        if (t == 1) { hub.key(SDLK_RETURN); hub.key(SDLK_RIGHT); hub.key(SDLK_RIGHT); hub.key(SDLK_RETURN); hub.key(SDLK_DOWN); hub.key(SDLK_RETURN); }
                        settle(40, [&] { hub.draw(r, skin); });
                        save(std::string("workshop-") + names[t]);
                    }
                    hub.key(SDLK_ESCAPE);
                }
                SDL_SetRenderTarget(r, nullptr);
                SDL_DestroyTexture(world);
                SDL_DestroyTexture(target);
            }
        }
        hub.shutdown();
    }
    kit::shutdown();
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return rc;
}
