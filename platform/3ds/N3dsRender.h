#pragma once
// Extras of our 3DS GPU renderer (platform/3ds/sdl/SDL_render_n3ds.c, built into SDL by tools/build_3ds.py).
#ifdef __3DS__
#include <SDL.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// 0 = top screen (400x240), 1 = bottom screen (320x240). Flushes what is queued first; the output size follows.
int SDL_N3DS_SetRenderScreen(SDL_Renderer* renderer, int screen);
int SDL_N3DS_GetRenderScreen(void);
// The next SDL_CreateTexture stores 1/scale of its pixels; SDL_UpdateTexture then takes the small picture.
void SDL_N3DS_SetNextTextureScale(int scale);
// Texture memory now / at most, and the last frame's quads and draw calls.
// Milliseconds spent waiting in the GPU frame sync since the last call.
double SDL_N3DS_TakeWaitMs(void);
// 1 (default): at most 60 frames a second (a fast frame waits for the next VBlank). 0: as fast as it goes (benchmark).
void SDL_N3DS_SetFrameCap(int on);
void SDL_N3DS_GetRenderStats(size_t* texBytes, size_t* texBytesPeak, Uint32* quads, Uint32* draws);

#ifdef __cplusplus
}
#endif
#endif
