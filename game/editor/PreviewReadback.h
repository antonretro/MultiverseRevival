#pragma once
#include <SDL.h>

namespace mvr::preview {
// SDL accepts a null target as the window. A preview must never fall back to reading
// that larger framebuffer, including after a device reset (#58).
inline bool readPixels(SDL_Renderer* renderer, SDL_Texture* target, SDL_Surface* dst) {
    if (!renderer || !target || !dst || !dst->pixels || dst->format->format != SDL_PIXELFORMAT_ARGB8888)
        return false;
    int w = 0, h = 0;
    if (SDL_QueryTexture(target, nullptr, nullptr, &w, &h) != 0 || dst->w != w || dst->h != h)
        return false;
    SDL_Texture* old = SDL_GetRenderTarget(renderer);
    const SDL_Rect area{0, 0, w, h};
    const bool read = SDL_SetRenderTarget(renderer, target) == 0 &&
                      SDL_RenderReadPixels(renderer, &area, SDL_PIXELFORMAT_ARGB8888, dst->pixels, dst->pitch) == 0;
    return SDL_SetRenderTarget(renderer, old) == 0 && read;
}
} // namespace mvr::preview
