// Options over the real game (D1 LIVE PREVIEW fix): renders the Options screen offscreen over a real stage of each style,
// with the LIVE PREVIEW box drawn by the game's own drawOptionsPreview from that stage, at 1280x720, 1920x1080 and the
// 3DS's 400x240. Rows shown: UI size, Pixel grid (both settings), Window size, Character, Controls.
// Run: build/mvr_options_preview <Resources/Sprite> <out folder> <game data folder> [more folders]
// The output shows original art: keep it out of git.
#include <cstdlib>
#include "game/editor/EditorLook.h"
#include <SDL.h>
#include <SDL_image.h>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>
#include "engine/platform/Screen.h"
#include "engine/platform/Teardown.h"
#include "engine/render/TextureCache.h"
#include "engine/ui/Anim.h"
#include "engine/ui/Kit.h"
#include "engine/ui/UiKit.h"
#include "game/states/LevelViewer.h"
#include "game/states/MenuScreens.h"
#include "game/ui/OptionsPreview.h"

using namespace mvr;

int main(int argc, char** argv) {
    if (argc < 4) {
        std::printf("usage: mvr_options_preview <Resources/Sprite> <out folder> <game data folder> [more]\n");
        return 2;
    }
    const std::string spriteDir = argv[1], out = argv[2];
    const std::vector<std::string> dataDirs(argv + 3, argv + argc);
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("options preview", 0, 0, 640, 360, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_TARGETTEXTURE);
    if (!r) r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    int rc = 0;
    {
        TextureCache tex(r);
        tex.setSearchPaths({spriteDir});
        UiSkin skin = UiSkin::load(tex, spriteDir);
        LevelViewer viewer(r, dataDirs);
        const char* styles[] = {"SMB", "SMW", "NSMB"};
        const struct {
            int w, h;
            const char* tag;
        } sizes[] = {{1280, 720, "720p"}, {1920, 1080, "1080p"}, {400, 240, "3ds"}};
        for (const char* style : styles) {
            size_t level = viewer.levelCount();
            for (size_t i = 0; i < viewer.levelCount() && i < 600; ++i) {
                viewer.openLevel(i);
                if (viewer.styleName() == style) { level = i; break; }
            }
            if (level == viewer.levelCount()) { std::printf("no %s level\n", style); rc = 1; continue; }
            viewer.newGame();
            viewer.setPlaying(false);  // the title's attract: a peaceful camera, no auto-walk
            viewer.setPlaceholderDrawer([](const PlacedObject&, int, int) { return true; });
            kit::setStyle(style);
            kit::setArea(kit::Area::Options);  // the area colour (design pass)
            if (const char* th = std::getenv("MVR_UI_THEME")) edlook::applyToKit(std::atoi(th));  // UI theme shots
            {  // New 3DS (D17): the top screen (400x240) shows the real game + HUD + the row card; the bottom (320x240) the panel.
                screenLayout() = ScreenLayout{};
                screenLayout().update(400, 240);
                const ScreenLayout& s = screenLayout();
                SDL_Texture* top = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 400, 240);
                SDL_Texture* bottom = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 320, 240);
                SDL_Texture* world = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, s.worldW, s.worldH);
                viewer.setCamera(96, viewer.cameraY());
                OptionsScreen o;
                o.setBottomScreen(320, 240);
                o.open();
                o.setTab(OptionsScreen::kTabVideo);
                for (int i = 0; i < 2; ++i) o.update(UiInput{false, true});  // UI size
                for (int f = 0; f < 50; ++f) {
                    anim::tick(1.0f / 60);
                    SDL_SetRenderTarget(r, world);
                    SDL_RenderSetViewport(r, nullptr);
                    SDL_RenderSetScale(r, 1, 1);
                    viewer.render(1.0);
                    SDL_SetRenderTarget(r, top);
                    SDL_RenderSetViewport(r, nullptr);
                    SDL_RenderSetScale(r, 1, 1);
                    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
                    SDL_RenderClear(r);
                    const SDL_Rect dst{s.worldX, s.worldY, s.screenW, s.screenH};
                    SDL_RenderCopy(r, world, nullptr, &dst);
                    viewer.renderHudPreview(400);
                    o.drawTopInfo(r, skin);
                    SDL_SetRenderTarget(r, bottom);
                    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
                    SDL_RenderClear(r);
                    o.draw(r, skin);
                }
                // Stack them like the console: top 400 wide, bottom 320 centred under it.
                SDL_Surface* both = SDL_CreateRGBSurfaceWithFormat(0, 400, 480, 32, SDL_PIXELFORMAT_ARGB8888);
                SDL_FillRect(both, nullptr, 0xFF000000);
                SDL_Surface* part = SDL_CreateRGBSurfaceWithFormat(0, 400, 240, 32, SDL_PIXELFORMAT_ARGB8888);
                SDL_SetRenderTarget(r, top);
                SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, part->pixels, part->pitch);
                SDL_Rect at{0, 0, 400, 240};
                SDL_BlitSurface(part, nullptr, both, &at);
                SDL_SetRenderTarget(r, bottom);
                const SDL_Rect bsrc{0, 0, 320, 240};
                SDL_RenderReadPixels(r, &bsrc, SDL_PIXELFORMAT_ARGB8888, part->pixels, part->pitch);
                SDL_Rect bpart{0, 0, 320, 240}, bat{40, 240, 320, 240};
                SDL_BlitSurface(part, &bpart, both, &bat);
                const std::string path = out + "/3ds-dual-" + style + ".png";
                if (IMG_SavePNG(both, path.c_str()) != 0) rc = 1;
                else std::printf("%s\n", path.c_str());
                SDL_FreeSurface(part);
                SDL_FreeSurface(both);
                SDL_SetRenderTarget(r, nullptr);
                SDL_DestroyTexture(world);
                SDL_DestroyTexture(top);
                SDL_DestroyTexture(bottom);
            }
            for (const auto& sz : sizes) {
                for (bool pixelGrid : {true, false}) {
                    screenLayout() = ScreenLayout{};
                    screenLayout().pixelPerfect = pixelGrid;
                    screenLayout().update(sz.w, sz.h);
                    const ScreenLayout& s = screenLayout();
                    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, sz.w, sz.h);
                    // The world pass as the game does it: pixel grid = the view's game pixels; smooth = screen pixels.
                    const int ww = pixelGrid ? s.worldW : s.screenW, wh = pixelGrid ? s.worldH : s.screenH;
                    SDL_Texture* world = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, ww, wh);
                    SDL_SetTextureScaleMode(world, SDL_ScaleModeNearest);
                    viewer.setCamera(96, viewer.cameraY());
                    auto frame = [&](OptionsScreen& o) {
                        anim::tick(1.0f / 60);
                        SDL_SetRenderTarget(r, world);
                        SDL_RenderSetViewport(r, nullptr);
                        SDL_RenderSetScale(r, static_cast<float>(ww) / s.worldW, static_cast<float>(wh) / s.worldH);
                        viewer.render(1.0);
                        SDL_SetRenderTarget(r, target);
                        SDL_RenderSetScale(r, 1, 1);
                        SDL_RenderSetViewport(r, nullptr);
                        const SDL_Rect dst{s.worldX, s.worldY, s.screenW, s.screenH};
                        SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
                        SDL_RenderClear(r);
                        SDL_RenderCopy(r, world, nullptr, &dst);  // the live game behind the window
                        o.draw(r, skin);
                    };
                    auto save = [&](const std::string& name) {
                        SDL_Surface* surf = SDL_CreateRGBSurfaceWithFormat(0, sz.w, sz.h, 32, SDL_PIXELFORMAT_ARGB8888);
                        SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, surf->pixels, surf->pitch);
                        const std::string path = out + "/" + name + "-" + style + "-" + sz.tag + ".png";
                        if (IMG_SavePNG(surf, path.c_str()) != 0) rc = 1;
                        else std::printf("%s\n", path.c_str());
                        SDL_FreeSurface(surf);
                    };
                    OptionsScreen o;
                    o.config.pixelPerfect = pixelGrid;
                    o.setPreviewDrawer([&](SDL_Renderer* rr, const SDL_Rect& box, int item) { drawOptionsPreview(rr, world, viewer, box, item); });
                    o.open();
                    auto settle = [&](int n) { for (int i = 0; i < n; ++i) frame(o); };
                    if (pixelGrid) {
                        o.setTab(OptionsScreen::kTabVideo);
                        for (int i = 0; i < 2; ++i) o.update(UiInput{false, true});  // UI size
                        settle(50);
                        save("uisize");
                        for (int i = 0; i < 2; ++i) o.update(UiInput{false, true});  // Pixel grid
                        settle(40);
                        save("pixelgrid-on");
                        o.setTab(OptionsScreen::kTabGame);
                        o.setTab(OptionsScreen::kTabVideo);  // Window size (first Video row)
                        settle(40);
                        save("windowsize");
                        o.setTab(OptionsScreen::kTabGame);
                        for (int i = 0; i < 2; ++i) o.update(UiInput{false, true});  // Character
                        settle(40);
                        save("character");
                        o.setTab(OptionsScreen::kTabControls);
                        settle(40);
                        save("controls");
                        // Bloq, the helper (design pass; off by default): on, one focus move, mid-tip.
                        o.config.helperTips = true;
                        o.setTab(OptionsScreen::kTabGame);
                        o.update(UiInput{false, true});
                        settle(45);
                        save("bloq");
                        o.config.helperTips = false;
                    } else {
                        o.setTab(OptionsScreen::kTabVideo);
                        for (int i = 0; i < 4; ++i) o.update(UiInput{false, true});  // Pixel grid, off (Smooth)
                        settle(50);
                        save("pixelgrid-off");
                        if (std::string(style) == "SMB") {
                            for (int i = 0; i < OptionsScreen::kItemCount && o.focusItem() != OptionsScreen::kClassicPause; ++i)
                                o.update(UiInput{false, true});
                            if (o.focusItem() != OptionsScreen::kClassicPause) rc = 1;
                            UiInput toggle{};
                            toggle.confirm = true;
                            if (!o.config.classicPauseMenus) o.update(toggle);
                            if (!o.config.classicPauseMenus) rc = 1;
                            settle(50);
                            save("classic-pause");
                        }
                        if (std::string(style) == "SMW") {
                            o.setQuery("Smooth scrolling");
                            o.typeKey(SDLK_RETURN, false);
                            settle(40);
                            if (o.focusItem() != OptionsScreen::kPixelPerfect) rc = 1;
                            save("smooth-search");
                        }
                    }
                    SDL_SetRenderTarget(r, nullptr);
                    SDL_DestroyTexture(world);
                    SDL_DestroyTexture(target);
                }
            }
        }
    }
    shutdownBeforeRenderer();
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return rc;
}
