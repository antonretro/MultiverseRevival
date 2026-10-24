#pragma once
#include <SDL.h>

namespace mvr {

// Pixel format for textures that are drawn into and then sampled (the world target, level thumbnails, theme
// previews, the style-switch frame copy).
//
// The Wii U SDL renderer builds the GX2 channel map from the SDL texture format, but its colour buffer always
// stores the GPU's RGBA output. A render target created as ARGB8888 is therefore sampled with the ARGB swizzle
// (R = stored G, G = stored B, B = stored A, A = stored R): with opaque pixels B becomes 255, so the whole
// picture turns blue. RGBA8888 has an identity channel map there and also works on desktop, so Wii U targets
// use it. Desktop targets keep ARGB8888 (no behaviour change outside the port).
#ifdef __WIIU__
inline constexpr Uint32 kRenderTargetFormat = SDL_PIXELFORMAT_RGBA8888;
#else
inline constexpr Uint32 kRenderTargetFormat = SDL_PIXELFORMAT_ARGB8888;
#endif

}  // namespace mvr
