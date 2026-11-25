// 3DS GPU renderer check (ours): draws every path of platform/3ds/sdl/SDL_render_n3ds.c once a frame on both screens.
// Build: python -I tools/build_3ds.py --render-test  ->  <out>/render_test.3dsx. Expected picture (top screen):
//   red/green/blue/white bars at the top; a checker 64x64 texture (alpha holes show the grey background) at 10,40;
//   a 1500x300 gradient (tiled: 2 GPU tiles) squeezed into 380x60 at 10,110 with no seam; the checker rotated 30 deg
//   at 300,60; a render-target picture (yellow frame + cross) at 200,180; a diagonal white line; a clipped fill (only
//   the inside of the dashed box at 100..160 turns magenta). Bottom: "touch" square follows the stylus; blue background.
#include <SDL.h>
#include <cmath>
#include <vector>
#include "platform/3ds/N3dsRender.h"

int main(int, char**) {
    SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER);
    SDL_Window* w = SDL_CreateWindow("t", 0, 0, 400, 240, 0);
    SDL_Renderer* r = SDL_CreateRenderer(w, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_TARGETTEXTURE);
    if (!r) return 1;
    std::vector<Uint32> px(64 * 64);
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; ++x)
            px[y * 64 + x] = ((x / 8 + y / 8) & 1) ? 0xFF0000FFu : (x < 32 ? 0x00000000u : 0xFFFFFFFFu);  // ABGR8888
    SDL_Texture* checker = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, 64, 64);
    SDL_UpdateTexture(checker, nullptr, px.data(), 64 * 4);
    SDL_SetTextureBlendMode(checker, SDL_BLENDMODE_BLEND);
    std::vector<Uint32> big(1500 * 300);
    for (int y = 0; y < 300; ++y)
        for (int x = 0; x < 1500; ++x)
            big[y * 1500 + x] = 0xFF000000u | (Uint32(x * 255 / 1499) << 16) | (Uint32(y * 255 / 299));  // blue ramp + red ramp
    SDL_Texture* wide = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, 1500, 300);
    SDL_UpdateTexture(wide, nullptr, big.data(), 1500 * 4);
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 100, 50);
    float tx = 160, ty = 120;
    for (int frame = 0;; ++frame) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) return 0;
            if (e.type == SDL_FINGERDOWN || e.type == SDL_FINGERMOTION) tx = e.tfinger.x * 320, ty = e.tfinger.y * 240;
            if (e.type == SDL_CONTROLLERBUTTONDOWN && e.cbutton.button == SDL_CONTROLLER_BUTTON_START) return 0;
        }
        SDL_SetRenderTarget(r, target);
        SDL_SetRenderDrawColor(r, 0, 0, 80, 255);
        SDL_RenderClear(r);
        SDL_SetRenderDrawColor(r, 255, 255, 0, 255);
        SDL_Rect frameRect{0, 0, 100, 50};
        SDL_RenderDrawRect(r, &frameRect);
        SDL_RenderDrawLine(r, 0, 0, 99, 49);
        SDL_SetRenderTarget(r, nullptr);

        SDL_SetRenderDrawColor(r, 90, 90, 90, 255);
        SDL_RenderClear(r);
        const Uint8 cols[4][3] = {{255, 0, 0}, {0, 255, 0}, {0, 0, 255}, {255, 255, 255}};
        for (int i = 0; i < 4; ++i) {
            SDL_SetRenderDrawColor(r, cols[i][0], cols[i][1], cols[i][2], 255);
            SDL_Rect b{10 + i * 50, 5, 40, 20};
            SDL_RenderFillRect(r, &b);
        }
        SDL_Rect d{10, 40, 64, 64};
        SDL_RenderCopy(r, checker, nullptr, &d);
        SDL_Rect wd{10, 110, 380, 60};
        SDL_RenderCopy(r, wide, nullptr, &wd);
        SDL_Rect rd{300, 40, 64, 64};
        SDL_RenderCopyEx(r, checker, nullptr, &rd, 30 + frame % 360, nullptr, SDL_FLIP_NONE);
        SDL_Rect td{200, 180, 100, 50};
        SDL_RenderCopy(r, target, nullptr, &td);
        SDL_SetRenderDrawColor(r, 255, 255, 255, 255);
        SDL_RenderDrawLine(r, 0, 239, 399, 0);
        SDL_Rect clip{100, 180, 60, 50};
        SDL_RenderSetClipRect(r, &clip);
        SDL_SetRenderDrawColor(r, 255, 0, 255, 255);
        SDL_Rect fill{60, 170, 140, 70};
        SDL_RenderFillRect(r, &fill);
        SDL_RenderSetClipRect(r, nullptr);

        SDL_N3DS_SetRenderScreen(r, 1);
        SDL_RenderSetViewport(r, nullptr);
        SDL_SetRenderDrawColor(r, 20, 30, 90, 255);
        SDL_RenderClear(r);
        SDL_SetRenderDrawColor(r, 255, 200, 0, 255);
        SDL_FRect t{tx - 10, ty - 10, 20, 20};
        SDL_RenderFillRectF(r, &t);
        SDL_Rect cd{250, 10, 64, 64};
        SDL_RenderCopy(r, checker, nullptr, &cd);
        SDL_N3DS_SetRenderScreen(r, 0);
        SDL_RenderSetViewport(r, nullptr);
        SDL_RenderPresent(r);
    }
}
