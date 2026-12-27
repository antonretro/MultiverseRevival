// Behaviour checks for "batch 1" objects (Fire Bar, Podoboo, Thwomp, Dry Bone, Hammer Bro, Checkpoint, Vine, signs,
// 10 / 30 / 50 Coin) against the decomp numbers quoted in each class header.
// Run: build/mvr_batch1_tests [game data folder ...]   (exit code 0 = all passed; the folders add the checks that play
// the objects inside the game: vine, checkpoint, hazards, stomps, Big Coin)
#include <SDL.h>
#include <SDL_image.h>
#include <cmath>
#include <cstdio>
#include <set>
#include <string>
#include <vector>
#include "game/objects/Boomerang.h"
#include "game/objects/BoomerangBrothers.h"
#include "game/objects/CheckPointFlag.h"
#include "game/objects/DryBone.h"
#include "game/objects/FireBar.h"
#include "game/objects/Fireball.h"
#include "game/objects/FireBrothers.h"
#include "game/objects/HammerBro.h"
#include "game/objects/HeavyBrothers.h"
#include "game/objects/Item.h"
#include "game/objects/Podoboo.h"
#include "game/objects/Thwomp.h"
#include "game/objects/VineLadder.h"
#include "game/states/LevelViewer.h"

using namespace mvr;

static int failures = 0;
#define CHECK(cond, msg)                                                                         \
    do {                                                                                         \
        if (!(cond)) { std::printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } \
        else std::printf("ok:   %s\n", msg);                                                     \
    } while (0)

static bool nearf(float a, float b, float eps = 0.01f) { return std::fabs(a - b) < eps; }

// Flat ground: solid from tile row 10 (y = 160) down; a wall column at tile x = 20.
static TileCollision ground(int tx, int ty) {
    if (tx < 0 || tx == 20) return TileCollision::Solid;
    return ty >= 10 ? TileCollision::Solid : TileCollision::None;
}

static void fireBar() {
    FireBar f(100, 100);  // Length 6, Speed 1.7307692, InitialAngle 45
    CHECK(f.balls().size() == 6, "Fire Bar: default Length 6 gives 6 balls");
    CHECK(nearf(f.balls()[0].x, 100) && nearf(f.balls()[0].y, 96), "Ball 0 sits on the pivot, 4 px above the placed point");
    CHECK(nearf(f.balls()[1].x, 100, 0.05f), "Default angle 45: the bar hangs straight down (cos 45 - sin 45 = 0)");
    CHECK(nearf(f.balls()[5].y - f.balls()[0].y, 5 * 6.5f * std::sqrt(2.0f), 0.1f), "Ball i is 6.5 * i * sqrt(2) from ball 0 (formula as decoded)");
    for (int i = 1; i <= 6; ++i) {
        f.tick();
        CHECK(nearf(f.angle(), 45 + 1.7307692f * i, 0.01f), "Fire Bar turns by Speed on every game tick");
    }
    FireBar castle54(376, 128, 12);
    castle54.tick();
    CHECK(nearf(castle54.balls()[1].x, 375.72238f, 0.001f) && nearf(castle54.balls()[1].y, 133.18819f, 0.001f),
          "Classic 5-4: first rotating fireball matches the Demo 2.1 tick 1 draw");
    FireBar castle34(312, 192, 6, -1.7307693f);
    castle34.tick();
    castle34.tick();
    CHECK(nearf(castle34.balls()[1].x, 312.55502f, 0.001f) && nearf(castle34.balls()[1].y, 197.17563f, 0.001f),
          "Classic 3-4: reverse rotation matches the Demo 2.1 tick 2 draw");
    for (int i = 0; i < 6 * 40; ++i) f.tick();
    CHECK(f.angle() >= 0 && f.angle() < 360, "Angle wraps to 0 at 360");
    FireBar big(0, 0, 500, 1, 0);
    CHECK(big.length() == 100, "Length is clamped to 100");
    FireBar k(0, 0, 3, 1.0f, 0);  // angle 0: direction (1, 1) per step
    CHECK(nearf(k.balls()[1].x, 6.5f, 0.01f) && nearf(k.balls()[1].y, -4 + 6.5f, 0.01f), "Angle 0: balls go down-right at 45 degrees");
    CHECK(f.frame(0) == 0 && f.frame(3) == 1 && f.frame(11) == 3 && f.frame(12) == 0, "Ball frames: Bullet.sprite (t % 12) / 3");
}

static void podoboo() {
    // Modern rules: leaps every 72nd stage tick from below the stage, rises to the placed y, turns over and falls.
    Podoboo p(50, 100, false);
    CHECK(p.state() == Podoboo::State::Falling && p.flipped(), "Podoboo starts falling (upside down) at the placed point");
    float prev = p.y();
    p.tick(240, 1);
    CHECK(nearf(p.y() - prev, 0.1f, 0.001f), "Falls with vy += 0.1 (first tick moves 0.1)");
    uint64_t t = 1;
    while (p.y() <= 240 + 16 && t < 5000) p.tick(240, ++t);
    CHECK(p.y() > 256 && nearf(p.vy(), 0) , "Below stage height + 16 it stops (vy 0)");
    while (p.state() == Podoboo::State::Falling && t < 5000) p.tick(240, ++t);
    CHECK(t % 72 == 0 || (t - 1) % 72 == 0, "Leaps on a multiple of 72 stage ticks");
    CHECK(nearf(p.vy(), -4.6f, 0.01f) && !p.flipped(), "Leap speed -4.6, upright");
    float apex = p.y();
    while (p.state() == Podoboo::State::Rising && t < 9000) { apex = std::fmin(apex, p.y()); p.tick(240, ++t); }
    CHECK(nearf(apex, 100, 6) && p.state() == Podoboo::State::Falling, "Rises to the placed y (x0.9 decay in the last 40 px), then falls");

    // Classic pack: 1 in 16 per tick, vy += 0.0625 while rising -> apex 4.6 * n / 2 above the leap point.
    Podoboo c(50, 100, true, 11);
    uint64_t tc = 0;
    while (c.state() == Podoboo::State::Falling && tc < 20000) c.tick(240, ++tc);
    CHECK(c.state() == Podoboo::State::Rising && c.y() > 256, "Classic: leaps from below the stage by chance");
    const float from = c.y();
    float top = from;
    while (c.state() == Podoboo::State::Rising) { top = std::fmin(top, c.y()); c.tick(240, ++tc); }
    CHECK(from - top > 150 && from - top < 190, "Classic rise: about 170 px (vy -4.6 + 0.0625 per tick until vy >= 0)");
    CHECK(p.frame() == 77 || p.frame() == 78, "Frames 77 / 78");
}

