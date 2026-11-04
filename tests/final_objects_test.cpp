// The last object ids missing from real levels: Vine item (2017), Sky Exit (1015), Frozen Ice (6036), Loop Resetter (6060).
// Build target: mvr_final_tests.
#include <cmath>
#include <cstdio>
#include "game/objects/FrozenIce.h"
#include "game/objects/GrowingVine.h"
#include "game/objects/LoopHandler.h"
#include "game/objects/LoopResetter.h"
#include "game/objects/SkyExit.h"

static int failures = 0;
#define CHECK(cond, msg) do { if (!(cond)) { ++failures; std::printf("FAIL %s\n", msg); } } while (0)

using namespace mvr;

static void vine() {
    GrowingVine v(40, 160, 4);
    CHECK(v.tiles() == 1 && !v.full(), "Vine starts one tile long");
    int adds = 0;
    for (int i = 0; i < 200; ++i) adds += v.tick();
    CHECK(adds == 3 && v.full() && v.tiles() == 4, "Vine grows to its maximum, one tile per 6 ticks, then holds");
    GrowingVine one(0, 0, 0);
    CHECK(one.maxTiles() == 1 && one.full(), "A vine is at least one tile");
}

static void skyExit() {
    const SkyExit s = SkyExit::fromObject(1000);
    CHECK(s.exitX == 62 * 16 + 8, "Sky Exit x = tile * 16 + 8");
    CHECK(s.cameraX() == s.exitX - 80, "camera goes to exit - 80");
}

static void ice() {
    FrozenIce a(100, 100);
    CHECK(a.touch(false) == FrozenIce::Touch::Freeze && a.held(), "touching holds the toucher");
    CHECK(a.touch(false) == FrozenIce::Touch::None, "freezes once per block");
    CHECK(a.touch(true) == FrozenIce::Touch::Shatter && a.gone() && a.broke(), "Mega shatters it");
    CHECK(a.touch(true) == FrozenIce::Touch::None, "a gone block does nothing");
    FrozenIce b(0, 0);
    bool melted = false;
    int ticks = 0;
    while (!melted && ticks < 1000) { melted = b.tick(); ++ticks; }
    CHECK(melted && ticks == 600 && b.gone(), "life is 600 ticks (confirmed)");
    FrozenIce c(100, 100);
    CHECK(c.touches(90, 80, 110, 100) && !c.touches(200, 80, 210, 100), "32 x 32 box standing on Y");
}

static void resetter() {
    LoopHandler h(300, 100, 2, 1);
    h.addFlag(5);
    CHECK(h.flagCount() == 1, "handler holds a flag");
    LoopResetter r(100, 100);
    CHECK(!r.tick(false), "idle");
    CHECK(r.tick(true), "touch fires");
    h.clearFlags();
    CHECK(h.flagCount() == 0, "clearFlags empties the handler");
    CHECK(!r.tick(true), "cooldown blocks an immediate repeat");
    for (int i = 0; i < LoopResetter::kCooldown; ++i) r.tick(false);
    CHECK(r.tick(true), "fires again after the 36-tick cooldown");
}

int main() {
    vine();
    skyExit();
    ice();
    resetter();
    std::printf(failures ? "\n%d FAILED\n" : "\nall passed\n", failures);
    return failures ? 1 : 0;
}
