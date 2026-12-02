// The last object ids missing from real levels: Vine item (2017), Sky Exit (1015), Frozen Ice (6036), Loop Resetter (6060).
// Build target: mvr_final_tests.
#include <cmath>
#include <cstdio>
#include "game/objects/FrozenIce.h"
#include "game/objects/GrowingVine.h"
#include "game/objects/LoopHandler.h"
#include "game/objects/LoopResetter.h"
#include "game/objects/SkyExit.h"
#include "game/objects/YoshiEgg.h"
#include "game/player/Costume.h"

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

    // Sky stages (SkyExit.h SkyStage, v7.8 FUN_0067d2b0 / GameStateEnterSky / GameStateSkyIntro [C]).
    CHECK(SkyStage::shouldEnter(true, 31.0f, true), "Sky: Up on a vine with the box top above y 32 enters the sky stage");
    CHECK(!SkyStage::shouldEnter(true, 32.0f, true), "Sky: at y 32 not yet (top < 0x20)");
    CHECK(!SkyStage::shouldEnter(false, 10.0f, true), "Sky: needs Up held");
    CHECK(!SkyStage::shouldEnter(true, 10.0f, false), "Sky: needs a SkyStageName");
    CHECK(SkyStage::sideX(100, false) == 94 && SkyStage::sideX(100, true) == 106, "Sky: EnterSky keeps Mario 6 px beside the vine");
    CHECK(SkyStage::kEnterTicks == 60 && SkyStage::kEntranceSky == 3 && SkyStage::kVineItem == 2017, "Sky: opens at tick 0x3c; sky stages are EntranceType 3 with vine 0x7e1");
    CHECK(SkyStage::kClimbVy == -1.0f && SkyStage::kRiderY == 15.0f, "Sky: intro climb vy -1 from vine y + 15");
    CHECK(SkyStage::introClimbing(199) && !SkyStage::introClimbing(200), "Sky: climbs by himself until tick 200");
    CHECK(!SkyStage::introDone(223) && SkyStage::introDone(224), "Sky: the stage plays on from tick 0xe0");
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

static void egg() {
    YoshiEgg e(40, 100);
    bool hatched = false;
    int at = 0;
    for (int i = 1; i <= 100 && !hatched; ++i) { hatched = e.tick(); at = i; }
    CHECK(hatched && at == 42 && e.hatched(), "Yoshi Egg hatches at tick 42 (confirmed)");
    YoshiEgg h(0, 100);
    for (int i = 0; i < 29; ++i) h.tick();
    CHECK(h.y() == 100, "no hop before tick 30");
    h.tick();
    h.tick();
    CHECK(h.y() < 100, "hops after tick 30");
    CHECK(!e.tick(), "a hatched egg does nothing");
}

static void costumes() {
    // Costume items 2801 + N (rule in Costume.h): the five ids still counted missing in real levels.
    const struct { int type, costume; } c[] = {{2811, 10}, {2812, 11}, {2822, 21}, {2908, 107}, {2959, 158}};
    for (const auto& k : c) {
        CHECK(costume::isCostumeItem(k.type), "costume item id is recognised");
        CHECK(costume::specificCostume(k.type) == k.costume, "costume number = type - 2801");
    }
}

int main() {
    vine();
    skyExit();
    ice();
    resetter();
    egg();
    costumes();
    std::printf(failures ? "\n%d FAILED\n" : "\nall passed\n", failures);
    return failures ? 1 : 0;
}
