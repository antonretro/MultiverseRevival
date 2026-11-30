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
    std::printf(fails ? "door key tests FAILED\n" : "door key tests OK\n");
    return fails ? 1 : 0;
}
