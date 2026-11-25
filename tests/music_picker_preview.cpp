// Renders the editor's music picker (game/editor/MusicPicker.h) to <out>/music_picker.bmp at 416x240 with the music library
// next to this exe (Music/...). With a sound device it previews the focused song for a moment first (MIDIs render).
// Run: build/mvr_music_picker_preview <Resources/Sprite> <out folder> [song id to focus] [style] [data folder]
#include <SDL.h>
#include <SDL_image.h>
#include <cstdio>
#include <string>
#include <vector>
#include "engine/audio/Audio.h"
#include "engine/audio/MusicLibrary.h"
#include "engine/render/TextureCache.h"
#include "engine/ui/UiKit.h"
#include "game/editor/MusicPicker.h"

using namespace mvr;

int main(int argc, char** argv) {
    if (argc < 3) { std::printf("usage: mvr_music_picker_preview <Resources/Sprite> <out folder> [song id]\n"); return 2; }
    const std::string spriteDir = argv[1], out = argv[2], focus = argc > 3 ? argv[3] : "";
    constexpr int W = 416, H = 240;
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    Audio::get().init();
    if (argc > 4) Audio::get().setMusicStyle(argv[4], argc > 5 ? std::vector<std::string>{argv[5]} : std::vector<std::string>{});
    SDL_Window* win = SDL_CreateWindow("picker preview", 0, 0, W, H, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, W, H);
    SDL_SetRenderTarget(r, target);
    int rc = 0;
    {
        TextureCache tex(r);
        tex.setSearchPaths({spriteDir});
        UiSkin skin = UiSkin::load(tex, spriteDir);
        MusicPicker picker;
        picker.open(focus, false);
        std::printf("%zu songs in %zu games\n", musiclib::songs().size(), musiclib::games().size());
        for (const SongInfo& s : musiclib::songs()) std::printf("  %s%s\n", s.id.c_str(), s.midi ? " (MIDI)" : "");
        SDL_Event space{};
        space.type = SDL_KEYDOWN;
        space.key.keysym.sym = SDLK_SPACE;
        picker.handleEvent(space);  // preview
        SDL_Delay(2500);
        std::printf("playing: pos %d ms of %d ms, rendering %d, loop %d..%d ms\n", Audio::get().bgmPositionMs(),
                    Audio::get().bgmLengthMs(), int(Audio::get().bgmRendering()), Audio::get().bgmLoop().beginMs,
                    Audio::get().bgmLoop().endMs);
        SDL_SetRenderDrawColor(r, 40, 40, 48, 255);
        SDL_RenderClear(r);
        picker.draw(r, skin);
        SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, W, H, 32, SDL_PIXELFORMAT_ARGB8888);
        SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
        const std::string path = out + "/music_picker.bmp";
        if (SDL_SaveBMP(s, path.c_str()) != 0) rc = 1;
        SDL_FreeSurface(s);
        std::printf("%s\n", path.c_str());
        picker.close();
    }
    Audio::get().shutdown();
    SDL_Quit();
    return rc;
}