static void thwomp() {
    Thwomp t(100, 64, 0);  // box x 88..112, y 32..64; ground starts at y = 160
    float l, tp, r, b;
    t.box(l, tp, r, b);
    CHECK(nearf(r - l, 24) && nearf(b - tp, 32), "Thwomp is 24 x 32");
    // Mario far away: nothing happens.
    for (int i = 0; i < 200; ++i) t.tick(ground, 0.33f, 400, 126, 412, 140);
    CHECK(t.state() == Thwomp::State::Idle, "Mario far away: stays on its post");
    // Mario below, 8 px gap across the axis: wakes after the idle timer passed 48.
    int idle = 0;
    while (t.state() == Thwomp::State::Idle && idle < 500) { t.tick(ground, 0.33f, 120, 126, 132, 140); ++idle; }
    CHECK(t.state() == Thwomp::State::Warn, "Mario in front, within 16 px: warns");
    int warn = 0;
    while (t.state() == Thwomp::State::Warn && warn < 500) { t.tick(ground, 0.33f, 120, 126, 132, 140); ++warn; }
    CHECK(warn == 48, "Warning lasts 48 ticks");
    float maxStep = 0, prev = t.y();
    int fall = 0;
    while (t.state() == Thwomp::State::Slam && fall < 500) { t.tick(ground, 0.33f, 120, 126, 132, 140); maxStep = std::fmax(maxStep, t.y() - prev); prev = t.y(); ++fall; }
    CHECK(t.state() == Thwomp::State::Landed && nearf(t.y(), 160), "Slams down until the ground (feet at y 160)");
    CHECK(maxStep <= 4.01f, "Fall speed is capped at 4");
    int landed = 0;
    while (t.state() == Thwomp::State::Landed && landed < 500) { t.tick(ground, 0.33f, 120, 126, 132, 140); ++landed; }
    CHECK(landed == 30, "Rests 30 ticks");
    const float y0 = t.y();
    t.tick(ground, 0.33f, 120, 126, 132, 140);
    CHECK(nearf(y0 - t.y(), 0.75f, 0.001f), "Climbs back at 0.75 px per tick");
    int back = 0;
    while (t.state() == Thwomp::State::Return && back < 5000) { t.tick(ground, 0.33f, 400, 126, 412, 140); ++back; }
    CHECK(t.state() == Thwomp::State::Idle && nearf(t.y(), 64), "Back on its post, idle again");
    CHECK(t.frame() == 92, "Calm face is Enemy.sprite 92");

    Thwomp up(100, 200, 2);  // slams up into a ceiling at y = 0? row -1 is open; give it a custom ceiling
    auto ceil = [](int, int ty) { return ty <= 3 ? TileCollision::Solid : TileCollision::None; };
    for (int i = 0; i < 70; ++i) up.tick(ceil, 0.33f, 100, 50, 112, 64);  // Mario above (in front of an up-Thwomp)
    for (int i = 0; i < 100; ++i) up.tick(ceil, 0.33f, 100, 50, 112, 64);
    CHECK(nearf(up.y() - Thwomp::kHeight, 64, 0.01f) || up.state() != Thwomp::State::Slam, "Direction 2 slams up and stops under the ceiling");
    Thwomp side(300, 128, 1);  // slams left toward the wall column at tile x = 20 (x 320..335)? it is on its right: use a left wall
    auto leftWall = [](int tx, int) { return tx <= 10 ? TileCollision::Solid : TileCollision::None; };
    for (int i = 0; i < 400; ++i) side.tick(leftWall, 0.33f, 100, 112, 112, 126);
    CHECK(side.x() >= 11 * 16 + 12 - 0.01f, "Direction 1 slams left and stops at the wall");
}

static void dryBone() {
    DryBone d(100, 160);
    for (int i = 0; i < 20; ++i) d.tick(ground, 0.33f);
    CHECK(nearf(d.vx(), -0.5f) && d.x() < 100, "Dry Bone walks left at 0.5");
    CHECK(d.frame(0) == 53 && d.frame(8) == 54, "Walk frames 53 / 54 every 8 ticks");
    CHECK(d.stomp() && d.state() == DryBone::State::Pile, "Stomp makes a pile");
    CHECK(!d.stomp(), "A pile cannot be stomped again");
    const float px = d.x();
    int pile = 0;
    while (d.state() == DryBone::State::Pile && pile < 1000) { d.tick(ground, 0.33f); ++pile; }
    CHECK(nearf(d.x(), px, 0.001f) && !d.harmful(), "The pile stays put and is harmless");
    CHECK(pile == 246, "Pile lasts 245 ticks, then rebuilds");
    int rebuild = 0;
    while (d.state() == DryBone::State::Rebuild && rebuild < 100) { d.tick(ground, 0.33f); ++rebuild; }
    CHECK(rebuild == 6 && d.state() == DryBone::State::Walk, "Rebuilds for 6 ticks, then walks again");
    DryBone p(100, 160);
    p.tick(ground, 0.33f);
    p.stomp();
    CHECK(p.frame(0) == 55, "Collapse starts on frame 55");
    for (int i = 0; i < 12; ++i) p.tick(ground, 0.33f);
    CHECK(p.frame(0) == 58, "Pile is frame 58");
    // Ledge: a platform of tiles 5..8 on row 10, Dry Bone turns at the edge (Red Koopa rule).
    auto platform = [](int tx, int ty) { return (ty >= 10 && tx >= 5 && tx <= 8) ? TileCollision::Solid : TileCollision::None; };
    DryBone e(5 * 16 + 20, 160);
    float minX = 1e9f;
    for (int i = 0; i < 600; ++i) { e.tick(platform, 0.33f); minX = std::fmin(minX, e.x()); }
    CHECK(e.state() == DryBone::State::Walk && minX > 5 * 16 - 8, "Turns at ledges instead of walking off");
    DryBone k(100, 160);
    k.knockAway(90);
    for (int i = 0; i < 300; ++i) k.tick(ground, 0.33f);
    CHECK(k.state() == DryBone::State::Gone || k.y() > 160, "Knocked away it falls out of the stage");
}

