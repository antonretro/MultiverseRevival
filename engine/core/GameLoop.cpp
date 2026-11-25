#include "engine/core/GameLoop.h"
#include <SDL.h>

namespace mvr {

void GameLoop::run(const Callbacks& cb) {
    const double freq = static_cast<double>(SDL_GetPerformanceFrequency());
    uint64_t last = SDL_GetPerformanceCounter();
    double accumulator = 0.0;

    Timing& tm = lastTiming();
    auto ms = [&](uint64_t a, uint64_t b) { return static_cast<double>(b - a) * 1000.0 / freq; };
    for (;;) {
        const uint64_t p0 = SDL_GetPerformanceCounter();
        if (!cb.pollEvents()) break;
        const uint64_t now = SDL_GetPerformanceCounter();
        tm.pollMs = ms(p0, now);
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
        const uint64_t r0 = SDL_GetPerformanceCounter();
        tm.tickMs = ms(now, r0);
        tm.steps = steps;

        cb.render(accumulator / kTickSeconds);
        tm.renderMs = ms(r0, SDL_GetPerformanceCounter());
    }
}

}  // namespace mvr
