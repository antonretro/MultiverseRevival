// Multiverse Revival — entry point.
// For now: opens the 416x240 window and runs the fixed 60 Hz loop with a moving test square,
// so timing and scaling can be checked before any game code lands.
#include <SDL.h>
#include "engine/core/GameLoop.h"
#include "engine/platform/Window.h"

int main(int, char**) {
    mvr::Window window;
    if (!window.open("Multiverse Revival", 3, /*vsync=*/true)) return 1;

    double x = 0.0, prevX = 0.0;  // test square position, in virtual pixels
    mvr::GameLoop loop;
    loop.run({
        .pollEvents = [] {
            SDL_Event e;
            while (SDL_PollEvent(&e)) {
                if (e.type == SDL_QUIT) return false;
                if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE) return false;
            }
            return true;
        },
        .tick = [&] {
            prevX = x;
            x += 2.0;  // 2 px per tick = 120 px/s
            if (x > mvr::Window::kVirtualWidth) x = prevX = -16.0;
        },
        .render = [&](double alpha) {
            SDL_Renderer* r = window.renderer();
            SDL_SetRenderDrawColor(r, 92, 148, 252, 255);  // SMB1 sky blue
            SDL_RenderClear(r);
            SDL_Rect sq{static_cast<int>(prevX + (x - prevX) * alpha), 200, 16, 16};
            SDL_SetRenderDrawColor(r, 228, 92, 16, 255);
            SDL_RenderFillRect(r, &sq);
            SDL_RenderPresent(r);
        },
    });

    window.close();
    return 0;
}
