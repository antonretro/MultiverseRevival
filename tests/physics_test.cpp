// Mario movement against the original's rules (v5.22 ControllableObject jump / fall states, PhysicalProperties).
// Run: build/mvr_physics_tests   (no data needed). Prints the measured jump heights.
#include <cmath>
#include <cstdio>
#include "game/player/Player.h"

using namespace mvr;

static int failures = 0;
#define CHECK(cond, what)                                                                    \
    do {                                                                                     \
        if (cond) std::printf("ok:   %s\n", what);                                           \
        else { std::printf("FAIL: %s (%s:%d)\n", what, __FILE__, __LINE__); ++failures; }      \
    } while (0)

// Flat floor: row 20 and below solid (floor top at y = 320).
static TileCollision floorAt(int, int ty) { return ty >= 20 ? TileCollision::Solid : TileCollision::None; }

struct Result { float peak = 0; int airTicks = 0; float distance = 0; };

// Gets up to speed for `runUp` ticks, then presses jump and holds it for `holdTicks` ticks (keeps moving).
static Result jump(bool right, bool run, int runUp, int holdTicks) {
    Player p;
    p.spawn(100, 320);
    PlayerInput in;
    in.right = right;
    in.run = run;
    for (int i = 0; i < 2; ++i) p.tick(in, floorAt, 0.33f);  // settle on the floor
    for (int i = 0; i < runUp; ++i) p.tick(in, floorAt, 0.33f);
    const float startX = p.x();
    Result r;
    float top = p.y();
    for (int t = 0; t < 400; ++t) {
        in.jump = t < holdTicks;
        p.tick(in, floorAt, 0.33f);
        top = std::min(top, p.y());
        if (t > 2 && p.onGround()) { r.airTicks = t + 1; break; }
    }
    r.peak = 320 - top;
    r.distance = p.x() - startX;
    return r;
}

int main() {
    const Result tap = jump(false, false, 0, 3);
    const Result stand = jump(false, false, 0, 60);
    const Result walk = jump(true, false, 60, 60);
    const Result runJ = jump(true, true, 90, 60);
    std::printf("tap     peak %.1f px (%.2f tiles), %d ticks in the air\n", tap.peak, tap.peak / 16, tap.airTicks);
    std::printf("standing peak %.1f px (%.2f tiles), %d ticks\n", stand.peak, stand.peak / 16, stand.airTicks);
    std::printf("walking peak %.1f px (%.2f tiles), %d ticks, %.0f px forward\n", walk.peak, walk.peak / 16, walk.airTicks, walk.distance);
    std::printf("running peak %.1f px (%.2f tiles), %d ticks, %.0f px forward\n", runJ.peak, runJ.peak / 16, runJ.airTicks, runJ.distance);

    // Expected from the original's rules, worked by hand: start -4 (-4.25 walking, -4.5 running), move first then
    // gravity 0.375*0.33 while in the jump state (at most 33 ticks), then 0.33.
    CHECK(stand.peak > 64 && stand.peak < 69, "Standing full jump peaks just over 4 tiles (clears a 4-block wall)");
    CHECK(walk.peak > 73 && walk.peak < 77, "Walking jump peaks about 4.7 tiles");
    CHECK(runJ.peak > 81 && runJ.peak < 86, "Running jump peaks about 5.2 tiles");
    CHECK(tap.peak > 14 && tap.peak < 24, "A tap gives a small hop (about 1 tile): release halves the speed and full gravity takes over");
    CHECK(runJ.distance > walk.distance, "Running jumps go further than walking jumps");

    // PhysicsMode (Demo 2.1 005d80a0 / 005dbb70 / 005e42d0).
    auto runThenTurn = [](Player::PhysicsMode m, bool& skidded, int& stopTicks) {
        Player p;
        p.setPhysicsMode(m);
        p.spawn(100, 320);
        PlayerInput in;
        in.right = true; in.run = true;
        for (int i = 0; i < 80; ++i) p.tick(in, floorAt, 0.33f);
        in = {}; in.left = true;
        skidded = false; stopTicks = 0;
        while (p.vx() > 0 && stopTicks < 200) { p.tick(in, floorAt, 0.33f); skidded |= p.skidding(); ++stopTicks; }
    };
    bool sk1, sk3; int t1, t3;
    runThenTurn(Player::PhysicsMode::Classic, sk1, t1);
    runThenTurn(Player::PhysicsMode::SMB3, sk3, t3);
    CHECK(sk1 && sk3, "Turning at run speed skids in both modes");
    CHECK(t3 > t1, "SMB3 skids longer (AccelSkid x 0.6)");
    auto coast = [](Player::PhysicsMode m) {
        Player p;
        p.setPhysicsMode(m);
        p.spawn(100, 320);
        PlayerInput in;
        in.right = true;
        for (int i = 0; i < 60; ++i) p.tick(in, floorAt, 0.33f);
        in = {};
        int n = 0;
        while (p.vx() > 0 && n < 200) { p.tick(in, floorAt, 0.33f); ++n; }
        return n;
    };
    CHECK(std::abs(coast(Player::PhysicsMode::Classic) - 30) <= 1, "Classic coasts to a stop from walk speed in 30 ticks (1.5 / 0.05)");
    CHECK(std::abs(coast(Player::PhysicsMode::SMB3) - 42) <= 1, "SMB3 coasts longer (DecelWalk x 0.725 -> 42 ticks)");
    {
        Player slow;
        slow.setPhysicsMode(Player::PhysicsMode::Classic);
        slow.spawn(100, 320);
        PlayerInput in;
        in.right = true;
        for (int i = 0; i < 12; ++i) slow.tick(in, floorAt, 0.33f);  // |vx| = 0.6 < 1.0
        in = {}; in.left = true;
        slow.tick(in, floorAt, 0.33f);
        CHECK(!slow.skidding() && slow.facing() < 0, "Turning below |vx| 1.0 is no skid, just a turn");
    }
    const Result classicAir = jump(true, false, 40, 40);
    Result smwAir;
    {
        Player p;
        p.setPhysicsMode(Player::PhysicsMode::SMW);
        p.spawn(100, 320);
        PlayerInput in;
        for (int i = 0; i < 2; ++i) p.tick(in, floorAt, 0.33f);
        in.jump = true;
        p.tick(in, floorAt, 0.33f);
        in.right = true;  // standing jump, then push right in the air
        const float x0 = p.x();
        for (int i = 0; i < 40 && !p.onGround(); ++i) p.tick(in, floorAt, 0.33f);
        smwAir.distance = p.x() - x0;
    }
    {
        Player p;
        p.spawn(100, 320);
        PlayerInput in;
        for (int i = 0; i < 2; ++i) p.tick(in, floorAt, 0.33f);
        in.jump = true;
        p.tick(in, floorAt, 0.33f);
        in.right = true;
        const float x0 = p.x();
        for (int i = 0; i < 40 && !p.onGround(); ++i) p.tick(in, floorAt, 0.33f);
        CHECK(smwAir.distance > (p.x() - x0) * 1.3f, "SMW air control is 1.5x stronger");
    }
    (void)classicAir;
    std::printf(failures ? "%d check(s) FAILED\n" : "all checks passed\n", failures);
    return failures ? 1 : 0;
}
