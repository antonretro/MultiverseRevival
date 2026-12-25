#include "engine/core/GameLoop.h"
#include <SDL.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

namespace mvr {

int GameLoop::stepsFor(double& accumulator, double frameSeconds) {
    // N-32: a stall (load, hitch): drop its time, never play ticks that were not shown. Still ONE tick, so a device where
    // every frame is slow (3DS, a box under 4 fps) runs slowly instead of freezing. discardBacklog() (after a load) gives 0.
    if (frameSeconds > kStallSeconds) {
        accumulator = 0.0;
        return 1;
    }
    accumulator += frameSeconds;
    int steps = 0;
    while (accumulator >= kTickSeconds && steps < kMaxTicksPerFrame) {
        accumulator -= kTickSeconds;
        ++steps;
    }
    if (steps == kMaxTicksPerFrame) accumulator = 0.0;  // fell far behind: drop time, keep game speed
    return steps;
}

#ifdef __EMSCRIPTEN__
// Browser (web player proof): the page owns the loop. One call per requestAnimationFrame runs the ticks that are due
// (60 a second, the same fixed step as below) and draws one frame; the browser paces it, so there is no frame limiter.
// run() never returns (simulate_infinite_loop), so everything the callbacks use must outlive main's stack: the web main
// keeps its objects on the heap, and the callbacks are copied here.
namespace {
struct WebLoop {
    GameLoop::Callbacks cb;
    uint64_t* ticks = nullptr;
    uint64_t last = 0;
    double accumulator = 0.0;
    double freq = 1.0;
};
void webFrame(void* p) {
    WebLoop& w = *static_cast<WebLoop*>(p);
    if (!w.cb.pollEvents()) { emscripten_cancel_main_loop(); return; }
    const uint64_t now = SDL_GetPerformanceCounter();
    const int steps = GameLoop::stepsFor(w.accumulator, static_cast<double>(now - w.last) / w.freq);
    w.last = now;
    for (int i = 0; i < steps; ++i) { w.cb.tick(); ++*w.ticks; }
    w.cb.render(w.accumulator / GameLoop::kTickSeconds);
}
}  // namespace

void GameLoop::run(const Callbacks& cb) {
    auto* w = new WebLoop;  // lives for the page
    w->cb = cb;
    w->ticks = &ticks_;
    w->freq = static_cast<double>(SDL_GetPerformanceFrequency());
    w->last = SDL_GetPerformanceCounter();
    emscripten_set_main_loop_arg(&webFrame, w, 0, 1);
}
#else
void GameLoop::run(const Callbacks& cb) {
    const double freq = static_cast<double>(SDL_GetPerformanceFrequency());
    uint64_t last = SDL_GetPerformanceCounter();
    double accumulator = 0.0;

    Timing& tm = lastTiming();
    // MVR_FPS_LOG=<file> (ours, for checking Options > Frame rate): one line a second with frames drawn and ticks run.
    FILE* fpsLog = nullptr;
    if (const char* path = std::getenv("MVR_FPS_LOG"); path && *path) fpsLog = std::fopen(path, "w");
    uint64_t fpsStart = SDL_GetPerformanceCounter(), fpsTicks0 = 0;
    int fpsFrames = 0;
    double renderSum = 0;  // ms spent in cb.render this second (CPU side, includes present)
    auto countFrame = [&] {
        if (!fpsLog) return;
        ++fpsFrames;
        renderSum += tm.renderMs;
        const uint64_t t = SDL_GetPerformanceCounter();
        if (static_cast<double>(t - fpsStart) < freq) return;
        std::fprintf(fpsLog, "frames %d ticks %llu render_ms %.3f\n", fpsFrames, static_cast<unsigned long long>(ticks_ - fpsTicks0), renderSum / std::max(1, fpsFrames));
        renderSum = 0;
        std::fflush(fpsLog);
        fpsStart = t;
        fpsTicks0 = ticks_;
        fpsFrames = 0;
    };
    auto ms = [&](uint64_t a, uint64_t b) { return static_cast<double>(b - a) * 1000.0 / freq; };
    // Frame limiter (VSync off): sleep in 1 ms steps, then yield for the last stretch, so the CPU does not spin.
    auto waitUntil = [&](uint64_t target) {
        for (;;) {
            const uint64_t t = SDL_GetPerformanceCounter();
            if (t >= target) return;
            const double left = static_cast<double>(target - t) * 1000.0 / freq;
            SDL_Delay(left > 2.0 ? 1 : 0);
        }
    };
    uint64_t nextFrame = SDL_GetPerformanceCounter();
    for (;;) {
        const uint64_t p0 = SDL_GetPerformanceCounter();
        if (!cb.pollEvents()) break;
        const uint64_t now = SDL_GetPerformanceCounter();
        tm.pollMs = ms(p0, now);
        double frameSeconds = static_cast<double>(now - last) / freq;
        last = now;
        if (discard_) {  // a level was just opened: its load time is not played (N-32)
            discard_ = false;
            accumulator = 0.0;
            frameSeconds = 0.0;
        }

        if (lockstep_) {  // recording: exactly one tick per frame, as fast as the machine goes (the video is 60 fps of ticks)
            cb.tick();
            ++ticks_;
            accumulator = 0.0;
            cb.render(1.0);
            countFrame();
            continue;
        }
        const int steps = stepsFor(accumulator, frameSeconds);
        for (int i = 0; i < steps; ++i) {
            cb.tick();
            ++ticks_;
        }
        const uint64_t r0 = SDL_GetPerformanceCounter();
        tm.tickMs = ms(now, r0);
        tm.steps = steps;

        // 60: always the newest tick (alpha 1), so the picture changes once per tick like a 60 Hz screen; vsync still
        // paces the loop (no sleeping: SDL_Delay(1) can sleep 15 ms on Windows and drop to 30 frames).
        cb.render(oneFramePerTick_ ? 1.0 : accumulator / kTickSeconds);
        tm.renderMs = ms(r0, SDL_GetPerformanceCounter());
        countFrame();
        if (frameCap_ > 0) {
            const uint64_t t = SDL_GetPerformanceCounter();
            if (oneFramePerTick_ && frameCap_ == 60) {
                // 60 without VSync: wake exactly when the next tick is due, so every frame shows one new tick.
                nextFrame = now + static_cast<uint64_t>((kTickSeconds - accumulator) * freq);
            } else {
                const uint64_t period = static_cast<uint64_t>(freq / frameCap_);
                nextFrame += period;
                if (nextFrame + period < t) nextFrame = t;  // fell behind (a slow frame): do not race to catch up
            }
            waitUntil(nextFrame);
        }
    }
    if (fpsLog) std::fclose(fpsLog);
}
#endif  // __EMSCRIPTEN__

}  // namespace mvr
