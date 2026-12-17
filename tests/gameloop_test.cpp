// GameLoop's frame step (N-32): a stall (level load, slow box) is dropped, never played as ticks nobody saw.
// Run: build/mvr_gameloop_tests   (exit code 0 = all passed)
#include <cstdio>
#include "engine/core/GameLoop.h"

using mvr::GameLoop;

static int failures = 0;
#define CHECK(cond, msg)                                     \
    do {                                                     \
        if (cond) std::printf("ok   %s\n", msg);             \
        else { std::printf("FAIL %s\n", msg); ++failures; }  \
    } while (0)

int main() {
    const double t = GameLoop::kTickSeconds;
    {
        double acc = 0;
        int ticks = 0;
        for (int f = 0; f < 60; ++f) ticks += GameLoop::stepsFor(acc, t);
        CHECK(ticks >= 59 && ticks <= 60, "60 frames of 1/60 s run 60 ticks");
    }
    {
        double acc = 0;
        CHECK(GameLoop::stepsFor(acc, 3.5) == 0 && acc == 0.0, "a 3.5 s stall after a load runs 0 extra ticks");
        int ticks = 0;
        for (int f = 0; f < 10; ++f) ticks += GameLoop::stepsFor(acc, t);
        CHECK(ticks >= 9 && ticks <= 10, "after the stall the game goes on at its normal speed");
    }
    {
        double acc = 0.01;
        CHECK(GameLoop::stepsFor(acc, 0.26) == 0 && acc == 0.0, "a frame just over 250 ms is a stall: dropped, backlog too");
        acc = 0;
        CHECK(GameLoop::stepsFor(acc, 0.2) == GameLoop::kMaxTicksPerFrame && acc == 0.0,
              "a 200 ms frame (slow device) still catches up, capped at kMaxTicksPerFrame");
        acc = 0;
        CHECK(GameLoop::stepsFor(acc, 0.051) == 3, "a 51 ms frame runs 3 ticks (20 fps device keeps game speed)");
    }
    std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
