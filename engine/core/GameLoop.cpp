#include "engine/core/GameLoop.h"
#include <SDL.h>

namespace mvr {

void GameLoop::run(const Callbacks& cb) {
    const double freq = static_cast<double>(SDL_GetPerformanceFrequency());
    uint64_t last = SDL_GetPerformanceCounter();
    double accumulator = 0.0;

    while (cb.pollEvents()) {
        const uint64_t now = SDL_GetPerformanceCounter();
        accumulator += static_cast<double>(now - last) / freq;
        last = now;

        int steps = 0;
        while (accumulator >= kTickSeconds && steps < kMaxTicksPerFrame) {
            cb.tick();
            ++ticks_;
            accumulator -= kTickSeconds;
            ++steps;
        }
        if (steps == kMaxTicksPerFrame) accumulator = 0.0;  // fell far behind: drop time, keep game speed

        cb.render(accumulator / kTickSeconds);
    }
}

}  // namespace mvr