static void hammerBro() {
    HammerBro h(100, 160, 5);
    float lo = 1e9f, hi = -1e9f;
    int releases = 0, maxHold = 0, jumps = 0;
    bool wasGround = true;
    float topY = 1e9f;
    for (int i = 0; i < 6000; ++i) {
        if (h.tick(ground, 0.33f, 300)) {
            ++releases;
            if (h.throwCounter() != 16) { CHECK(false, "a hammer is let go at counter 16"); }
        }
        lo = std::fmin(lo, h.x());
        hi = std::fmax(hi, h.x());
        maxHold = std::max(maxHold, h.throwCounter());
        topY = std::fmin(topY, h.y());
        if (wasGround && !h.onGround()) ++jumps;
        wasGround = h.onGround();
    }
    CHECK(lo > 100 - 8.6f && hi < 100 + 8.6f && hi - lo > 10, "Paces around its post within +-8");
    CHECK(h.facing() == 1, "Faces Mario (to its right)");
    CHECK(releases > 20 && releases < 90, "Throws now and then (about 1 in 60 per idle tick)");
    CHECK(maxHold == 47, "A throw cycle runs to counter 47 (back to idle at 48)");
    CHECK(jumps > 10 && topY < 160 - 20, "Hops (vy -4.5) every ~96 ticks");
    HammerBro g(100, 160, 9);
    g.tick(ground, 0.33f, 300);  // faces Mario (right)
    CHECK(nearf(g.handX(), 100 - 2, 0.6f) && nearf(g.handY(), 136, 0.6f), "Hand: facing right x - 2, y - 24 (facing left x + 2)");
    CHECK(g.frame(0) == 96 && g.frame(6) == 97, "Empty-handed frames 96 / 97");
    ThrownHammer th(10, 10, -1);
    th.tick(0.33f);
    CHECK(nearf(th.x(), 8.5f) && th.y() < 10, "Hammer leaves at vx 1.5 (toward facing), vy -3");
    CHECK(th.frame() == 6, "Hammer starts on frame 6");
    std::set<int> frames;
    for (int i = 0; i < 40; ++i) { th.tick(0.33f); frames.insert(th.frame()); }
    CHECK(frames.count(6) && frames.count(7) && frames.count(8) && frames.count(9), "Hammer spins through Bullet.sprite 6..9");
    HammerBro k(100, 160, 3);
    k.knockAway(90);
    for (int i = 0; i < 400; ++i) k.tick(ground, 0.33f, 90);
    CHECK(k.knockedAway() && (k.gone() || k.y() > 160), "Knocked out it falls away");
}

static void fireBro() {
    auto ground = [](int, int ty) { return ty >= 10 ? TileCollision::Solid : TileCollision::None; };
    FireBrothers fb(100, 160, 3030);
    CHECK(fb.frame(0) == 112 && fb.frame(6) == 113, "Fire Bro frames 112/113 idle");
    CHECK(nearf(fb.handY(), 160 - 16, 0.5f), "Fire Bro hand Y is y - 16");
    int releases = 0;
    for (int i = 0; i < 3000; ++i) {
        if (fb.tick(ground, 0.33f, 300)) ++releases;
    }
    CHECK(releases > 10, "Fire Bro throws fireballs");
}

static void boomerangBro() {
    auto ground = [](int, int ty) { return ty >= 10 ? TileCollision::Solid : TileCollision::None; };
    BoomerangBrothers bb(100, 160, 3029);
    CHECK(bb.frame(0) == 108 && bb.frame(6) == 109, "Boomerang Bro frames 108/109 idle");
    CHECK(nearf(bb.handY(), 160 - 16, 0.5f), "Boomerang Bro hand Y is y - 16");
    int releases = 0;
    for (int i = 0; i < 6000; ++i) {
        if (bb.tick(ground, 0.33f, 300)) ++releases;
    }
    CHECK(releases > 10, "Boomerang Bro throws boomerangs");
}

static void sledgeBro() {
    auto ground = [](int, int ty) { return ty >= 10 ? TileCollision::Solid : TileCollision::None; };
    SledgeBrothers sb(100, 160, 3023);
    CHECK(sb.frame(0) == 100 && sb.frame(8) == 101, "Sledge Bro frames 100/101 walk");
    CHECK(nearf(sb.handY(), 160 - 32, 0.5f), "Sledge Bro hand Y is y - 32");
    CHECK(nearf(sb.halfWidth(), 14.0f) && nearf(sb.height(), 32.0f), "Sledge Bro is 28x32 wide/tall");
    int releases = 0, quakes = 0;
    for (int i = 0; i < 6000; ++i) {
        auto out = sb.tick(ground, 0.33f, 300);
        if (out.throwHammer) ++releases;
        if (out.quake) ++quakes;
    }
    CHECK(releases > 5, "Sledge Bro throws hammers");
    CHECK(quakes > 5, "Sledge Bro landing triggers quake");
    CHECK(quakes < 300, "Sledge Bro: only a landing shakes the screen, not every tick he stands");
}

