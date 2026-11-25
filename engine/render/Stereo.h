#pragma once
// Stereoscopic 3D depth for what is drawn next (ours): 1 = far away (sky), 0 = the screen (the level), negative = in front.
// Only the 3DS draws it (platform/3ds/N3dsRender.h, the 3D slider); elsewhere it does nothing.
#ifdef __3DS__
#include "platform/3ds/N3dsRender.h"
#endif

namespace mvr {
inline void setStereoDepth(float depth) {
#ifdef __3DS__
    SDL_N3DS_SetDepth(depth);
#else
    (void)depth;
#endif
}
}  // namespace mvr
