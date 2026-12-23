// Renders the D2 title screen offscreen at 720p / 1080p / 400x240 in three styles (SMB, SMW, NSMBU accents), for checking it
// against site/mockups/title.html. Time is stepped by hand (60 fps), so frames are repeatable.
// Run: build/mvr_title_preview <path/to/Resources/Sprite> <out folder>
// The sprites are the game's original art: keep the output out of git. The stand-in backdrop is the mockup's .level.
#include <SDL.h>
#include <SDL_image.h>
#include <cstdio>
#include <cstdlib>
#include <string>
#include "engine/platform/Screen.h"
#include "engine/render/TextureCache.h"
#include "engine/ui/Anim.h"
#include "engine/ui/Kit.h"
#include "engine/ui/UiKit.h"
#include "game/profile/AvatarPresets.h"
#include "game/states/MenuScreens.h"

using namespace mvr;

int main(int argc, char** argv) {
    if (argc < 3) {
        std::printf("usage: mvr_title_preview <Resources/Sprite> <out folder> [EditorCard.png] [main menu 0-2] [folder with Data/Demo 2.1, ends in /]\n");
        return 2;
    }
    const std::string spriteDir = argv[1], out = argv[2];
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("title preview", 0, 0, 640, 360, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_TARGETTEXTURE);
    if (!r) r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    int rc = 0;
    {
        TextureCache tex(r);
        tex.setSearchPaths({spriteDir});
        UiSkin skin = UiSkin::load(tex, spriteDir);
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
                TitleScreen title;
                title.load(spriteDir);
                if (argc > 3) title.loadEditorCard(argv[3]);
                if (argc > 4) title.setHome(static_cast<TitleScreen::Home>(std::atoi(argv[4])));
                if (argc > 5) title.setCoreCards(r, true, argv[5]);
                title.setVersion("Revival 1.0 (build preview)");
                const pixelart::Bitmap face = profile::characterFace({spriteDir}, "Mario");
                title.setProfile("AntonRetro", face, 0, 3);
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
                auto frame = [&](const UiInput& in, int n) {
                    for (int i = 0; i < n; ++i) {
                        anim::tick(1.0f / 60);
                        title.update(i == 0 ? in : UiInput{});
                        backdrop();
                        title.draw(r, skin);
                    }
                };
                auto save = [&](const std::string& name) {
                    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, sz.w, sz.h, 32, SDL_PIXELFORMAT_ARGB8888);
                    SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
                    const std::string path = out + "/title-" + name + "-" + st.style + "-" + sz.tag + ".png";
                    if (IMG_SavePNG(s, path.c_str()) != 0) rc = 1;
                    std::printf("%s\n", path.c_str());
                    SDL_FreeSurface(s);
                };
                frame({}, 90);
                save("press");
                UiInput any;
                any.any = true;
                frame(any, 80);
                save("row");
                UiInput right;
                right.right = true;
                if (std::string(st.style) == "SMB" && std::string(sz.tag) == "720p") {
                    // The hover animation (Anthony: the card name strip "shows up and then slides down"): focus moves to the
                    // next card; one frame per listed tick after the move (proof shots: title-hover-<tick>-...).
                    frame(right, 1);
                    int t = 1;
                    for (int T : {1, 6, 12, 20, 24, 28, 34, 45, 70}) {
                        if (T > t) frame({}, T - t);
                        t = T;
                        save("hover-" + std::to_string(T));
                    }
                }
                frame(right, 4);
                frame({}, 1);
                save("row-moving");
                frame(right, 40);
                UiInput up;
                up.up = true;
                frame(up, 50);
                save("topbar");
                SDL_SetRenderTarget(r, nullptr);
                SDL_DestroyTexture(target);
            }
    }
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return rc;
}
