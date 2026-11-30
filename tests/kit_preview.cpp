// Renders the UI kit screens offscreen at real output sizes, for checking them against site/mockups (D1):
// Options (tabs, search, the open animation, Reduce motion) and the kit demo, at 1280x720, 1920x1080 and the 3DS's
// 400x240. Time is stepped by hand (60 fps), so motion frames are exact and repeatable.
// Run: build/mvr_kit_preview <path/to/Resources/Sprite> <out folder>
// The pixel-font frames use the game's FontPP (original art): keep the output out of git.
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
#include "game/states/KitDemo.h"
#include "game/states/MenuScreens.h"

using namespace mvr;

int main(int argc, char** argv) {
    if (argc < 3) {
        std::printf("usage: mvr_kit_preview <Resources/Sprite> <out folder>\n");
        return 2;
    }
    const std::string spriteDir = argv[1], out = argv[2];
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("kit preview", 0, 0, 640, 360, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_TARGETTEXTURE);
    if (!r) r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    int rc = 0;
    {
        TextureCache tex(r);
        tex.setSearchPaths({spriteDir});
        UiSkin skin = UiSkin::load(tex, spriteDir);
        kit::setStyle("SMW");  // the mockup's data-style
        const struct {
            int w, h;
            const char* tag;
        } sizes[] = {{1280, 720, "720p"}, {1920, 1080, "1080p"}, {400, 240, "3ds"}};
        for (const auto& sz : sizes) {
            screenLayout() = ScreenLayout{};
            screenLayout().update(sz.w, sz.h);
            SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, sz.w, sz.h);
            SDL_SetRenderTarget(r, target);
            // Stand-in for the live game behind (the mockup's .level: sky, clouds, hills, ground).
            auto backdrop = [&] {
                kit::begin(r);
                const kit::Canvas& c = kit::canvas();
                kit::roundGradient(r, {0, 0, c.w, c.h}, 0, kit::argb(0x6CB4FF), kit::argb(0xA9D6FF));
                kit::roundFill(r, {c.w * 0.12f, c.h * 0.16f, 40, 16}, 8, kit::argb(0xFFFFFF));
                kit::roundFill(r, {c.w * 0.66f, c.h * 0.10f, 52, 18}, 9, kit::argb(0xFFFFFF));
                kit::circle(r, c.w * 0.12f, c.h - 32, 80, kit::argb(0x3E9A4A));
                kit::circle(r, c.w * 0.86f, c.h - 32, 95, kit::argb(0x3E9A4A));
                kit::fill(r, {0, c.h - 32, c.w, 32}, kit::argb(0xB86F32));
                kit::fill(r, {0, c.h - 32, c.w, 4}, kit::argb(0x59C25B));
                for (float x = 0; x < c.w; x += 16) kit::fill(r, {x, c.h - 28, 0.67f, 28}, kit::argb(0, 46));
                kit::end(r);
            };
            auto save = [&](const std::string& name) {
                SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, sz.w, sz.h, 32, SDL_PIXELFORMAT_ARGB8888);
                SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
                const std::string path = out + "/" + name + "-" + sz.tag + ".png";
                if (IMG_SavePNG(s, path.c_str()) != 0) {
                    const std::string bmp = out + "/" + name + "-" + sz.tag + ".bmp";
                    if (SDL_SaveBMP(s, bmp.c_str()) != 0) rc = 1;
                    std::printf("%s\n", bmp.c_str());
                } else {
                    std::printf("%s\n", path.c_str());
                }
                SDL_FreeSurface(s);
            };
            // Draws `frames` frames at 60 fps (updates with `in` on the first), then saves.
            auto run = [&](const std::function<void()>& draw, int frames) {
                for (int i = 0; i < frames; ++i) {
                    anim::tick(1.0f / 60);
                    backdrop();
                    draw();
                }
            };

            OptionsScreen o;
            o.open();
            run([&] { o.draw(r, skin); }, 5);
            save("options-open-mid");  // 80 ms into the modal open (scale 0.94 -> 1 + fade)
            run([&] { o.draw(r, skin); }, 60);
            save("options-game");
            // Video tab, focus on UI size, Full screen on: the mockup's frame.
            o.update(UiInput{.nextTab = true});
            o.config.fullscreen = true;
            for (int i = 0; i < 2; ++i) o.update(UiInput{false, true});
            run([&] { o.draw(r, skin); }, 6);
            save("options-video-glide");  // mid tab change: pill sliding, rows popping in, rim gliding
            run([&] { o.draw(r, skin); }, 60);
            save("options-video");
            o.update(UiInput{false, true});
            o.update(UiInput{false, true});
            o.update(UiInput{false, true});
            run([&] { o.draw(r, skin); }, 60);
            save("options-video-scrolled");
            o.setTab(OptionsScreen::kTabAudio);
            o.update(UiInput{false, false, true});
            run([&] { o.draw(r, skin); }, 60);
            save("options-audio");
            o.typeKey(SDLK_f, true);
            o.typeText("size");
            run([&] { o.draw(r, skin); }, 30);
            save("options-search");
            o.typeKey(SDLK_ESCAPE, false);
            o.typeKey(SDLK_ESCAPE, false);
            for (int i = 0; i < 8; ++i) o.update(UiInput{false, true});
            run([&] { o.draw(r, skin); }, 40);
            save("options-footer");

            {  // Title screen (D2) with its top-bar icon buttons (D16: Phosphor; no square strip under them)
                TitleScreen title;
                title.load(spriteDir);
                title.showMenu();
                for (int i = 0; i < 90; ++i) title.update(UiInput{});
                run([&] { title.draw(r, skin); }, 30);
                save("title");
            }
            // Icon gallery (D16): every kit::Icon, outline and fill, at 8 / 12 / 16 / 24 u.
            run([&] {
                kit::begin(r);
                const kit::Canvas& c = kit::canvas();
                kit::fill(r, {0, 0, c.w, c.h}, kit::look().bg);
                const float sizes[] = {8, 12, 16, 24};
                float y = 6;
                for (float s : sizes)
                    for (int on = 0; on < 2; ++on) {
                        float x = 6;
                        for (int i = 1; i < static_cast<int>(kit::Icon::kCount); ++i) {
                            if (x + s > c.w - 4) break;
                            kit::icon(r, static_cast<kit::Icon>(i), x + s / 2, y + s / 2, s, on ? kit::look().accent : kit::look().icon, on != 0);
                            x += s + 3;
                        }
                        y += s + 3;
                    }
                kit::end(r);
            }, 2);
            save("icons");
            KitDemo demo;
            demo.open();
            run([&] { demo.draw(r, skin); }, 72);
            save("kitdemo-a");
            run([&] { demo.draw(r, skin); }, 45);
            save("kitdemo-b");
            demo.key(SDLK_ESCAPE);

            SDL_SetRenderTarget(r, nullptr);
            SDL_DestroyTexture(target);
        }
    }
    kit::shutdown();  // font textures go before the renderer
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return rc;
}
