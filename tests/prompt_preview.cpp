// Renders the shared on-screen keyboard three times side by side, one prompt set each: keyboard keys, an Xbox pad and
// a PlayStation pad (cross / circle / square / triangle shapes), plus a 3DS row of labels under them.
// Run: build/mvr_prompt_preview <Resources/Sprite> <out.bmp>   (the output holds original art: keep it out of git)
#include <SDL.h>
#include <SDL_image.h>
#include <cstdio>
#include <string>
#include "engine/platform/GamePad.h"
#include "engine/render/TextureCache.h"
#include "engine/ui/Kit.h"
#include "engine/ui/UiKit.h"
#include "game/ui/OnScreenKeyboard.h"

using namespace mvr;

int main(int argc, char** argv) {
    if (argc < 3) {
        std::printf("usage: mvr_prompt_preview <Resources/Sprite> <out.bmp>\n");
        return 2;
    }
    const std::string spriteDir = argv[1], out = argv[2];
    constexpr int W = 832, H = 480, kSets = 3;
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("prompt preview", 0, 0, W, H, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    SDL_Texture* sheet = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, W * kSets, H);
    SDL_Texture* panel = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, W, H);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    int rc = 0;
    {
        TextureCache tex(r);
        tex.setSearchPaths({spriteDir});
        UiSkin skin = UiSkin::load(tex, spriteDir);
        struct Set { const char* name; bool pad; PadStyle style; };
        const Set sets[kSets] = {{"Keyboard", false, PadStyle::Xbox}, {"Xbox pad", true, PadStyle::Xbox}, {"PlayStation pad", true, PadStyle::PlayStation}};
        OnScreenKeyboard k;
        for (int i = 0; i < kSets; ++i) {
            PadPrompts::active = sets[i].pad;
            PadPrompts::style = sets[i].style;
            SDL_SetRenderTarget(r, panel);
            SDL_SetRenderDrawColor(r, 92, 148, 252, 255);  // a sky and a ground strip, like a stage behind
            SDL_RenderClear(r);
            SDL_SetRenderDrawColor(r, 200, 76, 12, 255);
            const SDL_Rect ground{0, H - 64, W, 64};
            SDL_RenderFillRect(r, &ground);
            k.open("Level name", "Caf\xC3\xA9 World", 32, OnScreenKeyboard::Kind::Text, [](const std::string&) {});
            k.draw(r, skin);
            // The set's name and a few more hints (Prompt::fmt) at the top.
            kit::begin(r);
            const kit::Look& L = kit::look();
            kit::text(r, sets[i].name, 8, 4, 8, L.textBright, kit::Align::Left, kit::Weight::Heavy);
            kit::text(r, Prompt::fmt("{OK} choose   {BACK} back   {TABS} tabs   {X:Ctrl+F} search   {START:Enter} start"), 8, 18, 6,
                      L.textBright, kit::Align::Left, kit::Weight::Bold);
            kit::end(r);
            SDL_SetRenderTarget(r, sheet);
            const SDL_Rect dst{i * W, 0, W, H};
            SDL_RenderCopy(r, panel, nullptr, &dst);
        }
        SDL_SetRenderTarget(r, sheet);
        SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, W * kSets, H, 32, SDL_PIXELFORMAT_ARGB8888);
        SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
        if (SDL_SaveBMP(s, out.c_str()) != 0) rc = 1;
        SDL_FreeSurface(s);
        std::printf("%s\n", out.c_str());
        kit::shutdown();
    }
    SDL_DestroyTexture(panel);
    SDL_DestroyTexture(sheet);
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    IMG_Quit();
    SDL_Quit();
    return rc;
}
