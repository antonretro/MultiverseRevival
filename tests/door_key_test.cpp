#include <cmath>
#include <cstdio>
#include "game/objects/DoorKey.h"
using namespace mvr;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)
int main() {
    // A key hops for 16 ticks, then travels 60 ticks and arrives exactly on the 76th tick.
    KeyFlight k(100, 200, 300, 120, 7, 0);
    int arrivedAt = -1;
    for (int i = 0; i < 100 && arrivedAt < 0; ++i) if (k.tick()) arrivedAt = i + 1;
    CHECK(arrivedAt == 76);
    CHECK(std::fabs(k.x() - 300) < 0.01f && std::fabs(k.y() - 120) < 0.01f);
    CHECK(!k.tick());  // nothing after arrival

    // The hop goes up first (vy -4.0, +0.33 per tick).
    KeyFlight h(0, 100, 50, 100, 1, 0);
    h.tick();
    CHECK(h.y() < 100.0f);

    // Two keys, two door pairs: each reports its own pair; one key at a time arrives independently.
    KeyFlight a(0, 0, 100, 0, 1, 0), b(0, 0, 200, 0, 2, 0);
    for (int i = 0; i < 30; ++i) a.tick();
    bool ra = false, rb = false;
    for (int i = 0; i < 100; ++i) { if (a.tick()) ra = true; if (b.tick()) rb = true; }
    CHECK(ra && rb && a.pair() == 1 && b.pair() == 2 && b.age() == 76);

    // Key sprite frames follow the stage tick % 0x48.
    CHECK(KeyFlight::spriteFrame(0) == 22 && KeyFlight::spriteFrame(0x2f) == 22 && KeyFlight::spriteFrame(0x30) == 23);
    CHECK(KeyFlight::spriteFrame(0x38) == 24 && KeyFlight::spriteFrame(0x40) == 25 && KeyFlight::spriteFrame(0x48) == 22);
    // Demo 2.1 key to Mario: stands 2 ticks, then the same 76-tick flight, ending on the moved target.
    KeyFlight p = KeyFlight::toPlayer(50, 100, 200, 100, 0);
    CHECK(p.toPlayer());
    p.tick(); p.tick();
    CHECK(p.age() == 0 && std::fabs(p.y() - 100) < 0.01f);  // still standing (state 0x29)
    int pAt = -1;
    for (int i = 0; i < 100 && pAt < 0; ++i) {
        p.retarget(200.0f + i, 90.0f);  // Mario walks on: the target is read every tick
        if (p.tick()) pAt = i + 1;
    }
    CHECK(pAt == 76 && std::fabs(p.y() - 90) < 0.01f && std::fabs(p.x() - (200.0f + 75)) < 0.01f);

    // Held keys follow (FUN_004bf5e0): standing still, the key is on Mario's spot; walking, it trails 10 points back.
    KeyTrail t;
    float kx = 0, ky = 0;
    CHECK(!t.keyAt(0, kx, ky));
    t.tick(100, 200, 1, false);
    CHECK(t.keyAt(0, kx, ky) && kx == 100 && ky == 200);
    for (int i = 1; i <= 30; ++i) t.tick(100.0f + i, 200, 1, false);
    CHECK(t.keyAt(0, kx, ky) && kx == 130 - KeyTrail::kLag);
    for (int i = 1; i <= 30; ++i) t.tick(130.0f + i, 200, 2, false);  // two keys: the second trails the first
    float k2x = 0, k2y = 0;
    CHECK(t.keyAt(0, kx, ky) && t.keyAt(1, k2x, k2y) && kx == 160 - KeyTrail::kLag && k2x == 160 - 2 * KeyTrail::kLag);
    // Resting on the ground it hops: vy -2.0, +0.3 per tick, back down to 0.
    t.tick(160, 200, 2, true);
    float minBob = 0;
    bool back = false;
    for (int i = 0; i < 20; ++i) {
        t.tick(160, 200, 2, false);
        minBob = std::fmin(minBob, t.bob());
        if (minBob < 0 && t.bob() == 0.0f) back = true;
    }
    CHECK(minBob < -5.0f && minBob > -8.0f && back);
    std::printf(fails ? "door key tests FAILED\n" : "door key tests OK\n");
    return fails ? 1 : 0;
}