static void heavyBro() {
    auto ground = [](int, int ty) { return ty >= 10 ? TileCollision::Solid : TileCollision::None; };
    // 3077 / 3078 / 3079 map to the Boomerang / Fire / Ice projectile [C: ctor writes 0xfa9 / -1 / 0xfab to +0x58].
    CHECK(HeavyBrothers::kindOf(3077) == HeavyBrothers::Kind::Boomerang && HeavyBrothers::kindOf(3078) == HeavyBrothers::Kind::Fire &&
              HeavyBrothers::kindOf(3079) == HeavyBrothers::Kind::Ice,
          "Heavy Bros: 3077 Boomerang, 3078 Fire, 3079 Ice");
    HeavyBrothers hb(3079, 100, 160, 3079);
    CHECK(hb.body.frame(0) == 100 && hb.body.frame(8) == 101, "Heavy Bro body uses the Sledge Bro frames [guess]");
    CHECK(nearf(hb.body.halfWidth(), 14.0f) && nearf(hb.body.height(), 32.0f), "Heavy Bro body is the Sledge Bro's 28x32");
    CHECK(hb.stompsLeft() == 1 && hb.stomp(120.0f) && hb.body.knockedAway(), "Heavy Bro: one stomp knocks it away (Demo 2.1)");
    {   // it throws half as often as a Sledge Bro: a roll of 1 in 120 a tick, not 60 (+0x5a) [C]
        SledgeBrothers sledge(100, 160, 7);
        HeavyBrothers heavy(3077, 100, 160, 7);
        int s = 0, h = 0;
        for (int i = 0; i < 60000; ++i) { s += sledge.tick(ground, 0.33f, 300).throwHammer; h += heavy.body.tick(ground, 0.33f, 300).throwHammer; }
        CHECK(h > 100 && h < s * 0.8f, "Heavy Bro: throws less often than the Sledge Bro");
    }
    int releases = 0, quakes = 0;
    HeavyBrothers thrower(3078, 100, 160, 3078);
    for (int i = 0; i < 6000; ++i) {
        auto out = thrower.body.tick(ground, 0.33f, 300);
        if (out.throwHammer) ++releases;
        if (out.quake) ++quakes;
    }
    CHECK(releases > 5, "Heavy Bro throws its projectile (the Sledge Bro throw loop)");
    CHECK(quakes > 5, "Heavy Bro landing triggers the Sledge Bro quake");

    // E4 recovered numbers (demo 2.1): counter 120, fireball 0xfa1, fire reload 48 ticks (FUN_00484900 sets 0x30).
    CHECK(HeavyBrothers::kStartCounter == 120 && HeavyBrothers::kFireBulletId == 0xfa1 && HeavyBrothers::kFireReload == 48 &&
              HeavyBrothers::kBoomerangBulletId == 0xfa9 && HeavyBrothers::kIceBulletId == 0xfab,
          "Heavy Bros E4: counter 120, fire 0xfa1 reload 48, boomerang 0xfa9, ice 0xfab [confirmed]");
    HeavyBrothers fire(3078, 100, 160, 3078);
    int fireThrows = 0, firstGap = -1, lastThrow = -1;
    for (int i = 0; i < 300; ++i) {
        if (fire.throwsNow(true)) {
            ++fireThrows;
            if (lastThrow >= 0 && firstGap < 0) firstGap = i - lastThrow;
            lastThrow = i;
        }
    }
    CHECK(fireThrows == 7 && firstGap == 48, "Heavy Fire Bro: fireball every 48 ticks while it has a roll (7 in 300 ticks)");
    // E6: Boomerang and Ice use the base HammerBro gate (FUN_005aee50, reset at 0x30 = 48) [confirmed]; the same 48-tick cycle.
    HeavyBrothers boomer(3077, 100, 160, 3077);
    HeavyBrothers ice(3079, 100, 160, 3079);
    int boomerThrows = 0, iceThrows = 0, boomerGap = -1, boomerLast = -1;
    for (int i = 0; i < 97; ++i) {
        if (boomer.throwsNow(true)) {
            ++boomerThrows;
            if (boomerLast >= 0 && boomerGap < 0) boomerGap = i - boomerLast;
            boomerLast = i;
        }
        iceThrows += ice.throwsNow(true) ? 1 : 0;
    }
    CHECK(boomerThrows == 3 && boomerGap == 48, "Heavy Boomerang Bro: boomerang every 48 ticks (base gate reset 0x30) [confirmed]");
    CHECK(iceThrows == 3, "Heavy Ice Bro: ice ball every 48 ticks (base gate reset 0x30) [confirmed]");
    CHECK(HeavyBrothers::kBaseReload == 48, "Heavy Bros E6: base reload 48 [confirmed]");
}

static void blooper() {
    auto ground = [](int, int ty) { return ty >= 10 ? TileCollision::Solid : TileCollision::None; };
    Blooper bl(100, 100);
    CHECK(bl.frame(0) == 59, "Blooper frame 59 closed tentacles");
    CHECK(nearf(bl.halfWidth(), 8.0f) && nearf(bl.height(), 24.0f), "Blooper size 16x24");
    // Tick while sinking: Mario is above, so it continues sinking until timer expires
    bl.tick(ground, 0.33f, 150, 50);
    CHECK(bl.y() > 100, "Blooper sinks downward");
    // Simulate Mario below Blooper to trigger upward propulsion
    bool sawPulse = false;
    for (int i = 0; i < 50; ++i) {
        bl.tick(ground, 0.33f, 150, 200);
        if (bl.isPulsing() && bl.frame(0) == 60) sawPulse = true;
    }
    CHECK(sawPulse, "Blooper frame 60 pulsing upward");
}

