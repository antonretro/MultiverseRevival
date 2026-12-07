#pragma once
// One shared teardown for everything that must go BEFORE the renderer / SDL_Quit: used by app/main.cpp and by the tests
// that open a window. Left to static destruction these ran after SDL_Quit and crashed at exit now and then:
//  - the UI kit's static State owns the TrueType font / icon textures (TrueTypeFont::~TrueTypeFont -> SDL_DestroyTexture on a
//    dead renderer: the flaky access violation at exit in mvr_costume_tests and once in the game),
//  - the Audio singleton's music render thread and sound decode workers,
//  - the texture prefetch decode workers.
// Safe to call more than once.
#include "engine/audio/Audio.h"
#include "engine/render/TexturePrefetch.h"
#include "engine/ui/Kit.h"

namespace mvr {

inline void shutdownBeforeRenderer() {
    Audio::get().shutdown();  // music + decode threads stop first
    prefetch::shutdown();     // the decode workers go before SDL_image
    kit::shutdown();          // font / icon textures go before the renderer
}

}  // namespace mvr
