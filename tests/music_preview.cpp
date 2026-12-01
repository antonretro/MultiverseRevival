// Renders the jukebox (title > Music) to PNG for eyeballing, over the game's real tracks: 720p, 1080p and the 400x240 small screen.
// Run: build/mvr_music_preview <out folder> <game data folder> [more folders]   (the first folder's Sprite = the UI skin)
#include <SDL.h>
#include <SDL_image.h>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>
#include "engine/platform/Screen.h"
#include "engine/render/TextureCache.h"
#include "engine/ui/Kit.h"
#include "engine/ui/UiKit.h"
#include "game/states/MenuScreens.h"
#include "game/states/MusicScreen.h"

using namespace mvr;
namespace fs = std::filesystem;

int main(int argc, char** argv) {
    if (argc < 3) { std::printf("usage: mvr_music_preview <out folder> <game data folder>...\n"); return 2; }
    const std::string out = argv[1];
    std::vector<std::string> roots;
    for (int i = 2; i < argc; ++i) roots.push_back(argv[i]);
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    fs::create_directories(out);
    int rc = 0;
    struct Size { const char* name; int w, h; };
    for (const Size sz : {Size{"720p", 1280, 720}, Size{"1080p", 1920, 1080}, Size{"small", 400, 240}}) {
        SDL_Window* win = SDL_CreateWindow("music preview", 0, 0, sz.w, sz.h, SDL_WINDOW_HIDDEN);
        SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
        SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, sz.w, sz.h);
        SDL_SetRenderTarget(r, target);
        {
            TextureCache tex(r);
            const std::string sprites = (fs::path(roots.front()) / "Resources" / "Sprite").string();
            tex.setSearchPaths({sprites});
            UiSkin skin = UiSkin::load(tex, sprites);
            kit::setStyle("SMW");
            MusicScreen m;
            m.scan(roots);
            std::printf("%s: %zu groups, %d tracks\n", sz.name, m.groups().size(), m.trackCount());
            if (m.groups().empty()) rc = 1;
            m.open();
            UiInput down, right;
            down.down = true;
            right.right = true;
            for (int i = 0; i < 3 && i + 1 < static_cast<int>(m.groups().size()); ++i) m.update(down);
            m.update(right);
            m.update(down);
            UiInput confirm;
            confirm.confirm = true;
            m.update(confirm);  // "plays" the focused track (state only: the preview has no audio device)
            for (int f = 0; f < 40; ++f) {  // let the springs settle
                SDL_SetRenderDrawColor(r, 92, 148, 252, 255);
                SDL_RenderClear(r);
                m.draw(r, skin);
                anim::tick(1.0f / 60);
            }
            auto save = [&](const std::string& file) {
                SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, sz.w, sz.h, 32, SDL_PIXELFORMAT_ARGB8888);
                SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
                const std::string path = (fs::path(out) / file).string();
                if (IMG_SavePNG(s, path.c_str()) != 0) rc = 1;
                SDL_FreeSurface(s);
                std::printf("%s\n", path.c_str());
            };
            save(std::string("jukebox_") + sz.name + ".png");
            // Scrolling (the list-scroll fix): the biggest style, the selection 40 rows down, then scrolled to the very top by the wheel
            {
                MusicScreen s2;
                s2.scan(roots);
                s2.open();
                int big = 0;
                for (int g = 0; g < static_cast<int>(s2.groups().size()); ++g)
                    if (s2.groups()[static_cast<size_t>(g)].tracks.size() > s2.groups()[static_cast<size_t>(big)].tracks.size()) big = g;
                auto frames = [&](int n) {
                    for (int f = 0; f < n; ++f) {
                        SDL_SetRenderDrawColor(r, 92, 148, 252, 255);
                        SDL_RenderClear(r);
                        s2.draw(r, skin);
                        anim::tick(1.0f / 60);
                    }
                };
                frames(2);  // the first draw tells the scroll model how many rows fit
                UiInput dn2, rt2;
                dn2.down = true;
                rt2.right = true;
                for (int i = 0; i < big; ++i) s2.update(dn2);
                s2.update(rt2);
                for (int i = 0; i < 40; ++i) s2.update(dn2);
                frames(40);
                save(std::string("jukebox_deep_") + sz.name + ".png");
                for (int i = 0; i < 100; ++i) s2.wheel(1);  // the wheel up, past the top
                frames(40);
                save(std::string("jukebox_scrolled_top_") + sz.name + ".png");
                std::printf("%s: biggest style %d (%zu tracks), first row fully visible: %s\n", sz.name, big,
                            s2.groups()[static_cast<size_t>(big)].tracks.size(), s2.rowFullyVisible(MusicScreen::kTracks, 0) ? "yes" : "NO");
                if (!s2.rowFullyVisible(MusicScreen::kTracks, 0)) rc = 1;
            }
            // the title Exit icon's question (the D13 confirm dialog), over a plain backdrop
            ConfirmDialog quit;
            quit.open("Quit Multiverse Revival?", "No, stay", "Yes, quit");
            for (int f = 0; f < 30; ++f) {
                SDL_SetRenderDrawColor(r, 40, 70, 150, 255);
                SDL_RenderClear(r);
                quit.draw(r, skin);
                anim::tick(1.0f / 60);
            }
            save(std::string("quit_confirm_") + sz.name + ".png");
        }
        mvr::kit::shutdown();
        SDL_DestroyRenderer(r);
        SDL_DestroyWindow(win);
    }
    IMG_Quit();
    SDL_Quit();
    return rc;
}