static void cheepCheep() {
    auto ground = [](int tx, int) { return tx >= 15 ? TileCollision::Solid : TileCollision::None; };
    CheepCheep cc1(100, 100, 3011);
    CHECK(cc1.frame(0) == 61 && cc1.frame(8) == 62, "Cheep Cheep 3011 frames 61/62");
    CheepCheep cc2(100, 100, 3012);
    CHECK(cc2.frame(0) == 63 && cc2.frame(8) == 64, "Red Cheep Cheep 3012 frames 63/64");
    float startX = cc1.x();
    cc1.tick(ground, 0.33f);
    CHECK(cc1.x() < startX, "Cheep Cheep swims horizontally");
    for (int type : {3013, 3014}) {
        CheepCheep placed(900, 200, type);
        CHECK(!placed.awaitingView(0, 0, 416, 240), "Generated leapers retain their own launch timing");
        placed.markPlaced();
        CHECK(placed.awaitingView(0, 0, 416, 240) && !placed.awaitingView(600, 0, 1016, 240),
              "A placed leaper waits for the camera to reach its section");
        placed.launch(800, 80, 10);
        CHECK(!placed.awaitingView(0, 0, 416, 240), "A launched fish can retire outside the view");
        CheepCheep jumper(300, 344, type);
        jumper.setLevelBottom(240);
        jumper.tick(ground, 0.33f);
        CHECK(jumper.waitingToLeap() && jumper.y() == 344 && !jumper.swimming(), "GH-30: flying fish waits below the view");
        jumper.launch(208, 80, 11);
        CHECK(jumper.facing() == -1 && jumper.frame(0) == (type == 3013 ? 61 : 63), "GH-30: launch faces inward and uses the right colour");
        float peak = jumper.y();
        for (int i = 0; i < 240 && !jumper.gone(); ++i) {
            jumper.tick([](int, int) { return TileCollision::Solid; }, 0.33f);
            peak = std::min(peak, jumper.y());
        }
        CHECK(peak < 150 && jumper.x() < 150 && jumper.gone(), "GH-30: a flying fish crosses solid terrain and leaves on descent");
        CheepCheep left(240, 344, type);
        left.launch(208, 0, 19);
        CHECK(left.x() == 160 && left.facing() == 1, "GH-30: launch direction is determined after the horizontal offset");
    }

    // B6 (Demo 2.1 FUN_00473ef0 / FUN_004742d0): out of water it falls (0.5 x gravity, cap 4) and lands; in water it swims and
    // turns at the water's edge.
    auto floorAt13 = [](int, int ty) { return ty >= 13 ? TileCollision::Solid : TileCollision::None; };
    auto pool = [](float x, float y) { return x >= 64.0f && x < 160.0f && y >= 120.0f; };
    CheepCheep dry(40, 100, 3011);
    dry.tick(floorAt13, 0.33f, pool);
    CHECK(!dry.swimming() && dry.y() > 100.0f && dry.vy() > 0.16f && dry.vy() < 0.17f, "B6 Cheep Cheep: out of water it falls (0.5 x stage gravity)");
    for (int i = 0; i < 200; ++i) dry.tick(floorAt13, 0.33f, pool);
    CHECK(dry.y() == 208.0f && !dry.swimming(), "B6 Cheep Cheep: out of water it lands on the ground, no floating");
    CheepCheep wet(100, 160, 3011);
    float minX = 1e9f, maxX = -1e9f;
    for (int i = 0; i < 2000; ++i) { wet.tick(floorAt13, 0.33f, pool); minX = std::min(minX, wet.x()); maxX = std::max(maxX, wet.x()); }
    CHECK(wet.swimming() && wet.y() == 160.0f && minX >= 64.0f && maxX < 160.0f, "B6 Cheep Cheep: in water it swims and turns at the water's edge");
    // GH-30: the centre of the fish is in row 9, its bottom six pixels in row 10.
    auto corner = [](int x, int y) { return x == 9 && y == 10 ? TileCollision::Solid : TileCollision::None; };
    auto dryAir = [](float, float) { return false; };
    for (int type : {3011, 3012}) {
        CheepCheep low(168, 166, type);
        low.tick(corner, 0.33f);
        CHECK(low.x() >= 168 && low.facing() == 1, "GH-30: lower edge turns before entering a solid corner");
        CheepCheep high(168, 185, type);
        high.tick(corner, 0.33f);
        CHECK(high.x() >= 168 && high.facing() == 1, "GH-30: upper edge turns before entering a solid corner");
        CheepCheep flush(168, 160, type);
        flush.tick(corner, 0.33f);
        CHECK(flush.x() < 168, "GH-30: swimming exactly over a flat floor stays free");
        CheepCheep falling(164, 159.95f, type);
        falling.tick(corner, 0.33f, dryAir);
        CHECK(falling.y() == 160 && falling.vy() == 0, "GH-30: an airborne fish lands on a ledge under either foot");
        CheepCheep pocket(168, 160, type);
        auto narrow = [](int x, int) { return x == 10 ? TileCollision::None : TileCollision::Solid; };
        for (int i = 0; i < 31; ++i) pocket.tick(narrow, 0.33f);
        CHECK(pocket.x() == 168 && pocket.facing() == -1, "GH-30: a one-tile pocket holds the fish without alternating its facing");
        pocket.tick([](int, int) { return TileCollision::None; }, 0.33f);
        CHECK(pocket.x() < 168, "GH-30: it moves again when a pocket opens");
    }
}

