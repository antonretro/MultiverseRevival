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
// The next SDL_CreateTexture is kept at 16 bits (soft alpha as RGBA4, dithered): half the memory, for big soft pictures.
void SDL_N3DS_SetNextTextureCompact(void);
// Texture memory now / at most, and the last frame's quads and draw calls.
// Milliseconds spent waiting in the GPU frame sync since the last call.
double SDL_N3DS_TakeWaitMs(void);
// Milliseconds of CPU spent running queued draws (building vertices) since the last call.
double SDL_N3DS_TakeRunMs(void);
// 1 (default): at most 60 frames a second (a fast frame waits for the next VBlank). 0: as fast as it goes (benchmark).
void SDL_N3DS_SetFrameCap(int on);
// Stereoscopic 3D on the top screen (the 3D slider): on/off and strength 0..1 (Options). Depth applies to what is drawn
// next: 1 = far away (sky), 0 = the screen (the level), negative = in front. Stereo textures (the world target) are drawn
// once per eye like the top screen. State: 0 = 2D, 1 = 3D this frame, 2 = paused (was too slow).
void SDL_N3DS_SetStereo(int on, float strength);
void SDL_N3DS_SetDepth(float depth);
int SDL_N3DS_SetStereoTexture(SDL_Texture* texture);
int SDL_N3DS_StereoState(void);
// Benchmark: pretend the 3D slider is at `slider` (0..1); negative = the real slider again.
void SDL_N3DS_ForceSlider(float slider);
// Test: draw the right eye's picture on the normal top screen (an emulator shows only the left one).
void SDL_N3DS_ShowRightEye(int on);
void SDL_N3DS_GetRenderStats(size_t* texBytes, size_t* texBytesPeak, Uint32* quads, Uint32* draws);

#ifdef __cplusplus
}
#endif
#endif