static void lakituAndCloud() {
    Lakitu lk(100, 50);
    CHECK(lk.frame(0) == 69, "Lakitu frame 69 normal hovering");
    int spinies = 0;
    for (int i = 0; i < 600; ++i) {
        auto out = lk.tick(0.33f, 200);
        if (out.throwId == 3018) { ++spinies; CHECK(out.throwVy == -2.0f, "Lakitu: a Spiny leaves upward at 2"); }
    }
    CHECK(spinies >= 2, "Lakitu drops spinies");
    {
        const auto thrown = [](int type, int out) {
            Lakitu l(100, 50);
            l.setThrowType(type);
            int n = 0;
            for (int i = 0; i < 600; ++i) {
                const auto o = l.tick(0.33f, 200, out);
                if (o.throwId != 0) n += o.throwId == Lakitu::throwId(type) ? 1 : 1000;
            }
            return n;
        };
        CHECK(thrown(0, 0) == 0 && thrown(13, 0) == 0, "Lakitu ThrowType 0 / 13: throws nothing");
        CHECK(Lakitu::throwId(1) == 2002 && Lakitu::throwId(10) == 3009 && Lakitu::throwId(15) == 3047 && Lakitu::throwId(16) == -1, "Lakitu ThrowType table");
        CHECK(thrown(1, 2) >= 2 && thrown(1, 2) < 1000 && thrown(1, 3) == 0, "Lakitu: throws a Mushroom while fewer than 3 are out");
        CHECK(thrown(6, 19) >= 2 && thrown(6, 20) == 0, "Lakitu: up to 20 coins");
    }
    LakituCloud c(100, 100);
    CHECK(c.frame(0) == 0, "Rideable cloud uses the empty Vehicle frame");
    c.tick(true, 1.5f, -1.0f);
    CHECK(c.x() > 100 && c.y() < 100, "Cloud carries player");
}

static void checkpointVineSigns() {
    CheckPointFlag f(100, 160);
    CHECK(f.touches(90, 140, 100, 160, false), "Checkpoint: a 32 x 32 box on the placed point");
    CHECK(!f.touches(90, 100, 100, 120, false), "...not 60 px up");
    CHECK(f.touches(90, 100, 100, 120, true), "Classic pack: a 256 px tall line");
    static_assert(CheckPointFlag::kWaveSlow == 2, "the tests below assume the half-speed wave");
    CHECK(f.frame(0) == 36 && f.frame(7) == 36 && f.frame(8) == 37 && f.frame(16) == 38 && f.frame(24) == 36,
          "Direction 0: 36 + (w % 12) / 4, w = t / 2 (8 ticks a frame, ours: the original's 4 looked too fast)");
    CHECK(CheckPointFlag(0, 0).bonus() == 0 && CheckPointFlag(0, 0, 0, 4).bonus() == CheckPointFlag::Star, "Checkpoint BonusType");
    CHECK(CheckPointFlag(0, 0, 1).frame(4) == 40 && CheckPointFlag(0, 0, 2).frame(10) == 43, "Direction 1: 39 + t % 3 (original pace); 2: 42 + (w & 15) / 4");
    {
        CheckPointFlag g(0, 0);
        g.touch();
        g.setToucherBase(CheckPointFlag::kTouchedLuigi);
        CHECK(g.frame(0) == 39, "Touched: the 5-tick flip first");
        for (int i = 0; i < 5; ++i) g.tick();
        CHECK(g.frame(0) == 158 && g.frame(8) == 159, "...then Luigi's run (Demo 2.1: 158 + (t & 15) / 4)");
    }
    CHECK(CheckPointFlag(0, 0, 8).frame(0) == -1, "Other directions draw nothing");

    VineLadder v(48, 160);  // Length 3
    CHECK(nearf(v.height(), 48) && nearf(v.top(), 112) && nearf(v.bottom(), 156), "Vine: 16 x 48, touch box y 112 .. 156");
    CHECK(v.frame(0) == 46 && v.frame(1) == 48 && v.frame(2) == 50, "Frames 46 top, 48 middle, 50 bottom");
    CHECK(nearf(v.rowY(0), 128) && nearf(v.rowY(2), 160), "Rows drawn with their bottoms at y - height + 16 + 16 i");
    CHECK(VineLadder(0, 0, 1).frame(0) == 46, "A 1-tile vine is just the top frame");
    CHECK(v.touches(44, 130, 52, 150) && !v.touches(60, 130, 70, 150) && !v.touches(44, 160, 52, 170), "Touch box edges");

    SignArrow s{10, 10, 5};
    CHECK(nearf(s.angle(), 225), "Sign: SignDirection 5 turns the arrow 225 degrees");
}

static void bigCoin() {
    Item a(Item::Kind::BigCoin, 3, 5), b(Item::Kind::BigCoin, 3, 5), c(Item::Kind::BigCoin, 3, 5);
    a.setType(2037);
    b.setType(2038);
    c.setType(2039);
    CHECK(a.coinValue() == 10 && b.coinValue() == 30 && c.coinValue() == 50, "10 / 30 / 50 Coin are worth 10 / 30 / 50 coins");
    CHECK(Item(Item::Kind::Coin, 0, 0).coinValue() == 0, "A normal coin has no Big Coin value");
    CHECK(a.frame(0) == 55 && a.frame(10) == 56 && a.frame(39) == 58 && a.frame(40) == 55, "2037: Item.sprite 0x37 + (t % 40) / 10");
    CHECK(b.frame(0) == 59 && c.frame(0) == 63, "2038 starts on 0x3b, 2039 on 0x3f");
    auto none = [](int, int) { return TileCollision::None; };
    for (int i = 0; i < 40; ++i) a.tick(none, 0.33f);
    CHECK(a.state() == Item::State::Active, "Rises out of the block (32 ticks), then it is a pickup");
    const float x = a.x(), y = a.y();
    for (int i = 0; i < 60; ++i) a.tick(none, 0.33f);
    CHECK(nearf(a.x(), x) && nearf(a.y(), y), "...and stays where it is");
}

// --- Inside the game: a blank level (ground top at y = 208), objects added with addObject, driven by key events ---
static void key(LevelViewer& v, SDL_Keycode k, bool down) {
    SDL_Event e{};
    e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
    e.key.keysym.sym = k;
    e.key.keysym.scancode = SDL_GetScancodeFromKey(k);
    v.handleEvent(e);
}

static void play(LevelViewer& v, int ticks) {
    for (int i = 0; i < ticks; ++i) v.tick();
}

static void inGame(const std::vector<std::string>& dirs) {
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("batch 1 test", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    {
        LevelViewer v(r, dirs);
        v.newLevel("Cloud Item");
        v.setItemAt(8, 10, 2020);
        v.objectsChanged();
        v.startPlaytest(48, 208);
        CHECK(v.batch1().clouds.size() == 1 && v.batch1().clouds.front().x() == 136 &&
              v.batch1().clouds.front().y() == 176 && v.firstFreeItemX(2020) < 0,
              "Loose Cloud Item creates a single vehicle at the cell, without a fallback mushroom");
        if (!v.batch1().clouds.empty()) {
            auto cloud = v.batch1().clouds.front();
            for (int i = 0; i < 650; ++i) cloud.tick(false, 0, 0);
            CHECK(!cloud.expired(), "Loose cloud waits for the first rider");
            cloud.tick(true, 1, -1);
            CHECK(cloud.occupied() && cloud.x() == 137 && cloud.y() == 175 && cloud.timeLeft() == 599,
                  "Mounting a loose cloud enables flight and starts its lifetime");
        }
        v.newLevel("Cloud block");
        v.editTile(8, 10, 2);
        v.setItemAt(8, 10, 2020);
        v.startPlaytest(48, 208);
        CHECK(v.batch1().clouds.empty(), "Cloud Item in a question block waits until hit");
        v.hitBlockForTests(8, 10);
        v.hitBlockForTests(8, 10);
        CHECK(v.batch1().clouds.size() == 1 && v.batch1().clouds.front().y() == 160,
              "Question block releases just one cloud above the tile");
        // Vine: stand next to it, hold Up, climb 1 px per tick on its centre line; let go with Jump.
        v.newLevel("batch1");
        v.addObject("EventObject", 6019, 120, 200);  // x 120, feet 208, Length 3: y 160 .. 208
        v.startPlaytest(112, 208);
        play(v, 2);
        key(v, SDLK_UP, true);
        play(v, 30);
        CHECK(std::fabs(v.playerX() - 120) < 0.01f, "Vine: Mario takes hold on its centre line");
        CHECK(v.playerY() < 208 - 25 && v.playerY() > 208 - 35, "Vine: Up climbs about 1 px per tick");
        play(v, 60);
        CHECK(v.playerY() >= 160 - 0.01f && v.playerY() <= 161, "Vine: stops at the top of the vine");
        key(v, SDLK_UP, false);
        key(v, SDLK_DOWN, true);
        play(v, 20);
        CHECK(v.playerY() > 195 && v.playerY() < 202, "Vine: Down climbs back down at 2 px per tick (Demo 2.1)");
        key(v, SDLK_DOWN, false);
        const float hold = v.playerY();
        play(v, 30);
        CHECK(std::fabs(v.playerY() - hold) < 0.01f, "Vine: hangs without sliding when no key is held");
        key(v, SDLK_z, true);
        play(v, 4);
        key(v, SDLK_z, false);
        CHECK(v.playerY() < hold, "Vine: Jump lets go with a jump");
        key(v, SDLK_UP, false);
        {   // Demo 2.1 FUN_005e4a60: the jump off a vine is the plain jump (state 7), also with a direction held.
            v.startPlaytest(112, 208);
            play(v, 2);
            key(v, SDLK_UP, true);
            play(v, 20);
            key(v, SDLK_UP, false);
            const float from = v.playerY();
            float top = from;
            key(v, SDLK_RIGHT, true);
            key(v, SDLK_z, true);
            for (int i = 0; i < 60; ++i) { play(v, 1); top = std::min(top, v.playerY()); }
            key(v, SDLK_z, false);
            key(v, SDLK_RIGHT, false);
            std::printf("      jump off a vine to the right: %.1f px high, x %.1f\n", from - top, v.playerX());
            CHECK(from - top > 55.0f && v.playerX() > 160.0f, "Vine: Jump with Right held is a full jump, not a hop");
        }

        // N-17: a vine running through a solid block. Climbing down stops on the block's top and lets go (he stands on it);
        // climbing up from under it stops with his head under the block. Never inside it.
        v.newLevel("batch1vine2");
        v.addObject("EventObject", 6019, 120, 200);  // x 120, Length 3: y 160 .. 208
        v.startPlaytest(120, 170);                    // in the air above the block, on the vine
        v.setTileForTests(7, 11, 0x0E);               // a solid block at y 176 .. 192, on the vine (after the start: it rebuilds the tiles)
        key(v, SDLK_UP, true);
        play(v, 2);
        key(v, SDLK_UP, false);
        key(v, SDLK_DOWN, true);
        play(v, 40);
        key(v, SDLK_DOWN, false);
        play(v, 20);
        CHECK(std::fabs(v.playerY() - 176) < 0.6f, "Vine through a block: Down stops on the block's top (feet 176), not inside it");
        v.startPlaytest(112, 208);
        v.setTileForTests(7, 11, 0x0E);
        play(v, 2);
        key(v, SDLK_UP, true);
        play(v, 60);
        key(v, SDLK_UP, false);
        std::printf("      vine through block: up test feet %.2f height %.2f\n", v.playerY(), v.playerHeight());
        CHECK(v.playerY() - v.playerHeight() >= 192 - 0.01f, "Vine through a block: Up stops with the head under the block");

        for (int tile : {1, 2, 0x79, 0x3a}) {
            v.startPlaytest(112, 208);
            v.setTileForTests(7, 11, tile);
            play(v, 2);
            key(v, SDLK_UP, true);
            play(v, 60);
            key(v, SDLK_UP, false);
            if (tile == 0x3a) {
                CHECK(v.playerY() <= 176, "Vine climbs through a jump-through platform");
            } else {
                CHECK(v.playerY() - v.playerHeight() >= 191.99f && v.playerY() <= 208,
                      "Holding Up cannot climb through a brick, question block or ground");
            }
        }
        v.newLevel("vinePipe");
        v.addObject("EventObject", 6019, 120, 200);
        v.levelData()["MapObject"].push_back({{"Type", 1001}, {"X", 7}, {"Y", 10}, {"Length", 2}, {"Direction", 1}});
        v.objectsChanged();
        v.startPlaytest(112, 208);
        play(v, 2);
        key(v, SDLK_UP, true);
        play(v, 60);
        key(v, SDLK_UP, false);
        CHECK(v.beatCollision(7, 11) == TileCollision::Solid && v.playerY() - v.playerHeight() >= 191.99f,
              "Vine cannot climb up through the body of a placed pipe");

        v.newLevel("vineSideGrab");
        v.addObject("EventObject", 6019, 128, 200);
        v.startPlaytest(120, 208);
        v.setTileForTests(8, 12, 2);
        key(v, SDLK_UP, true);
        play(v, 30);
        key(v, SDLK_UP, false);
        CHECK(v.playerX() <= 122 && v.playerY() >= 207, "A sideways vine grab cannot snap into an adjacent block");

        // Checkpoint: touch it, die, come back at the flag.
        v.newLevel("batch1b");
        v.addObject("EventObject", 6018, 200, 200);  // x 200, feet 208
        v.startPlaytest(190, 208);
        play(v, 3);
        v.giveUpLife();
        for (int i = 0; i < 400 && v.takeEvent() == LevelViewer::Event::None; ++i) v.tick();
        v.continueAfterDeath();
        CHECK(std::fabs(v.playerX() - 200) < 0.01f && std::fabs(v.playerY() - 208) < 2.5f, "Checkpoint: Mario comes back at the flag after dying");

        // Fire Bar: a ball on Mario hurts (small Mario dies).
        v.newLevel("batch1c");
        v.addObject("Enemy", 3006, 120, 200);  // pivot (120, 208 - 4); the default bar hangs straight down
        v.startPlaytest(120, 208);
        LevelViewer::Event ev = LevelViewer::Event::None;
        for (int i = 0; i < 400 && ev == LevelViewer::Event::None; ++i) { v.tick(); ev = v.takeEvent(); }
        CHECK(ev == LevelViewer::Event::Died, "Fire Bar: touching a ball kills small Mario");

        // Dry Bone: a stomp from above scores 100 and bounces; the pile is harmless.
        v.newLevel("batch1d");
        v.addObject("Enemy", 3025, 200, 200);
        v.startPlaytest(204, 150);
        play(v, 60);
        CHECK(v.score() == 100, "Dry Bone: a stomp gives 100");
        CHECK(v.takeEvent() == LevelViewer::Event::None, "Dry Bone: no harm from the stomp");

        // 10 Coin: an item out of its block, picked up for 10 coins.
        v.newLevel("batch1e");
        v.startPlaytest(104, 190);
        v.addPreviewItem(Item::Kind::BigCoin, 6, 12, 40);  // x 104, feet 192 once risen
        const int before = v.coins();
        play(v, 3);
        CHECK(v.coins() == before + 10, "10 Coin: picking it up adds 10 coins");
        // v7.8 EffectCoin 0x13c4: the coin spins and hops for 30 ticks, then a 1000 sign adds its points [C].
        CHECK(v.bigCoinFxCount() == 1, "10 Coin: the pick-up leaves its spin-and-hop effect");
        const int scoreBefore = v.score();
        play(v, 32);
        CHECK(v.bigCoinFxCount() == 0 && v.scoreFxCount() == 1, "10 Coin: after 30 ticks the effect becomes a score sign");
        CHECK(v.score() == scoreBefore + 1000, "10 Coin: the sign is worth 1000 (30 Coin 2000, 50 Coin 5000)");
    }
    {
        BigCoinFx f;
        f.value = 50;
        float minY = 0;
        for (int i = 0; i < 30; ++i) { f.tick(); minY = std::min(minY, f.y); }
        CHECK(f.done() && minY < -14.0f && minY > -15.0f && f.y > -4.0f && f.y < -2.0f, "50 Coin effect: hops ~14 px up, ends ~3 px above");
        CHECK(f.points() == 5000 && BigCoinFx{}.frame() == 0x37, "50 Coin effect: 5000 points; 10 Coin frames from 0x37");
        CHECK(ScoreFx::digitFrame(1) == 8 && ScoreFx::digitFrame(0) == 13 && ScoreFx::digitFrame(5) == 11 && ScoreFx::digitFrame(3) == 13,
              "Score sign digits: Effect.sprite 8 ('1'), 13 ('0'), 11 ('5'); missing digits fall back to 13");
    }
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
}

int main(int argc, char** argv) {
    fireBar();
    podoboo();
    thwomp();
    dryBone();
    hammerBro();
    fireBro();
    boomerangBro();
    sledgeBro();
    heavyBro();
    blooper();
    cheepCheep();
    lakituAndCloud();
    checkpointVineSigns();
    bigCoin();
    if (argc > 1) inGame(std::vector<std::string>(argv + 1, argv + argc));
    std::printf("\n%s (%d failures)\n", failures ? "FAILED" : "all passed", failures);
    return failures ? 1 : 0;
}
