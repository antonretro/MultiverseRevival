// Behaviour checks for "batch 3" objects (Enemy Generator 6012, Grinder V1 3027, Loop Handler 6014, Loop Flag 6015) against the
// decomp numbers quoted in each class header.
// Run: build/mvr_batch3_tests [game data folder ...]   (exit code 0 = all passed; the folders add the in-game checks)
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include "engine/platform/Screen.h"
#include "engine/assets/Sprite.h"
#include "game/physics/TileCollision.h"
#include "game/objects/Bobomb.h"
#include "game/objects/CustomEnemy.h"
#include "game/objects/Bosses.h"
#include "game/objects/PipePlant.h"
#include "game/objects/AngrySun.h"
#include "game/objects/Bowser.h"
#include "game/objects/Cannon.h"
#include "game/objects/ConveyorBelt.h"
#include "game/objects/EnemyGenerator.h"
#include "game/objects/EnemyStop.h"
#include "game/objects/ExtendedEnemies.h"
#include "game/objects/Enemy.h"
#include "game/objects/FollowingCloud.h"
#include "game/objects/SpinySpike.h"
#include "game/objects/GizmosBatch4.h"
#include "game/objects/GoalBox.h"
#include "game/objects/GrinderV1.h"
#include "game/objects/LightBlock.h"
#include "game/objects/LoopFlag.h"
#include "game/objects/LoopHandler.h"
#include "game/objects/NonPlayerCharacter.h"
#include "game/objects/PowBlock.h"
#include "game/objects/Skewer.h"
#include "game/objects/StageTiles.h"
#include "game/objects/StarDust.h"
#include "game/objects/Effects.h"
#include "game/objects/HeavyBrothers.h"
#include "game/objects/PixelArt.h"
#include "game/objects/Vehicles.h"
#include "game/objects/Wiggler.h"
#include "game/objects/BallNChain.h"
#include "game/objects/HammerBro.h"
#include "game/render/LightMask.h"
#include "game/states/LevelViewer.h"
#include "game/states/StageCamera.h"

using namespace mvr;

static int failures = 0;
#define CHECK(cond, msg)                                                                         \
    do {                                                                                         \
        if (!(cond)) { std::printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } \
        else std::printf("ok:   %s\n", msg);                                                     \
    } while (0)

static bool nearf(float a, float b, float eps = 0.01f) { return std::fabs(a - b) < eps; }

static void generator() {
    EnemyGenerator::Params p;
    p.enemyType = 19;
    EnemyGenerator g(100, 200, p);
    CHECK(g.spawnId() == 3019, "Generator: EnemyType 19 makes enemy 3019");
    CHECK(g.period() == 24, "Generator: Interval 1 = 24 ticks");
    int spawns = 0;
    for (int i = 0; i < 100; ++i) spawns += g.tick(0, 0);
    CHECK(spawns == 5, "Generator: ticks 0, 24, 48, 72, 96 spawn (5 in 100)");
    EnemyGenerator lazy(100, 200, p);
    int scans = 0;
    bool timing = true;
    for (int i = 0; i < 240; ++i) {
        const bool spawned = lazy.tickWithCount(0, [&] { ++scans; return 0; });
        timing = timing && (spawned == (i % 24 == 0));
    }
    CHECK(timing && scans == 10 && lazy.age() == 240, "Generator checks live lists on 10 of 240 ticks without changing spawn timing");
    auto rare = p;
    rare.chance = 10;
    EnemyGenerator chance(100, 200, rare);
    CHECK(!chance.tickWithCount(99, [&] { ++scans; return 0; }) && scans == 10,
          "Generator skips the live list after a failed chance roll");
    EnemyGenerator full(0, 0, p);
    CHECK(!full.tick(0, 3), "Generator: MaxCount 3 alive blocks the spawn");
    p.chance = 40;
    EnemyGenerator c(0, 0, p);
    CHECK(!c.tick(41, 0), "Generator: rand % 100 > Chance blocks");
    for (int i = 0; i < 23; ++i) c.tick(0, 0);
    CHECK(c.tick(40, 0), "Generator: rand % 100 == Chance still spawns (<=)");
    EnemyGenerator::Params q;
    q.interval = 3;
    q.generateType = 5;
    EnemyGenerator it(0, 0, q);
    CHECK(it.spawnId() == 2018 && it.period() == 72, "Generator: GenerateType 5 -> item 2018; Interval 3 = 72 ticks");
    q.generateType = -1;
    CHECK(EnemyGenerator(0, 0, q).spawnId() == 0, "Generator: nothing set makes nothing");
    q.interval = 0;
    CHECK(EnemyGenerator(0, 0, q).period() == 24, "Generator: Interval < 1 counts as 1");
    EnemyGenerator::Params r;
    r.enemyType = 19; r.range = 1; r.position = 2;
    EnemyGenerator rg(496, 64, r);
    rg.place(100, 0, 516, 240, 3000, 5, 7);
    CHECK(nearf(rg.x(), 228) && nearf(rg.spawnX(), 548), "Generator: Range 1 rides at camera + 128; position 2 spawns 32 px past the right edge");
    CHECK(!rg.finished(), "Generator: Range 1 still running inside the stage");
    rg.place(2900, 0, 3316, 240, 3000, 5, 7);
    CHECK(nearf(rg.x(), 3000), "Generator: Range 1 stops at the stage width");
    bool more = false;
    for (int i = 0; i < 100; ++i) more = more || rg.tick(0, 0);
    CHECK(rg.finished() && !more, "Generator: Range 1 at the stage end removes itself (message 0x76) and makes nothing more");
    // The full GenerateType table (DAT_008773e0, 27 entries [C]): the values the shipped levels use most.
    auto idOf = [](int gt) { EnemyGenerator::Params pp; pp.generateType = gt; return EnemyGenerator(0, 0, pp).spawnId(); };
    CHECK(idOf(9) == 2023 && idOf(10) == 3001 && idOf(19) == 3011 && idOf(20) == 3012 && idOf(25) == 3025 && idOf(26) == 6020,
          "Generator: GenerateType 9 coin 2023, 10 Goomba, 19 / 20 Cheep Cheeps, 25 Dry Bone, 26 P-Switch");
    CHECK(idOf(13) == 0 && idOf(27) == 0, "Generator: entry 13 (not an id) and past the table make nothing");
    auto checkObject = [](int gt, int id, float x, float y) {
        EnemyGenerator::Params p;
        p.generateType = gt;
        EnemyGenerator object(x, y, p, EnemyGenerator::Source::Object);
        object.place(0, 256, 416, 496, 1024, 0, 0);
        return object.spawnId() == id && object.tick(0, 0) && object.spawnX() == x + 8 && object.spawnY() == y + 16;
    };
    CHECK(checkObject(50, 3043, 336, 320) && checkObject(14, 3017, 352, 320),
          "Shell Whacker Demo: both generated enemies appear at the original feet coordinates");
    CHECK(checkObject(11, 3002, 88, 448), "Turtle demo: fixed Object Generator uses the unsnapped marker plus the feet offset");
    EnemyGenerator::Params legacy;
    legacy.generateType = 14;
    EnemyGenerator beetle(352, 320, legacy);
    beetle.place(0, 256, 416, 496, 1024, 0, 0);
    CHECK(idOf(50) == 0 && beetle.spawnX() == 352 && beetle.spawnY() == 320,
          "Legacy 6012 retains its own table and feet coordinates");
    r.position = 1;
    EnemyGenerator top(0, 0, r);
    top.place(100, 16, 516, 240, 3000, 10, 0);
    CHECK(nearf(top.spawnX(), 110) && nearf(top.spawnY(), 16), "Generator: position 1 spawns along the top edge");
}

static void grinderV1() {
    GrinderV1 g(100, 200);
    for (int i = 0; i < 10; ++i) g.tick();
    CHECK(nearf(g.angle(), 30) && nearf(g.x(), 100) && nearf(g.y(), 200), "Grinder V1: spins 3 deg a tick, never moves");
    CHECK(g.touches(95, 170, 105, 190), "Grinder V1: hurts on contact");
}

static void loops() {
    LoopHandler wrong(1064, 208, 1, 0);  // 4-4: needs nothing = always the wrong way
    CHECK(wrong.page() == 4 && nearf(wrong.shift(), -1024), "Loop Handler at x 1064, NextPage 1: page 4, Mario goes back 1024 px");
    CHECK(!wrong.tick(false) && wrong.tick(true), "Handler: a touch loops");
    CHECK(!wrong.tick(true), "...then the 36-tick cooldown holds");
    for (int i = 0; i < 40; ++i) wrong.tick(false);
    CHECK(wrong.tick(true), "...and it loops again after the cooldown");
    LoopHandler off(1064, 96, -1, 0);
    CHECK(!off.tick(true), "Handler: NextPage -1 does nothing");
    LoopHandler right(1064, 96, 1, 1);
    CHECK(right.tick(true), "Handler needing 1 flag with none: loops");
    LoopHandler right2(1064, 96, 1, 1);
    CHECK(right2.addFlag(7) && !right2.addFlag(7) && right2.flagCount() == 1, "Handler: a flag counts once");
    CHECK(!right2.tick(true), "Handler: with its flag Mario passes");
    LoopHandler none(1064, 96, 5, -1);
    CHECK(!none.tick(true), "Handler: a negative need never loops");
    LoopHandler b(2080, 96, 5, 0);
    CHECK(nearf(b.shift(), (5 - 9) * 256.0f), "Handler at x 2080, NextPage 5: shift -1024");

    std::vector<LoopHandler> hs;
    hs.emplace_back(1064, 208, 1, 0);  // needs 0: not a candidate
    hs.emplace_back(1064, 96, 1, 1);
    hs.emplace_back(2080, 96, 5, 1);
    LoopFlag f(584, 96);
    CHECK(f.findHandler(hs) == 1, "Flag: finds the nearest handler to its right that needs flags");
    LoopFlag past(3000, 96);
    CHECK(past.findHandler(hs) == -1, "Flag: no handler right of it, no handler");
    CHECK(f.tick(true) && !f.tick(true), "Flag: one touch counts, then 36 ticks of cooldown");
}

static void expandedBatch3() {
    // 1017 Enemy Stop
    EnemyStop es(10, 5, 1, 3);
    CHECK(es.contains(10, 5) && es.contains(10, 7) && !es.contains(11, 5), "EnemyStop: covers vertical barrier tiles");
    CHECK(EnemyStop::kEditorFrame == 59, "EnemyStop: Design.sprite frame 59 (0x3b)");

    // 6028 Goal Box
    GoalBox gb(200, 160);
    const int frames[4] = {2, 4, 8, 3}, points[4] = {100, 1000, 4000, 10000};  // mushroom, flower, star, 1UP (7.8)
    for (int i = 0; i < 4; ++i) {
        gb.tick(static_cast<uint64_t>(i * 6));
        CHECK(gb.cardFrame() == frames[i] && gb.cardPoints() == points[i], "GoalBox: card cycle, every 6 ticks, 7.8 frames and points");
    }
    CHECK(gb.checkHit(200, 155, 12, 16) && gb.hit() && gb.cardAlpha() == 0x70, "GoalBox: Mario touching triggers hit, card see-through");
    for (int i = 0; i < 100; ++i) gb.tick(24);
    CHECK(gb.card() == GoalBox::Card::OneUp && nearf(gb.cardY(), 54.0f), "GoalBox: card locked, 100 px up after 100 ticks");
    for (int i = 0; i < 50; ++i) gb.tick(24);
    CHECK(!gb.flying() && gb.cardY() > 54.0f && gb.cardScaleX() == 2.0f && gb.cardScaleY() == 2.0f && gb.cardAlpha() == 0xff,
          "GoalBox: at tick 150 the card has fallen back a little and stays, solid, at twice the size");

    // 6030 Conveyor Belt
    ConveyorBelt cbL(100, 200, 4, 0, 1);
    ConveyorBelt cbR(100, 200, 4, 1, 2);
    CHECK(nearf(cbL.width(), 64.0f) && nearf(cbL.velocityX(), -1.75f), "ConveyorBelt: left normal speed = -1.75");
    CHECK(nearf(cbR.velocityX(), 2.5f), "ConveyorBelt: right fast speed = +2.5");
    float mx = 120.0f;
    CHECK(cbR.applyMotion(mx, 184.0f) && nearf(mx, 122.5f), "ConveyorBelt: standing actor is pushed by belt velocity");

    // 6026 / 6047 / 6048 POW Block
    PowBlock bluePow(100, 150, PowBlock::Color::Blue);
    PowBlock redPow(100, 150, PowBlock::Color::Red);
    CHECK(bluePow.hitsLeft() == 1 && redPow.hitsLeft() == 3, "PowBlock: Blue = 1 hit, Red = 3 hits");
    bluePow.throwBlock(1.0f, 2.0f);
    bool slammed = false;
    for (int i = 0; i < 60 && !slammed; ++i) slammed = bluePow.tick(0.3f, 200.0f);
    CHECK(slammed && bluePow.isSpent(), "PowBlock: landing from throw triggers quake and spends Blue POW");
    CHECK(redPow.triggerQuake() && redPow.hitsLeft() == 2 && !redPow.isSpent(), "PowBlock: Red POW survives 1st hit with 2 left");
    {
        // Tiles: a floor at row 10 (top y 160), stage floor far below at 400 (PowBlock.h: v7.8 vfunction101 / 131).
        const PowBlock::SolidFn floor10 = [](int, int ty) { return ty == 10; };
        PowBlock placed(100, 150, PowBlock::Color::Blue);
        bool q = false;
        for (int i = 0; i < 60; ++i) q = placed.tick(0.3f, 400.0f, floor10) || q;
        CHECK(nearf(placed.y(), 160.0f) && !q && !placed.isSpent(), "PowBlock: a placed POW lands on the tile floor, not the stage bottom, and does not slam");
        PowBlock kicked(100, 160, PowBlock::Color::Blue);
        kicked.throwBlock(3.3f, -2.0f);
        q = false;
        for (int i = 0; i < 60 && !q; ++i) q = kicked.tick(0.3f, 400.0f, floor10);
        CHECK(q && nearf(kicked.y(), 160.0f) && kicked.isSpent(), "PowBlock: a kicked POW slams where it lands on tiles");
        PowBlock put(100, 160, PowBlock::Color::Red);
        put.throwBlock(0.0f, 0.0f, false);
        q = false;
        for (int i = 0; i < 60; ++i) q = put.tick(0.3f, 400.0f, floor10) || q;
        CHECK(!q && put.hitsLeft() == 3 && nearf(put.y(), 160.0f), "PowBlock: a put-down POW stays where it is and does not slam");
        PowBlock up(100, 160, PowBlock::Color::Blue);
        up.throwBlock(1.0f, -8.0f, false);
        float top = 160;
        for (int i = 0; i < 200; ++i) {
            up.tick(0.3f, 400.0f, floor10);
            top = std::min(top, up.y());
        }
        CHECK(top < 160.0f && nearf(up.y(), 160.0f) && !up.isAirborne() && !up.isSpent(), "PowBlock: a throw up rises, bounces down to rest on the floor, no slam");
    }

    // 6041 Light Block
    LightBlock lb(100, 100, 96.0f);
    CHECK(nearf(lb.radius(), 96.0f), "LightBlock: default illumination radius 96 px");
    lb.tick(0.5f, 150.0f);
    CHECK(lb.y() > 100.0f, "LightBlock: falls under gravity when not carried");
    {
        // N-15: a stack placed in the air over ground (rows 13+ solid) lands on the ground and stays stacked, instead of
        // falling through the tiles to the stage bottom.
        const auto ground = [](int, int ty) { return ty >= 13; };
        std::vector<LightBlock> s{LightBlock(56, 144), LightBlock(56, 160), LightBlock(56, 128)};
        for (int t = 0; t < 120; ++t)
            for (size_t i = 0; i < s.size(); ++i) {
                const float prevY = s[i].y();
                s[i].tick(0.33f, 256.0f, ground);
                for (size_t j = 0; j < s.size(); ++j)
                    if (j != i) s[i].settleOn(prevY, s[j].x() - 8.0f, s[j].y() - 16.0f, s[j].x() + 8.0f, s[j].y());
            }
        std::vector<float> ys{s[0].y(), s[1].y(), s[2].y()};
        std::sort(ys.begin(), ys.end());
        CHECK(nearf(ys[0], 176.0f) && nearf(ys[1], 192.0f) && nearf(ys[2], 208.0f) && s[1].onGround(),
              "LightBlock: a falling stack lands on the ground tiles (bottoms 208 / 192 / 176), not the stage bottom");
        LightBlock inWall(200, 220);  // placed inside the ground: no snap up, stays put on the stage floor rule
        inWall.tick(0.33f, 256.0f, ground);
        CHECK(inWall.y() > 220.0f, "LightBlock: one placed inside a tile is not lifted out of it");
    }
    {
        LightBlock glow(0, 0);
        CHECK(glow.lit() == 0, "LightBlock: starts unlit (dark frame shows)");
        glow.tickLight(0);
        const int a = glow.lit();
        glow.tickLight(1);
        CHECK(a == 30 && glow.lit() == 51, "LightBlock: lights 30 % of the way per tick (0 -> 30 -> 51, 2.1's half-lit frame)");
        for (int t = 2; t < 60; ++t) glow.tickLight(t);
        CHECK(glow.lit() >= 97, "LightBlock: always-on cycle ends near fully lit");
        CHECK(glow.lightRadius() == 96, "LightBlock: an on block's light radius eases up to its radius");
        LightBlock dark(0, 0);
        dark.setCycle(7);  // never on
        for (int t = 0; t < 60; ++t) dark.tickLight(t);
        CHECK(dark.lightRadius() == 0, "LightBlock: an off block lights nothing (radius stays 0, 2.1 vf45)");
        LightBlock blink(0, 0);
        blink.setCycle(1);  // on for t % 240 < 120
        for (int t = 0; t < 120; ++t) blink.tickLight(t);
        const int up = blink.lightRadius();
        blink.tickLight(120);
        CHECK(up == 96 && blink.lightRadius() == 86, "LightBlock: switching off eases the radius down (10 % of a large gap)");
        for (int t = 121; t < 240; ++t) blink.tickLight(t);
        CHECK(blink.lightRadius() == 0, "LightBlock: the radius reaches 0 while off");
        LightBlock cyc(0, 0);
        cyc.setCycle(2);  // on in the second half of every 240 ticks
        CHECK(!cyc.on(0) && !cyc.on(119) && cyc.on(120) && !cyc.on(240), "LightBlock: LightingCycle 2 is on for t % 240 >= 120");
        cyc.setCycle(5);
        CHECK(cyc.on(250) && !cyc.on(100) && !cyc.on(400), "LightBlock: LightingCycle 5 is on for the third 120-tick quarter of 480");
    }

    // 6024 Cannon & 3037 Cannon Ball
    Cannon placed = Cannon::placedBall(160, 160, 0);
    CHECK(placed.ballOnly() && placed.balls().size() == 1 && placed.balls()[0].vx() < 0,
          "Placed cannon ball: one projectile, facing left");
    bool refired = false;
    for (int i = 0; i < 96; ++i) refired |= placed.tick();
    CHECK(!refired && placed.balls().size() == 1 && placed.balls()[0].x() < 160,
          "Placed cannon ball: moves without a launcher or additional shots");
    Cannon waiting = Cannon::placedBall(2000, 160, 0);
    for (int i = 0; i < 600; ++i) waiting.tick(false);
    CHECK(waiting.balls().size() == 1 && waiting.balls()[0].x() == 2000, "Placed cannon ball: waits until it is on screen");
    waiting.tick(true);
    for (int i = 0; i < 9; ++i) waiting.tick(false);
    CHECK(waiting.balls()[0].x() == 1985, "Placed cannon ball: once seen it keeps flying");
    Cannon busy(160, 160, 0, 1);
    size_t most = 0;
    for (int i = 0; i < 24 * 400; ++i) { busy.cullBalls(320, 240); busy.tick(); most = std::max(most, busy.balls().size()); }
    CHECK(most > 0 && most < 10, "Cannon: balls that left the stage are removed");
    Cannon can(160, 160, 4, 1); // dir 4 = right (#117 cb8f9fa7: 0 left / 2 up / 4 right / 6 down, Demo 2.1), Interval 1 = 24 ticks
    int firedAt = -1;
    for (int i = 0; i < 24; ++i) if (can.tick() && firedAt < 0) firedAt = i;
    CHECK(firedAt == 23 && can.balls().size() == 1, "Cannon: fires on age 23 of each Interval*24 ticks (Cannon decomp)");
    Cannon never(160, 160, 0, 1, -1);  // Chance below every roll: never fires
    int nf = 0; for (int i = 0; i < 240; ++i) nf += never.tick();
    CHECK(nf == 0, "Cannon: Chance below the roll never fires");
    Cannon half(160, 160, 0, 1, 50);
    int hf = 0; for (int i = 0; i < 24 * 400; ++i) hf += half.tick();
    CHECK(hf > 120 && hf < 280, "Cannon: Chance 50 fires about half of the due shots");
    CHECK(Cannon::shotId(0) == 0 && Cannon::shotId(1) == 3037 && Cannon::shotId(2) == 2023 && Cannon::shotId(3) == 3022 &&
          Cannon::shotId(4) == 3047, "Cannon: FireType table (DAT_0090bb38)");
    Cannon two(160, 160, 0, 1, 100, 2);  // FireType 2 (id 2023, not decoded): a cannon ball [I]
    int twoShots = 0; for (int i = 0; i < 24; ++i) twoShots += two.tick();
    CHECK(twoShots == 1 && two.pendingShot() == 0 && two.balls().size() == 1, "Cannon: FireType 2 fires a cannon ball [I]");
    Cannon bomb(160, 160, 0, 1, 100, 4);
    int bombShots = 0; for (int i = 0; i < 24; ++i) bombShots += bomb.tick();
    CHECK(bombShots == 1 && bomb.pendingShot() == 3047 && bomb.balls().empty(), "Cannon: FireType 4 fires an ignited Bob-omb, no ball");
    Cannon none(160, 160, 0, 1, 100, 0);
    int noneShots = 0; for (int i = 0; i < 48; ++i) noneShots += none.tick();
    CHECK(noneShots == 0, "Cannon: FireType 0 fires nothing");
    CHECK(can.balls()[0].vx() > 1.4f && nearf(can.balls()[0].vy(), 0.0f), "CannonBall: flies right at 1.5 px/frame");
    bool stompBall = false;
    CannonBall cb(100, 100, 1.5f, 0.0f);
    CHECK(cb.checkMario(100, 88, 12, 16, true, stompBall) && stompBall && !cb.active(), "CannonBall: stomping from above defeats ball");

    // 3039 Wiggler
    Wiggler wig(200, 200, false, true);
    CHECK(!wig.isAngry() && nearf(wig.vx(), -0.5f), "Wiggler: starts calm at vx = -0.5");
    bool wStomp = false, wHurt = false;
    CHECK(wig.checkMario(200, 182, 12, 16, true, wStomp, wHurt) && wStomp && !wHurt, "Wiggler: stomp bounces Mario without hurting");
    CHECK(wig.isAngry() && nearf(std::fabs(wig.vx()), 1.5f), "Wiggler: stomp triggers anger and triples speed to 1.5");
    {   // b6-smb1fix (Forest of the Wild, shot 16): it stands on the ground instead of sinking to the stage's bottom edge.
        const auto ground = [](int, int ty) { return ty >= 13; };  // ground top y = 208
        Wiggler standing(400, 208, false, true), falling(500, 150, false, true);
        for (int i = 0; i < 120; ++i) { standing.tick(ground, 0.3f, 2000.0f); falling.tick(ground, 0.3f, 2000.0f); }
        CHECK(nearf(standing.y(), 208.0f) && nearf(falling.y(), 208.0f), "Wiggler: walks on the ground and lands on it from the air");
    }

    // 3022 Bob-omb
    Bobomb bob(200, 200, false, true);
    CHECK(bob.state() == Bobomb::State::Walk, "Bob-omb: starts in Walk state");
    bool bStomp = false, bHurt = false;
    CHECK(bob.checkMario(200, 185, 12, 16, true, bStomp, bHurt) && bStomp && bob.isIgnited(), "Bob-omb: stomp ignites fuse");
    bool exploded = false;
    for (int i = 0; i < 200 && !exploded; ++i) {
        exploded = bob.tick([](int, int) { return false; }, 0.3f, 200.0f);
    }
    CHECK(exploded && bob.isExploding(), "Bob-omb: detonates when 180-tick fuse expires");
    {  // Type-2 hit (fireball / bump), Demo 2.1 FUN_0047ee10 + FUN_0047cc70 [C]
        Bobomb walker(200, 200, false, true);
        CHECK(walker.hitType2(4.0f) && walker.isKnockedAway() && nearf(walker.vx(), 0.8f) && walker.defeated(),
              "Bob-omb: a type-2 hit knocks a walking one away, vx = source vx x 0.2 [C]");
        bool boom = false;
        for (int i = 0; i < 300 && !walker.isDead(); ++i) boom = boom || walker.tick([](int, int) { return true; }, 0.3f, 200.0f);
        CHECK(walker.isDead() && !boom, "Bob-omb: knocked away it falls through the ground and off the stage, no explosion [C]");
        Bobomb litOne(200, 200, true, true);
        CHECK(!litOne.hitType2(4.0f) && litOne.isIgnited(), "Bob-omb: a lit one ignores type 2 (takes only type 6) [C]");
        bool st = false, hu = false;
        Bobomb gone(200, 200, false, true);
        const float walkVx = gone.vx(), walkVy = gone.vy();
        CHECK(gone.hitType2(0.0f, false) && gone.isKnockedAway() && nearf(gone.vx(), walkVx) && nearf(gone.vy(), walkVy),
              "Bob-omb: a bump (not 0xfa1 / 0xbcc / 0xfa7) knocks it away with vx / vy unchanged [C]");
        CHECK(!gone.checkMario(200, 200, 12, 16, true, st, hu), "Bob-omb: knocked away it no longer touches Mario");
    }

    // 3045 Skewer
    Skewer sk(100, 100, 0, 4); // Direction 0 = Down [C] Demo 2.1 FUN_004983f0, 4 tiles = 64 px
    bool slammedSkewer = false;
    for (int i = 0; i < 200 && !slammedSkewer; ++i) slammedSkewer = sk.tick();
    CHECK(slammedSkewer && nearf(sk.extension(), 64.0f), "Skewer: thrusts to full 64 px extension and slams");
    CHECK(sk.checkMario(100, 140, 12, 16), "Skewer: extended pillar hits Mario");
    // The Skewer's picture is the Demo 2.1 one (vf55 FUN_00495bc0 @0x00495bc0 [C]): MapObject frames 0x75 / 0x76 body, 0x77 tip
    // (they were Enemy-sheet frames: Bowser Jr.), turned -90 / 180 / 90 for Direction 1 / 2 / 3, mirrored for 1 and 3.
    CHECK(Skewer::kBodyFrameA == 0x75 && Skewer::kBodyFrameB == 0x76 && Skewer::kTipFrame == 0x77, "Skewer: 2.1 frames 0x75 / 0x76 body, 0x77 tip");
    CHECK(Skewer::angleDeg(0) == 0.0 && Skewer::angleDeg(1) == -90.0 && Skewer::angleDeg(2) == 180.0 && Skewer::angleDeg(3) == 90.0, "Skewer: 2.1 turn per Direction");
    CHECK(!Skewer::flipX(0) && Skewer::flipX(1) && !Skewer::flipX(2) && Skewer::flipX(3), "Skewer: tip mirrored for Direction 1 and 3");
    CHECK(Skewer::bodyPieces(16.0f) == 0 && Skewer::bodyPieces(17.0f) == 1 && Skewer::bodyPieces(32.0f) == 1 && Skewer::bodyPieces(33.0f) == 2 && Skewer::bodyPieces(96.0f) == 5,
          "Skewer: body pieces every 16 px past the first 16 (2.1 count)");
    {
        float vx = 9, vy = 9;
        Skewer::thrustVector(2, vx, vy);
        CHECK(vx == 0.0f && vy == -1.0f, "Skewer: Direction 2 thrusts up (floor pillars of Skewer Sanctum)");
        Skewer up(100, 100, 2, 4);
        for (int i = 0; i < 200; ++i) up.tick();
        float l, t, r, b;
        up.getBounds(l, t, r, b);
        CHECK(b == 84.0f && t < 84.0f, "Skewer: Direction 2 pillar rises from its base");
        // The re-reviewer's capture of 2.1's real draw queue at rest (relative to the placed X, Y): tip, 0x76, 0x75.
        struct Rest { int dir; float tx, ty, ax, ay, bx, by; };
        const Rest rest[] = {{0, 0, 0, 0, -16, 0, -32},      {2, 0, -48, 0, -32, 0, -16},
                             {1, -24, -24, -8, -24, 8, -24}, {3, 24, -24, 8, -24, -8, -24}};
        for (const Rest& q : rest) {
            float tx = 0, ty = 0, dx = 0, dy = 0;
            Skewer::tipAt(q.dir, 1392, 192, 0.0f, tx, ty);
            Skewer::thrustVector(q.dir, dx, dy);
            const float sy = Skewer::pictureShiftY(q.dir);
            const bool tipOk = tx == 1392 + q.tx && ty + sy == 192 + q.ty;
            const bool aOk = tx - dx * 16 == 1392 + q.ax && ty + sy - dy * 16 == 192 + q.ay;
            const bool bOk = tx - dx * 32 == 1392 + q.bx && ty + sy - dy * 32 == 192 + q.by;
            CHECK(tipOk && aOk && bOk && Skewer::bodyPieces(48.0f) == 2, "Skewer: rest pose = tip + 2 body pieces at the 2.1 positions");
        }
        Skewer far(1392, 192, 3, 6);
        CHECK(far.bodyPieces() == 2, "Skewer: Direction 3 at X 1392 has 2 body pieces at rest (not 86)");
        Skewer down(100, 100, 0, 4);
        down.getBounds(l, t, r, b);
        CHECK(l == 76.0f && r == 124.0f && t == 52.0f && b == 100.0f + down.extension(), "Skewer: Down box x X-24..X+24, y Y-48..Y+t");
        up.getBounds(l, t, r, b);
        CHECK(l == 76.0f && r == 124.0f && t == 36.0f - up.extension() && b == 84.0f, "Skewer: Up box y Y-64-t..Y-16");
        Skewer right(100, 100, 3, 4);
        for (int i = 0; i < 200; ++i) right.tick();
        right.getBounds(l, t, r, b);
        CHECK(l == 84.0f && r == 132.0f + right.extension() && t == 40.0f && b == 96.0f, "Skewer: Right box x X-16..X+32+t, y Y-60..Y-4");
        Skewer left(100, 100, 1, 4);
        for (int i = 0; i < 200; ++i) left.tick();
        left.getBounds(l, t, r, b);
        CHECK(l == 68.0f - left.extension() && r == 116.0f && t == 40.0f && b == 96.0f, "Skewer: Left box x X-32-t..X+16, y Y-60..Y-4");
    }

    // 6032 NPC
    NonPlayerCharacter npc(150, 200, 0, NonPlayerCharacter::Trigger::Touch, "HELLO MARIO!");
    CHECK(npc.checkTrigger(150, 200, 12, 16, false) && npc.isTalking(), "NPC: touch trigger starts dialogue");
    int soundTicks = 0;
    for (int i = 0; i < 30; ++i) if (npc.tickTalk()) soundTicks++;
    CHECK(npc.isTextComplete() && soundTicks == 12, "NPC: typewriter reveals all 12 chars with sound");
    npc.finishTalk();
    CHECK(!npc.checkTrigger(150, 200, 12, 16, false), "NPC: closing the box while Mario still stands there does not reopen it");
    npc.checkTrigger(400, 200, 12, 16, false);  // Mario walks away...
    CHECK(npc.checkTrigger(150, 200, 12, 16, false), "...and talks again when he comes back");
    {  // Press to talk (Options > Game > Dialogue): a touch NPC waits for a fresh press; the author's Up NPC stays Up
        NonPlayerCharacter p(150, 200, 0, NonPlayerCharacter::Trigger::Touch, "HI");
        CHECK(!p.checkTrigger(150, 200, 12, 16, false, true) && p.inRange() && p.waitsForPress(true),
              "Press to talk: touching a touch NPC only shows the prompt");
        CHECK(p.checkTrigger(150, 200, 12, 16, true, true) && p.isTalking(), "Press to talk: Up (or a tap) talks");
        p.finishTalk();
        CHECK(!p.checkTrigger(150, 200, 12, 16, true, true), "Press to talk: holding Up does not reopen it");
        CHECK(p.checkTrigger(150, 200, 12, 16, false, true) == false && p.checkTrigger(150, 200, 12, 16, true, true),
              "Press to talk: a new press talks again");
        NonPlayerCharacter up(150, 200, 0, NonPlayerCharacter::Trigger::UpButton, "HI");
        CHECK(!up.checkTrigger(150, 200, 12, 16, false, false) && up.waitsForPress(false),
              "Automatic: an Up NPC still waits for Up, as its author set");
        CHECK(!NonPlayerCharacter(0, 0).waitsForPress(false), "Automatic: a touch NPC shows no prompt");
        // Signs (Anthony: "when I walk into signs I also get a spiel"): a Sign Board waits for the press too
        NonPlayerCharacter sign(150, 200, NonPlayerCharacter::kNpcSignBoard, NonPlayerCharacter::Trigger::Touch, "READ ME");
        CHECK(!sign.checkTrigger(150, 200, 12, 16, false, true) && sign.inRange() && sign.waitsForPress(true),
              "Press to talk: walking into a sign only shows the prompt");
        CHECK(sign.checkTrigger(150, 200, 12, 16, true, true) && sign.isTalking(), "Press to talk: Up (or a tap) reads the sign");
        NonPlayerCharacter autoSign(150, 200, NonPlayerCharacter::kNpcSignBoard, NonPlayerCharacter::Trigger::Touch, "READ ME");
        CHECK(autoSign.checkTrigger(150, 200, 12, 16, false, false), "Automatic: walking into a sign reads it, as the original");
    }
    {  // Speech Points: press to talk waits for the press; a PauseGame point (the level's cutscene) stays automatic
        SpeechPoint hint(100, 160, 1, 1, "Hi", 0, true, false, 2, false);
        CHECK(!hint.tick(true, true, false) && hint.waitingForPress(), "Press to talk: a Speech Point waits for the press");
        CHECK(hint.tick(true, true, true) && hint.active() && !hint.waitingForPress(), "Press to talk: the press starts it");
        SpeechPoint scene(100, 160, 1, 1, "Hi", 0, true, false, 2, true);
        CHECK(scene.cutscene() && scene.tick(true, true, false), "Press to talk: a PauseGame Speech Point still starts on touch");
        SpeechPoint orig(100, 160, 1, 1, "Hi", 0, true, false, 2, false);
        CHECK(orig.tick(true), "Automatic: a Speech Point starts on touch, as the original");
    }
    {  // Beta 6: an NPC falls when the ground under it goes (Toad on a broken crate); one on the ground never moves
        bool floorGone = false;
        auto c = [&](int tx, int ty) {
            (void)tx;
            if (ty == 20) return TileCollision::Solid;                    // the floor at y 320
            if (ty == 12 && !floorGone) return TileCollision::Solid;      // a ledge at y 192
            return TileCollision::None;
        };
        NonPlayerCharacter toad(100, 192, 1, NonPlayerCharacter::Trigger::Touch, "HI");
        for (int i = 0; i < 30; ++i) toad.tickFall(c, 0.33f, nullptr);
        CHECK(toad.y() == 192.0f && toad.x() == 100.0f && toad.vy() == 0.0f, "NPC fall: standing on ground it never moves");
        floorGone = true;
        toad.tickFall(c, 0.33f, nullptr);
        CHECK(toad.y() > 192.0f, "NPC fall: the ground under it removed -> it falls");
        float maxStep = 0.0f, prev = toad.y();
        for (int i = 0; i < 200; ++i) { toad.tickFall(c, 0.33f, nullptr); maxStep = std::max(maxStep, toad.y() - prev); prev = toad.y(); }
        CHECK(toad.y() == 320.0f && toad.vy() == 0.0f && maxStep <= 4.0f, "NPC fall: items' gravity (max 4 a tick), lands on the floor");
        // On a crate box: the box goes -> falls to the floor
        std::vector<SolidBox> boxes{{92.0f, 288.0f, 124.0f, 320.0f}};
        NonPlayerCharacter onCrate(108, 288, 1, NonPlayerCharacter::Trigger::Touch, "HI");
        for (int i = 0; i < 10; ++i) onCrate.tickFall(c, 0.33f, &boxes);
        CHECK(onCrate.y() == 288.0f, "NPC fall: standing on a crate it stays");
        boxes.clear();
        for (int i = 0; i < 100; ++i) onCrate.tickFall(c, 0.33f, &boxes);
        CHECK(onCrate.y() == 320.0f, "NPC fall: crate broken -> lands on the floor under it");
        // A-131 reopened: feet inside a 3-tall crate (placed one tile above the floor, crate over it): held, then falls
        std::vector<SolidBox> tall{{84.0f, 256.0f, 132.0f, 304.0f}};
        auto floorOnly = [&](int, int ty) { return ty == 20 ? TileCollision::Solid : TileCollision::None; };
        NonPlayerCharacter inCrate(108, 288, 1, NonPlayerCharacter::Trigger::Touch, "HI");
        for (int i = 0; i < 10; ++i) inCrate.tickFall(floorOnly, 0.33f, &tall);
        CHECK(inCrate.y() == 288.0f, "NPC fall: feet inside a crate -> held while the crate stands");
        tall.clear();
        for (int i = 0; i < 100; ++i) inCrate.tickFall(floorOnly, 0.33f, &tall);
        CHECK(inCrate.y() == 320.0f, "NPC fall (A-131): its crate broken -> falls to the floor, never floats");
        // Placed in mid-air by its author: stays (only an NPC that stood on something falls)
        NonPlayerCharacter floating(100, 100, 2, NonPlayerCharacter::Trigger::Touch, "SIGN");
        for (int i = 0; i < 30; ++i) floating.tickFall(c, 0.33f, nullptr);
        CHECK(floating.y() == 100.0f, "NPC fall: one placed in mid-air stays put");
        // Into a pit: the floor under it goes too -> past the level bottom (512) it is gone, never talks again
        auto pit = [&](int, int ty) { return ty == 12 && !floorGone ? TileCollision::Solid : TileCollision::None; };
        floorGone = false;
        NonPlayerCharacter faller(100, 192, 1, NonPlayerCharacter::Trigger::Touch, "HI");
        faller.tickFall(pit, 0.33f, nullptr, 512.0f);
        floorGone = true;
        for (int i = 0; i < 400; ++i) faller.tickFall(pit, 0.33f, nullptr, 512.0f);
        CHECK(faller.gone() && faller.y() <= 512.0f + 64.0f + 4.0f, "NPC fall: into a pit it is gone below the level (not falling forever)");
        CHECK(!faller.checkTrigger(faller.x(), faller.y(), 0, 0, true) && !faller.inRange() && !faller.isTalking(),
              "NPC fall: a gone NPC never talks");
    }
    {  // Beta 6: a box opened during the after-hit blink shows Mario fully; the blink is drawing only
        bool hiddenSomewhere = false, hiddenWithBox = false;
        for (int t = 1; t <= 120; ++t) {
            hiddenSomewhere = hiddenSomewhere || LevelViewer::playerBlinkHidden(t, 0, 0, false, true, t, false);
            hiddenWithBox = hiddenWithBox || LevelViewer::playerBlinkHidden(t, 0, 0, false, true, t, true) ||
                            LevelViewer::playerBlinkHidden(0, 0, 40, false, true, t, true);
        }
        CHECK(hiddenSomewhere && !hiddenWithBox, "Blink: invincible Mario blinks, but never while a dialogue box is open");
        CHECK(LevelViewer::playerBlinkHidden(2, 0, 0, false, true, 0, false), "Blink: the off frame without a box is still off");
    }
    {  // Beta 6 debris (Demo 2.1 FUN_004c7180 / FUN_004ccf40)
        float vy = -6.0f;
        int ticks = 0;
        while (vy < 4.0f) { vy = LevelViewer::brickDebrisNextVy(vy); ++ticks; }
        CHECK(ticks == 40, "Brick debris: +0.25 a tick from -6 to 4 (40 ticks)");
        for (int i = 0; i < 500; ++i) vy = LevelViewer::brickDebrisNextVy(vy);
        CHECK(vy == 5.0f, "Brick debris: then +0.01, at most 5.0");
        CHECK(LevelViewer::cratePieceBounces(true, false, 0.0f, 200.0f, 2.0f), "Crate piece: bounce byte, first landing -> bounces");
        CHECK(!LevelViewer::cratePieceBounces(true, true, 200.0f, 200.0f, 2.0f), "Crate piece: same ground again -> falls through");
        CHECK(!LevelViewer::cratePieceBounces(false, false, 0.0f, 200.0f, 2.0f), "Crate piece: no bounce byte -> falls through (no resting)");
        CHECK(LevelViewer::cratePieceBounces(true, true, 200.0f, 150.0f, 2.0f), "Crate piece: higher ground -> bounces again");
    }
    CHECK(npc.facesPlayer() && NonPlayerCharacter(0, 0, 1).facesPlayer(), "NPC: characters (neoarc, Toad) turn to face Mario");
    CHECK(!NonPlayerCharacter(0, 0, NonPlayerCharacter::kNpcSignBoard).facesPlayer(), "NPC: a Sign Board never flips with Mario");
    {  // Talk range (v7.8 vf38): |dy| < 24, |dx| < 32 (Touch) / 24 (Up); Mario on the tile beside the NPC can talk
        NonPlayerCharacter up(160, 208, 1, NonPlayerCharacter::Trigger::UpButton, "Hi");
        CHECK(!up.checkTrigger(160 - 16, 208, 12, 16, false) && up.inRange(), "Talk range: one tile beside an Up NPC is in range (prompt shows at once)");
        CHECK(up.checkTrigger(160 - 16, 208, 12, 16, true) && up.isTalking(), "Talk range: Up from one tile beside talks (no overlap needed)");
        up.finishTalk();
        CHECK(up.checkTrigger(160 + 23, 208, 12, 16, false) == false && up.inRange() && !up.inTalkRange(160 + 24, 208),
              "Talk range: an Up NPC reaches 23 px to the side, not 24");
        CHECK(up.inTalkRange(160, 208 - 23) && !up.inTalkRange(160, 208 - 24) && !up.inTalkRange(160, 208 + 24),
              "Talk range: less than 24 px above / below");
        NonPlayerCharacter touch(160, 208, 1, NonPlayerCharacter::Trigger::Touch, "Hi");
        CHECK(touch.inTalkRange(160 - 31, 208) && !touch.inTalkRange(160 - 32, 208), "Talk range: a Touch NPC reaches 31 px to the side");
        CHECK(touch.checkTrigger(160 + 20, 208, 12, 16, false) && touch.isTalking(), "Talk range: walking up beside a Touch NPC talks");
        NonPlayerCharacter pic(160, 208, 0, NonPlayerCharacter::Trigger::UpButton, "Hi", 0, true);
        CHECK(pic.inTalkRange(160 - 16, 208), "Talk range: picture NPCs (6052) use the same range");
        // Two touch NPCs in range in the same tick: only the nearest talks; the other waits its turn (no message lost).
        std::vector<NonPlayerCharacter> two{NonPlayerCharacter(200, 208, 1, NonPlayerCharacter::Trigger::Touch, "far"),
                                            NonPlayerCharacter(236, 208, 1, NonPlayerCharacter::Trigger::Touch, "near")};
        CHECK(startNearestTalk(two, 220, 208, false, false) == 1 && two[1].isTalking() && !two[0].isTalking(),
              "Talk: two NPCs in range at once, only the nearest (16 px against 20 px) talks");
        CHECK(startNearestTalk(two, 220, 208, false, false) == -1 && !two[0].isTalking(), "Talk: nothing else starts while one talks");
        two[1].finishTalk();
        CHECK(startNearestTalk(two, 220, 208, false, false) == 0 && two[0].isTalking() && !two[1].isTalking(),
              "Talk: after that talk the other touch NPC has its turn");
        two[0].finishTalk();
        CHECK(startNearestTalk(two, 220, 208, false, false) == -1, "Talk: then neither reopens while Mario stands there");
        std::vector<NonPlayerCharacter> ups{NonPlayerCharacter(200, 208, 1, NonPlayerCharacter::Trigger::UpButton, "a"),
                                            NonPlayerCharacter(214, 208, 1, NonPlayerCharacter::Trigger::UpButton, "b")};
        CHECK(startNearestTalk(ups, 210, 208, true, false) == 1 && !ups[0].isTalking(), "Talk: one Up press talks to the nearest Up NPC only");
        // A message-less decoration NPC (nearer) beside a real one: it never talks, never blocks, later talks still work.
        std::vector<NonPlayerCharacter> deco{NonPlayerCharacter(214, 208, 1, NonPlayerCharacter::Trigger::Touch, ""),
                                             NonPlayerCharacter(232, 208, 1, NonPlayerCharacter::Trigger::Touch, "real")};
        CHECK(startNearestTalk(deco, 220, 208, false, false) == 1 && deco[1].isTalking() && !deco[0].isTalking(),
              "Talk: an empty-message NPC is never picked; the real one beside it talks");
        deco[1].finishTalk();
        startNearestTalk(deco, 500, 208, false, false);  // Mario walks away...
        CHECK(startNearestTalk(deco, 220, 208, false, false) == 1 && deco[1].isTalking(), "Talk: ...and back: the real NPC talks again");
        deco[1].finishTalk();
        deco[0].startTalk();  // an empty NPC left talking (old state) must not block the others
        startNearestTalk(deco, 500, 208, false, false);
        CHECK(!deco[0].isTalking() && startNearestTalk(deco, 220, 208, false, false) == 1,
              "Talk: a stuck empty-message talk is ended and does not block later talks");
    }
    {  // Facing modes (Beta 6): Auto / When talking / Off; LookAt and the old MVRFacePlayer mapped
        using F = NonPlayerCharacter::Facing;
        NonPlayerCharacter toad(100, 200, 1, NonPlayerCharacter::Trigger::UpButton, "Hi");
        toad.setFacing({F::Auto, false});
        CHECK(toad.flipped(50) && !toad.flipped(150), "NPC facing Auto: always turns toward Mario (mirrored when he is on the left)");
        toad.setFacing({F::WhenTalking, false});
        CHECK(!toad.flipped(50), "NPC facing When talking: keeps its own side while not talking");
        toad.startTalk();
        CHECK(toad.flipped(50) && !toad.flipped(150), "NPC facing When talking: turns toward Mario while talking");
        toad.finishTalk();
        CHECK(!toad.flipped(50), "NPC facing When talking: back to its own side after the talk");
        toad.setFacing({F::Off, true});
        CHECK(toad.flipped(150) && toad.flipped(50), "NPC facing Off: never turns (LookAt 2 = faces left)");
        NonPlayerCharacter sign(100, 200, NonPlayerCharacter::kNpcSignBoard, NonPlayerCharacter::Trigger::Touch, "READ");
        sign.setFacing({F::Auto, true});
        CHECK(!sign.flipped(50) && !sign.flipped(150), "NPC facing: a Sign Board never turns, whatever is set (v7.8 draw)");
        NonPlayerCharacter pic(100, 200, 0, NonPlayerCharacter::Trigger::UpButton, "Hi", 0, true);
        pic.setFacing(npcFacingOf({{"Type", 6052}, {"LookAt", 2}, {"Message", "Hi"}}));
        CHECK(pic.facing() == F::Off && !pic.flipped(150) && !pic.flipped(50),
              "NPC facing: an old picture NPC (no MVRFacing / MVRFacePlayer; TV Land's LookAt 2) is Off, never mirrored");
        pic.setFacing(npcFacingOf({{"Type", 6052}, {"Message", "Hi"}}));
        CHECK(pic.facing() == F::Off && !pic.flipped(50), "NPC facing: a picture NPC with no keys at all is Off (text in pictures stays readable)");
        pic.setFacing(npcFacingOf({{"Type", 6052}, {"MVRFacing", 0}, {"Message", "Hi"}}));
        CHECK(pic.facing() == F::Auto && pic.flipped(50), "NPC facing: a picture NPC set to Auto in the editor turns");
        pic.setFacing(npcFacingOf({{"Type", 6052}, {"MVRFacePlayer", true}}));
        CHECK(pic.facing() == F::Auto, "NPC facing: a picture NPC with the old MVRFacePlayer on turns");
        auto mode = [](const nlohmann::json& o) { return npcFacingOf(o).mode; };
        CHECK(mode({{"Message", "Hi"}}) == F::Auto && mode(nlohmann::json::object()) == F::Off && mode({{"LookAt", 1}}) == F::Auto &&
              mode({{"LookAt", 3}, {"Message", "x"}}) == F::Off && !npcFacingOf({{"LookAt", 3}}).left,
              "NPC facing from LookAt: 0 (default) Auto with a message, 1 Auto, 2 / 3 Off left / right (Demo 2.1 / v7.8)");
        CHECK(mode({{"MVRFacePlayer", false}, {"Message", "x"}}) == F::Off && mode({{"MVRFacePlayer", true}, {"LookAt", 3}}) == F::Auto &&
              mode({{"MVRFacing", 1}, {"MVRFacePlayer", false}, {"LookAt", 3}}) == F::WhenTalking,
              "NPC facing: MVRFacing wins, then the old MVRFacePlayer, then LookAt");
        nlohmann::json old = {{"Type", 6032}, {"MVRFacePlayer", false}};
        CHECK(migrateFacingKey(old) == 1 && old.value("MVRFacing", -1) == 2 && !old.contains("MVRFacePlayer"),
              "NPC facing: MVRFacePlayer false migrates to MVRFacing 2 (Off)");
        nlohmann::json on = {{"Type", 6032}, {"MVRFacePlayer", true}};
        CHECK(migrateFacingKey(on) == 1 && on.value("MVRFacing", -1) == 0 && migrateFacingKey(on) == 0, "NPC facing: MVRFacePlayer true migrates to Auto, once");
        nlohmann::json num0 = {{"Type", 6032}, {"MVRFacePlayer", 0}}, num1 = {{"Type", 6032}, {"MVRFacePlayer", 1.0}};
        CHECK(migrateFacingKey(num0) == 1 && num0.value("MVRFacing", -1) == 2 && migrateFacingKey(num1) == 1 &&
              num1.value("MVRFacing", -1) == 0 && !num1.contains("MVRFacePlayer"),
              "NPC facing: a numeric MVRFacePlayer migrates too (0 = Off, non-zero = Auto)");
        CHECK(npcFacingOf({{"LookAt", 4}, {"X", -16.0}}).left && !npcFacingOf({{"LookAt", 4}, {"X", -32.0}}).left &&
              npcFacingOf({{"LookAt", 4}, {"X", 1.0e300}}).mode == F::Off && npcFacingOf({{"LookAt", 1.0e300}, {"Message", "x"}}).mode == F::Auto &&
              npcFacingOf({{"MVRFacePlayer", 0.5}}).mode == F::Auto,
              "NPC facing: negative / huge X and LookAt read safely (random side from the tile column)");
        nlohmann::json ed = {{"Type", 6052}, {"LookAt", 2}, {"MVRFacePlayer", true}};
        setNpcFacingKeys(ed, 2);
        CHECK(ed.value("MVRFacing", -1) == 2 && ed.value("LookAt", -1) == 2 && !ed.contains("MVRFacePlayer"),
              "NPC facing (editor): Off keeps the side in the original's LookAt, the old key goes");
        setNpcFacingKeys(ed, 1);
        CHECK(ed.value("MVRFacing", -1) == 1 && ed.value("LookAt", -1) == 2, "NPC facing (editor): When talking keeps the stored side (LookAt 2)");
        setNpcFacingKeys(ed, 3);
        CHECK(ed.value("MVRFacing", -1) == 0 && ed.value("LookAt", -1) == 1, "NPC facing (editor): Auto (wraps around) writes LookAt 1 when needed");
        setNpcFacingKeys(ed, 1);
        CHECK(ed.value("LookAt", -1) == 0, "NPC facing (editor): When talking after Auto writes LookAt 0 (no side stored)");
        nlohmann::json rnd = {{"Type", 6032}, {"LookAt", 5}, {"Message", "x"}};
        setNpcFacingKeys(rnd, 2);
        CHECK(rnd.value("LookAt", -1) == 5, "NPC facing (editor): Off keeps the original's random look (LookAt 5)");
        setNpcFacingKeys(rnd, 1);
        CHECK(rnd.value("LookAt", -1) == 5, "NPC facing (editor): When talking keeps the random look too");
        nlohmann::json plain = {{"Type", 6032}, {"Message", "x"}};
        setNpcFacingKeys(plain, 0);
        CHECK(!plain.contains("LookAt") && plain.value("MVRFacing", -1) == 0,
              "NPC facing (editor): Auto with a message does not write LookAt (the original's default 0 turns already)");
        setNpcFacingKeys(plain, 2);
        CHECK(plain.value("LookAt", -1) == 3, "NPC facing (editor): Off with no side stored writes LookAt 3 (faces right)");
    }
    {  // 6052 pictures: idle list every PixelArtDelay ticks (default 16), the talk list while talking
        NonPlayerCharacter pic(0, 0, 0, NonPlayerCharacter::Trigger::UpButton, "Hi", 0, true);
        pic.setPixelArtIds(NonPlayerCharacter::splitIds("Imported_6"));
        pic.setTalkPixelArtIds(NonPlayerCharacter::splitIds("Imported_6, Imported_5"));
        CHECK(pic.pixelArtDelay() == 16 && pic.pixelArtId(0) == "Imported_6" && pic.pixelArtId(40) == "Imported_6",
              "NPC (PixelArt): idle picture, PixelArtDelay default 16 (Demo 2.1)");
        pic.startTalk();
        CHECK(pic.pixelArtId(0) == "Imported_6" && pic.pixelArtId(16) == "Imported_5" && pic.pixelArtId(32) == "Imported_6",
              "NPC (PixelArt): PixelArtID-Talk animates while talking, one picture every 16 ticks");
        CHECK(pic.pixelArtId(16, true) == "Imported_6", "NPC (PixelArt): the idle list is still there (fallback for missing talk pictures)");
        pic.setPixelArtDelay(10);
        CHECK(pic.pixelArtId(10) == "Imported_5" && pic.pixelArtId(9) == "Imported_6", "NPC (PixelArt): PixelArtDelay 10 (TV Land) steps every 10 ticks");
        pic.finishTalk();
        CHECK(pic.pixelArtId(10) == "Imported_6", "NPC (PixelArt): back to the idle picture after the talk");
        CHECK(NonPlayerCharacter::splitIds(" a ,, b ").size() == 2, "NPC (PixelArt): comma lists trimmed, empty parts dropped");
        // An internet level with PixelArtDelay 1073741824 and 4 pictures: n * delay used to overflow to 0 (divide by zero).
        NonPlayerCharacter huge(0, 0, 0, NonPlayerCharacter::Trigger::UpButton, "Hi", 0, true);
        huge.setPixelArtIds(NonPlayerCharacter::splitIds("a,b,c,d"));
        huge.setPixelArtDelay(1073741824);
        CHECK(huge.pixelArtDelay() == 0x7fff && huge.pixelArtId(0) == "a" && huge.pixelArtId(2147483647) == "c" /* (2^31-1) / 0x7fff = 65538, % 4 = 2 */ &&
              huge.pixelArtId(0x7fff) == "b",
              "NPC (PixelArt): PixelArtDelay 1073741824 with 4 pictures is clamped to 0x7fff, no overflow / crash");
        StageGizmo hg{6044, 0, 0, true};
        hg.ids = {"a", "b", "c", "d"};
        hg.delay = 1073741824;
        hg.animBase = 2147483647;
        hg.age = 2147483647;
        CHECK(hg.animFrame() >= 0 && hg.animFrame() < 4, "Animated Pixel Art: a huge Delay / AnimationBase stays a valid frame");
    }
    {
        NonPlayerCharacter still(0, 0, 1);
        still.setFacePlayer(false);
        CHECK(!still.facesPlayer() && !still.flipped(-100), "NPC: facing Off (setFacePlayer false) keeps its drawn facing (b6 #31)");
    }

    // 8001 / 8005 / 8006 / 8007 Yoshi, 8004 Shoe, 8003 Clown Car, 9001/9002 Helmets
    // Yoshi (Demo 2.1 rules, Vehicles.h). Mount: falling, feet in the upper half of his 16 x 16 box, x inside it [C].
    YoshiVehicle gy(100, 200);
    CHECK(gy.canMount(100, 190, 2.0f) && !gy.canMount(100, 190, -1.0f) && !gy.canMount(100, 196, 2.0f) && !gy.canMount(100, 182, 2.0f) &&
              !gy.canMount(109, 190, 2.0f),
          "Yoshi: mounts when Mario falls with his feet in the upper half of the box (FUN_00563290)");
    {
        YoshiVehicle baby(100, 200);
        baby.setBaby(true);
        CHECK(baby.baby() && !baby.canMount(100, 190, 2.0f), "Baby Yoshi (IsBaby): cannot be ridden (Yoshi::vfunction194)");
    }
    gy.mount();
    gy.syncRider(120, 190, -1);
    CHECK(gy.mounted() && nearf(gy.x(), 119) && nearf(gy.y(), 190) && gy.facing() == -1, "Yoshi: rider sits 1 px toward his back (FUN_00506a40)");
    CHECK(nearf(gy.riderLift(false), 13.0f) && nearf(gy.riderLift(true), 8.0f), "Yoshi: rider drawn 13 px up, 8 crouching");
    CHECK(nearf(YoshiVehicle::kRideHeight, 28.0f) && nearf(YoshiVehicle::kRideCrouch, 24.0f) && nearf(YoshiVehicle::kRideWidth, 12.0f),
          "Yoshi: Yoshi + rider body is 12 x 28, 24 crouched (FUN_0050bbd0)");
    gy.dismount();
    CHECK(!gy.mounted() && !gy.canMount(gy.x(), gy.y() - 12, 2.0f), "Yoshi: Up + Jump frees him; no instant re-mount");
    for (int i = 0; i < 31; ++i) gy.tick(0.0f, 1000.0f);
    CHECK(gy.canMount(gy.x(), gy.y() - 12, 2.0f), "Yoshi: can be ridden again");
    // Hit while riding: Yoshi runs off (state 4, at least 1 px a tick) and stays catchable (FUN_00506c70)
    YoshiVehicle hy(100, 200);
    hy.mount();
    hy.syncRider(100, 200, -1);
    hy.hurtRunOff();
    for (int i = 0; i < 40; ++i) hy.tick(0.0f, 200.0f);
    CHECK(!hy.mounted() && hy.runaway() && nearf(hy.vx(), -1.0f) && hy.x() < 70.0f && !hy.gone(), "Yoshi: a hit sends him running off, not gone");
    CHECK(hy.canMount(hy.x(), hy.y() - 12, 2.0f), "Yoshi: a running Yoshi can be caught and ridden again");
    YoshiVehicle ky(100, 200);
    ky.knock(true);
    CHECK(nearf(ky.vx(), -3.0f) && nearf(ky.vy(), -2.0f), "Yoshi: knocked with x-speed 3, y-speed -2 (msg 0x37)");
    // Ground: lands on a solid tile row
    YoshiVehicle fy(40, 100);
    for (int i = 0; i < 200; ++i) fy.tick(0.15f, 1000.0f, [](int, int ty) { return ty >= 13; });
    CHECK(nearf(fy.y(), 208.0f), "Yoshi: falls onto solid ground");
    // Tongue (FUN_004532f0): +4 a tick for 8 ticks (32), holds to 12, -4 from 13, gone at 21
    YoshiVehicle ty(100, 200);
    CHECK(ty.startTongue() && !ty.startTongue(), "Yoshi tongue: one at a time");
    CHECK(nearf(ty.tongueTipX(), 119.0f) && nearf(ty.tongueTipY(), 190.0f), "Yoshi tongue: starts at x + 19, y - 10");
    ty.tick(0.0f, 1000.0f);
    CHECK(ty.tongueOut() && nearf(ty.tongueLength(), 4.0f), "Yoshi tongue: +4 per tick");
    for (int i = 0; i < 12; ++i) ty.tick(0.0f, 1000.0f);
    CHECK(nearf(ty.tongueLength(), 32.0f), "Yoshi tongue: 32 px at most, held to tick 12");
    ty.tick(0.0f, 1000.0f);
    CHECK(nearf(ty.tongueLength(), 28.0f), "Yoshi tongue: -4 per tick from tick 13");
    for (int i = 0; i < 8; ++i) ty.tick(0.0f, 1000.0f);
    CHECK(!ty.tongueOut() && nearf(ty.tongueLength(), 0.0f), "Yoshi tongue: gone at tick 21");
    // A Koopa stays in the mouth (362 ticks); a Goomba is swallowed at once (20-tick cooldown)
    ty.startTongue();
    ty.tick(0.0f, 1000.0f);
    ty.catchWithTongue(3002, 1, true);
    for (int i = 0; i < 25; ++i) ty.tick(0.0f, 1000.0f);
    CHECK(ty.hasMouthItem() && ty.mouthItem() == 3002 && ty.mouthKind() == 1 && ty.mouthTimer() > 300, "Yoshi: a caught Koopa stays in the mouth");
    CHECK(!ty.startTongue(), "Yoshi tongue: no tongue with a full mouth (Run spits)");
    CHECK(ty.spit() == 3002 && !ty.hasMouthItem() && ty.attackPose(), "Yoshi: spit empties the mouth");
    YoshiVehicle sy(100, 200);
    sy.startTongue();
    sy.tick(0.0f, 1000.0f);
    sy.catchWithTongue(3001, 0, false);
    for (int i = 0; i < 25; ++i) sy.tick(0.0f, 1000.0f);
    CHECK(!sy.hasMouthItem() && sy.takeSwallow() && !sy.startTongue(), "Yoshi: a Goomba is swallowed at once, then a short cooldown");
    for (int i = 0; i < 20; ++i) sy.tick(0.0f, 1000.0f);
    CHECK(sy.startTongue(), "Yoshi: the tongue is back after the 20-tick swallow cooldown");
    YoshiVehicle ay(100, 200);
    ay.setMouthItem(3002, 1);
    for (int i = 0; i < YoshiVehicle::kMouthTicks; ++i) ay.tick(0.0f, 1000.0f);
    CHECK(!ay.hasMouthItem() && ay.takeSwallow(), "Yoshi: a held enemy is swallowed after 362 ticks");
    // Colours (type id tests, Demo FUN_005091f0 / FUN_00509e10 / FUN_00505bf0)
    YoshiVehicle ry(100, 200, YoshiVehicle::Color::Red), gn(100, 200, YoshiVehicle::Color::Green);
    YoshiVehicle yy(100, 200, YoshiVehicle::Color::Yellow), by(100, 200, YoshiVehicle::Color::Blue);
    CHECK(ry.spitsFire(3002) && !gn.spitsFire(3002) && gn.spitsFire(0xbbf), "Yoshi Red: enemies come out as fire; any colour spits a Podoboo as fire");
    CHECK(YoshiVehicle::fireCount(true) == 3 && YoshiVehicle::fireCount(false) == 1, "Yoshi Red: three fireballs for a Fire Mario rider");
    CHECK(!yy.shocksOnLanding(), "Yoshi Yellow: no shock waves with an empty mouth");
    yy.setMouthItem(3002, 1);
    gn.setMouthItem(3002, 1);
    CHECK(yy.shocksOnLanding() && !gn.shocksOnLanding(), "Yoshi Yellow: landing with an enemy in the mouth shakes the ground");
    CHECK(!by.canFlutter(), "Yoshi Blue: no flutter with an empty mouth");
    by.setMouthItem(3002, 1);
    const float fv = by.startFlutter(2.0f);
    CHECK(by.canFlutter() && by.fluttering() && nearf(fv, -1.5f), "Yoshi Blue: a jump with an enemy flutters (vy +1.5, clamped to -1.5)");
    float v1 = fv;
    for (int i = 0; i < 12; ++i) v1 = by.flutterStep(false);
    CHECK(nearf(v1, -1.5f + 12 * 0.1f, 0.02f) && by.flutterRestartable(), "Yoshi Blue: 0.1 a tick for the first 12 ticks");
    for (int i = 0; i < 40; ++i) v1 = by.flutterStep(false);
    CHECK(nearf(v1, 2.0f), "Yoshi Blue: then 0.25 a tick up to a 2.0 fall");
    by.flutterStep(true);
    CHECK(!by.fluttering(), "Yoshi Blue: landing ends the flutter");
    // 2019 / v7.8 two-part Yoshi art (Vehicles.h yoshiParts, v7.8 FUN_005a7c50 / FUN_005a7f70 / FUN_005a8220): never the
    // cloud (frame 0) or the egg (1-2), bodies 7-13, heads 14-24.
    {
        bool sane = true;
        for (int pose = 0; pose < 5; ++pose)
            for (int ridden = 0; ridden < 2; ++ridden)
                for (int t = 0; t < 30; ++t) {
                    const YoshiParts q = yoshiParts(static_cast<YoshiPose>(pose), ridden != 0, t, t, t % 7 == 0, t % 11 == 0);
                    sane = sane && q.body >= 7 && q.body <= 13 && q.head >= 14 && q.head <= 24;
                }
        CHECK(sane, "Yoshi art: every pose uses body frames 7-13 and head frames 14-24, never the cloud or the egg");
        const YoshiParts stand = yoshiParts(YoshiPose::Idle, true, 0, 0, false, false);
        CHECK(stand.body == 8 && stand.head == 14 && stand.hx == 6 && stand.hy == -16, "Yoshi art: ridden stand = body 8, head 14 at (6, -16)");
        const YoshiParts jump = yoshiParts(YoshiPose::Jump, true, 0, 0, false, false);
        CHECK(jump.body == 12 && jump.head == 15, "Yoshi art: ridden jump = body 12, head 15");
        CHECK(yoshiParts(YoshiPose::Walk, true, 0, 1, false, false).body == 10 && yoshiParts(YoshiPose::Walk, true, 0, 1, false, false).hy == -15,
              "Yoshi art: walk cycle 9 / 10 / 8 with the head following the body");
        CHECK(yoshiParts(YoshiPose::Idle, true, 0, 0, true, false).head == 18, "Yoshi art: mouth full = head 18");
    }

    GoombaShoe shoe(100, 200);
    shoe.mount();
    CHECK(shoe.spikeImmune(), "GoombaShoe: grants immunity to spikes when mounted");
    ClownCar cc(100, 100);
    cc.mount();
    cc.tickFlight(1, -1);
    CHECK(cc.vx() > 0 && cc.vy() < 0, "ClownCar: accelerates in 8 directions");
    ShellHelmet spinyHelm(100, 100, ShellHelmet::Kind::Spiny);
    spinyHelm.equip();
    CHECK(spinyHelm.protectsHead() && spinyHelm.spikesOverhead(), "ShellHelmet: Spiny helmet protects and spikes overhead");

    // B7 wearables (all rules [guess], see docs/object_index.md "B7 wearables")
    GoombaShoe gsh(100, 208);
    CHECK(gsh.canMount(100, 193, 2.0f) && !gsh.canMount(100, 193, -1.0f) && !gsh.canMount(140, 193, 2.0f),
          "Goomba's Shoe: mounts only when Mario lands on it from above");
    gsh.mount();
    int hops = 0;
    for (int i = 0; i < 60; ++i) hops += gsh.hopDue(true, true);
    CHECK(hops == 6 && !gsh.hopDue(false, true), "Goomba's Shoe: hops every 10 ticks of walking, never in the air (Demo 2.1)");
    for (int i = 0; i < 60; ++i) hops += gsh.hopDue(true, false);
    CHECK(hops == 6 && nearf(GoombaShoe::kHopVy, -2.5f), "Goomba's Shoe: standing still it does not hop");
    gsh.dismount();
    CHECK(!gsh.mounted() && !gsh.canMount(100, 193, 2.0f), "Goomba's Shoe: dismount blocks an instant re-mount");
    for (int i = 0; i < 30; ++i) gsh.tick();
    CHECK(gsh.canMount(100, 193, 2.0f), "Goomba's Shoe: can be mounted again after the cooldown");
    GoombaShoe wsh(100, 208, GoombaShoe::Type::Stiletto, true, true);
    CHECK(wsh.type() == GoombaShoe::Type::Stiletto && wsh.winged() && wsh.powerUp(), "Goomba's Shoe: ShoeType 1 = Stiletto, Winged, PowerUp kept");
    CHECK(wsh.flutter(2.0f, false, true) == 2.0f, "Winged shoe: no flutter while not ridden");
    wsh.mount();
    CHECK(wsh.flutter(2.0f, false, true) == 1.0f && wsh.flutter(1.4f, false, true) == 1.4f && wsh.flutter(2.0f, false, false) == 2.0f &&
              wsh.flutter(2.0f, true, true) == 2.0f,
          "Winged shoe: Jump held while falling at 1.5+ sets the fall to 1.0 (state 0x46 [C])");
    CHECK(GoombaShoe(0, 0).flutter(2.0f, false, true) == 2.0f, "plain shoe: no flutter");
    ClownCar cr(100, 200);
    CHECK(cr.canMount(100, 185, 2.0f) && !cr.canMount(100, 185, -1.0f) && !cr.canMount(130, 185, 2.0f),
          "Clown Car: mounts only when Mario lands on it from above");
    cr.mount();
    for (int i = 0; i < 20; ++i) cr.tickFlight(0, -1);
    CHECK(cr.y() < 190.0f, "Clown Car: holding Jump rises");
    ClownCar sinkCar(100, 200);
    sinkCar.mount();
    sinkCar.tickFlight(0, 0);
    CHECK(sinkCar.vy() > 0.0f, "Clown Car: with no Jump it sinks slowly");
    ClownCar hv(100, 200);
    hv.tickFlight(1, 1);
    CHECK(nearf(hv.x(), 100.0f) && nearf(hv.y(), 200.0f), "Clown Car: unmounted, it hovers in place");
    cr.dismount();
    CHECK(!cr.mounted() && !cr.canMount(cr.x(), cr.y() - 15.0f, 2.0f), "Clown Car: a hit knocks the rider off, the car stays");
    {   // Demo 2.1's flight: 1.5 sideways, sinks at most 1.0 by itself, bounces 2.25 off the floor and -1.2 off a wall
        const auto room = [](int tx, int ty) { return ty >= 13 || tx >= 20 ? TileCollision::Solid : TileCollision::None; };
        ClownCar f(100, 100);
        f.mount();
        float maxVx = 0, maxVy = 0, low = 0, minVy = 0;
        bool bounced = false, wall = false;
        for (int i = 0; i < 400; ++i) {
            const float x0 = f.x(), y0 = f.y();
            f.tickFlight(1, 0, 0.4f);
            maxVx = std::max(maxVx, f.vx()); maxVy = std::max(maxVy, f.vy());
            f.collide(room, x0, y0);
            wall = wall || f.vx() < -1.5f; low = std::max(low, f.y()); minVy = std::min(minVy, f.vy());
            bounced = bounced || nearf(f.vy(), -2.25f);
        }
        CHECK(maxVx <= 1.61f && maxVy <= 1.01f, "Clown Car: 1.5 sideways, falls at most 1.0");
        CHECK(bounced && low <= 208.0f && nearf(minVy, -2.25f), "Clown Car: bounces off the floor at 2.25, never into it");
        CHECK(wall && f.x() + 15.0f <= 320.0f, "Clown Car: a wall throws it back at 1.2 times its speed");
        ClownCar top(100, 60);
        top.mount();
        for (int i = 0; i < 200; ++i) top.tickFlight(0, -1, 0.4f);
        CHECK(nearf(top.y(), 36.0f), "Clown Car: stops at the top of the stage");
    }
    ShellHelmet bh(100, 100, ShellHelmet::Kind::Buzzy);
    bh.equip();
    bh.breakOff();
    CHECK(!bh.worn() && bh.broken() && !bh.protectsHead(), "ShellHelmet: one hit uses the helmet up");

    // 3032 Bowser Jr., 3042 Boom Boom, 3082 Dry Bowser (B5 bosses; numbers and [guess] labels in Bosses.h / Bowser.h)
    {
        bool st = false;
        CHECK(bossTouch(200, 200, 12, 24, 200, 180, 12, 16, true, st) && st, "bossTouch: a falling Mario landing on the box top stomps it");
        CHECK(bossTouch(200, 200, 12, 24, 215, 200, 12, 16, false, st) && !st, "bossTouch: a side touch hurts, no stomp");
        CHECK(!bossTouch(200, 200, 12, 24, 300, 200, 12, 16, true, st), "bossTouch: no contact far away");
        auto wait = [](auto& b, int n) { for (int i = 0; i < n; ++i) b.tick(100.0f, 0.4f, 240.0f); };

        // Recovered (2019 decomp): HP 5000, every hit 1700 (vf247 @ 0x005d6080), flash 16 (vf161 @ 0x0057cba0), death 5000 pts.
        CHECK(BowserJr::kHp == 5000 && BowserJr::kStompDamage == 1700 && BowserJr::kFireDamage == 800 && BowserJr::kFlash == 16,
              "BowserJr: constants HP 5000, stomp 1700, fire 800 (2.1's 17 / 8 of 50, x100), flash 16");
        CHECK(BowserJr::kDeathVy == -3.0f && BowserJr::kDeathPoints == 5000 && nearf(BowserJr::kDeathVx, 1.0f),
              "BowserJr: death vy -3.0, vx +-1.0, 5000 points");
        BowserJr bj(200, 200);
        const auto floor208 = [](int, int ty) { return ty >= 13 ? TileCollision::Solid : TileCollision::None; };
        auto run = [&](BowserJr& b, int n) { for (int i = 0; i < n; ++i) { const float x0 = b.x(); b.tick(100.0f, 0.4f, 400.0f); b.collide(floor208, 0.4f, x0); } };
        CHECK(bj.hp() == 5000 && bj.stomp() && bj.state() == BowserJr::State::Hop && bj.hp() == 3300 && bj.flash() == 16 && bj.frame() == 0x76,
              "BowserJr: 1st stomp takes 1700 of 5000 HP, flashes, and he hops into his shell (Demo 2.1 state 0x48)");
        run(bj, 60);
        CHECK(!bj.stomp() && bj.hp() == 3300, "BowserJr: no stomp counts while he hops");
        run(bj, 60);
        CHECK(bj.state() == BowserJr::State::ShellSpin && !bj.stomp(), "BowserJr: after 120 ticks he spins in his shell; no stomp there");
        CHECK(!bj.hurt() && bj.hp() == 2500, "BowserJr: a fireball still hurts him in the shell");
        float fastest = 0;
        bool sound = false;
        for (int i = 0; i < 400 && bj.state() == BowserJr::State::ShellSpin; ++i) { const float x0 = bj.x(); run(bj, 1); fastest = std::max(fastest, std::fabs(bj.x() - x0)); sound = bj.takeSpinSound() || sound; }
        CHECK(bj.state() == BowserJr::State::ShellOut && fastest > 1.7f && fastest <= 1.81f && sound, "BowserJr: spins after Mario at up to 1.8, slows down and stops");
        run(bj, 100);
        CHECK(bj.state() == BowserJr::State::Patrol && bj.frame() >= 0x73 && bj.frame() <= 0x75, "BowserJr: then walks again, in his own pictures (0x73..)");
        auto round = [&](BowserJr& b) { for (int i = 0; i < 900 && b.state() != BowserJr::State::Patrol; ++i) run(b, 1); };
        CHECK(bj.stomp() && bj.hp() == 800, "BowserJr: a stomp after that counts: 800 HP left");
        round(bj);
        CHECK(bj.stomp() && bj.defeated() && bj.flipY(), "BowserJr: the 3rd stomp defeats him (5000 - 3 x 1700 < 0)");
        for (int i = 0; i < 200 && !bj.gone(); ++i) bj.tick(100.0f, 0.5f, 240.0f);
        CHECK(bj.gone(), "BowserJr: falls out of the level after death");
        BowserJr runner(50, 200);
        wait(runner, 30);  // +0.1 a tick to 1.8 (18 ticks, 17.1 px), then 12 x 1.8 = 21.6 px: 38.7 px
        CHECK(std::fabs(runner.x() - 50.0f - 38.7f) < 0.5f, "BowserJr: walks toward Mario, +0.1 a tick up to 1.8 (vf107 [C])");
        {   // b6-smb1fix: he falls and lands (2019 BowserJunior vf62(1.0, 4.0) [C]); a wall stops his walk. He floated before.
            const auto floor13 = [](int tx, int ty) { return ty >= 13 || tx >= 20 ? TileCollision::Solid : TileCollision::None; };
            BowserJr air(100, 80);
            float maxVy = 0;
            for (int i = 0; i < 120; ++i) {
                const float px0 = air.x(), py0 = air.y();
                air.tick(100.0f, 0.5f, 400.0f);
                air.collide(floor13, 0.5f, px0);
                maxVy = std::max(maxVy, air.y() - py0);
            }
            CHECK(air.onGround() && nearf(air.y(), 208.0f) && maxVy <= BowserJr::kFallMax + 0.01f,
                  "BowserJr: placed in the air he falls (at most 4 px a tick) and stands on the ground");
            BowserJr walker(280, 208);
            for (int i = 0; i < 120; ++i) { const float px0 = walker.x(); walker.tick(600.0f, 0.5f, 400.0f); walker.collide(floor13, 0.5f, px0); }
            CHECK(walker.x() <= 20 * 16 - BowserJr::kHalfWidth + 0.01f && nearf(walker.y(), 208.0f), "BowserJr: a wall stops his walk");
            // Review fixes: a pit removes him; semi-solids are no walls; a one-tile step is climbed; slopes are walked on.
            const auto pit = [](int, int) { return TileCollision::None; };
            BowserJr faller(100, 100);
            for (int i = 0; i < 200 && !faller.gone(); ++i) { const float px0 = faller.x(); faller.tick(100.0f, 0.5f, 256.0f); faller.collide(pit, 0.5f, px0); }
            CHECK(faller.gone(), "BowserJr: falling into a pit (past the stage bottom + 64) removes him");
            const auto semiCol = [](int tx, int ty) {
                return ty >= 13 ? TileCollision::Solid : tx == 20 && ty == 12 ? TileCollision::SemiSolid : TileCollision::None;
            };
            BowserJr passer(280, 208);
            for (int i = 0; i < 60; ++i) { const float px0 = passer.x(); passer.tick(600.0f, 0.5f, 400.0f); passer.collide(semiCol, 0.5f, px0); }
            CHECK(passer.x() > 20 * 16 + 16, "BowserJr: a semi-solid tile is not a wall");
            const auto step = [](int tx, int ty) { return ty >= 13 || (tx >= 20 && ty == 12) ? TileCollision::Solid : TileCollision::None; };
            BowserJr climber(280, 208);
            for (int i = 0; i < 60; ++i) { const float px0 = climber.x(); climber.tick(600.0f, 0.5f, 400.0f); climber.collide(step, 0.5f, px0); }
            CHECK(climber.x() > 20 * 16 + 16 && nearf(climber.y(), 192.0f), "BowserJr: climbs a one-tile step instead of being pinned");
            const auto slope = [](int tx, int ty) {  // a 45-degree "/" at tile 20 row 12, a raised floor after it
                if (ty >= 13 || (tx >= 21 && ty == 12)) return TileCollision::Solid;
                return tx == 20 && ty == 12 ? TileCollision::SlopeSteepUp : TileCollision::None;
            };
            BowserJr up(300, 208);
            bool onSurface = false;
            for (int i = 0; i < 60; ++i) {
                const float px0 = up.x();
                up.tick(600.0f, 0.5f, 400.0f);
                up.collide(slope, 0.5f, px0);
                onSurface = onSurface || (up.onGround() && up.y() > 193.0f && up.y() < 207.0f);
            }
            CHECK(onSurface && up.x() > 21 * 16 + 16 && nearf(up.y(), 192.0f), "BowserJr: walks up a slope on its surface onto the floor above");
        }
        BowserJr fire(0, 0);
        CHECK(!fire.hurt(BowserJr::kFireDamage) && fire.hp() == 4200, "BowserJr: a fireball takes 800");
        // Throws (vf57 / vf52 [C]): a fireball every 120 ticks (the first at tick 60), none without CanFire; with
        // CanThrowHammer, hammers on ticks 40, 60, 80, 100 of each 160-tick phase.
        BowserJr thrower(100, 200);
        int firstFire = -1, fires = 0;
        for (int i = 1; i <= 300; ++i) { thrower.tick(100.0f, 0.4f, 240.0f); if (thrower.takeFireball()) { ++fires; if (firstFire < 0) firstFire = i; } }
        CHECK(firstFire == 60 && fires == 3 && thrower.state() == BowserJr::State::Patrol,
              "BowserJr: throws a fireball at tick 60, then every 120 ticks (timer 0x78, fire at 0x3c)");
        BowserJr quiet(100, 200);
        quiet.setAttacks(false, true, false);
        int hammers = 0, quietFires = 0;
        for (int i = 0; i < 160; ++i) { quiet.tick(100.0f, 0.4f, 240.0f); quietFires += quiet.takeFireball(); hammers += quiet.takeHammer(); }
        CHECK(quietFires == 0 && hammers == 4, "BowserJr: CanFire off throws no fireball; CanThrowHammer throws 4 hammers a phase");

        // Recovered (2019 decomp vf45 @ 0x00580a70): stomp +3 and 100 points, hit +1, kill 2000 points, death vy -3.0.
        CHECK(BoomBoom::kHp == 75 && BoomBoom::kStompDamage == 25 && BoomBoom::kStompPoints == 100 && BoomBoom::kKillPoints == 2000 &&
                  BoomBoom::kFlash == 16,
              "BoomBoom: Demo 2.1 HP 75, a stomp takes 25; 100 points; kill 2000 points; flash 16");
        CHECK(nearf(BoomBoom::kChargeSpeed, 3.0f) && nearf(BoomBoom::kChargeVy, -6.0f) && nearf(BoomBoom::kGravity, 0.15f),
              "BoomBoom: charge 3.0, jump -6.0, gravity 0.15 (vf57 @ 0x00581490)");
        const auto bbFloor = [](int, int ty) { return ty >= 13 ? TileCollision::Solid : TileCollision::None; };
        auto bbRun = [&](BoomBoom& b, int n) { for (int i = 0; i < n; ++i) { const float x0 = b.x(); b.tick(100.0f, 0.4f, 400.0f); b.collide(bbFloor, 0.4f, x0, 400.0f); } };
        auto bbRound = [&](BoomBoom& b) { bbRun(b, 1); for (int i = 0; i < 400 && b.state() != BoomBoom::State::Charge; ++i) bbRun(b, 1); };
        BoomBoom bm(200, 208);
        CHECK(bm.stomp() && bm.stomped() && !bm.spiked() && bm.hp() == 50 && !bm.stomp(), "BoomBoom: a stomp flattens him; no second stomp there");
        bbRun(bm, 81);
        CHECK(bm.spiked() && !bm.stomp() && !bm.hurt(17) && bm.phase() == 1, "BoomBoom: 81 ticks later he is in the spiked shell, which turns everything away");
        bbRun(bm, 101);
        CHECK(bm.state() == BoomBoom::State::Charge && bm.y() < 208.0f && nearf(bm.walkSpeed(), 2.0f),
              "BoomBoom: 101 ticks later he hops out of it, in phase 1 (walk 2.0, vf52 [C])");
        {
            BoomBoom lone(200, 208);
            int hides = 0;
            for (int i = 0; i < 430; ++i) { bbRun(lone, 1); hides += lone.spiked(); }
            CHECK(hides > 0 && lone.phase() == 0, "BoomBoom: left alone he hides after 420 ticks of walking, no angrier for it");
        }
        bm.stomp(); bbRound(bm);
        CHECK(bm.hp() == 25 && !bm.defeated() && bm.phase() == 2 && nearf(bm.walkSpeed(), 2.5f),
              "BoomBoom: second stomp, HP 25, phase 2 (walk 2.5)");
        {
            BoomBoom jumper = bm;  // phase 2 jumps after 60+ ticks on the ground (vy -6.0)
            float top = jumper.y();
            const auto flat = [](int, int ty) { return ty * 16 >= 208 ? TileCollision::Solid : TileCollision::None; };
            float leapSpeed = 0;
            for (int i = 0; i < 320; ++i) {
                const float px0 = jumper.x();
                jumper.tick(100.0f, 0.4f, 400.0f);
                jumper.collide(flat, 0.4f, px0, 400.0f);
                if (jumper.y() < top) { top = jumper.y(); leapSpeed = std::fabs(jumper.x() - px0); }
            }
            CHECK(top < 208 - 80 && nearf(leapSpeed, 3.0f), "BoomBoom: in phase 2, after 180 ticks of walking and 60 of crouching, he leaps at Mario (3.0, -6.0)");
        }
        bm.stomp();
        CHECK(!bm.defeated() && bm.stomped() && bm.hp() == 0, "BoomBoom: the 3rd stomp leaves him flat with HP 0");
        bbRun(bm, 161);
        CHECK(bm.defeated() && bm.takeBurst() && !bm.takeBurst(), "BoomBoom: 161 ticks later he is beaten");
        BoomBoom wing(200, 200, true);
        for (int i = 0; i < 2; ++i) { wing.stomp(); bbRound(wing); }
        wing.stomp(); bbRun(wing, 161);
        CHECK(wing.winged() && wing.defeated(), "BoomBoom: Winged adds no HP in 2.1, three stomps");
        BoomBoom big(200, 200, false, true);  // PowerUp (+0x7c): 12 a stomp, 75 -> 3 after six
        for (int i = 0; i < 6; ++i) { big.stomp(); bbRound(big); }
        CHECK(!big.defeated() && big.hp() == 3, "BoomBoom: PowerUp takes 12 a stomp; six leave 3");
        big.stomp(); bbRun(big, 161);
        CHECK(big.defeated(), "BoomBoom: the seventh stomp defeats the PowerUp one");
        {  // 2026-12-25: a Piranha Plant stands on its pipe's middle (PipePlant.h; "my first level" had one on the left half)
            nlohmann::json st = {{"MapObject", {{{"Type", 1001}, {"X", 22}, {"Y", 11}, {"Length", 2}, {"Direction", 1}}}},
                                 {"Enemy", {{{"Type", 3003}, {"X", 360.0}, {"Y", 176.0}}}}};
            double px = 0, py = 0;
            CHECK(pipeplant::spotFor(st, 22, 10, px, py) && px == 368 && py == 176 && pipeplant::spotFor(st, 23, 12, px, py) && px == 368,
                  "Plant: put on either half of a pipe, or on its body, it goes to the mouth's middle");
            CHECK(!pipeplant::spotFor(st, 24, 10, px, py) && !pipeplant::spotFor(st, 22, 9, px, py), "Plant: beside or well above the pipe it stays where it was put");
            CHECK(pipeplant::centredX(st, st["Enemy"][0]) == 368, "Plant: a saved one on half the mouth is shown and played centred");
            st["Enemy"].push_back({{"Type", 3003}, {"X", 376.0}, {"Y", 176.0}});
            CHECK(pipeplant::centredX(st, st["Enemy"][0]) == 360, "Plant: two side by side on one pipe stay as designed");
            st["Enemy"] = {{{"Type", 3001}, {"X", 360.0}, {"Y", 176.0}}};
            CHECK(pipeplant::centredX(st, st["Enemy"][0]) == 360, "Plant: a Goomba on a pipe is not moved");
        }
        {  // 2026-12-25: placed in the air he falls and lands, a wall stops him, a pit takes him (FUN_00490890 / FUN_004907c0 [C])
            const auto room = [](int tx, int ty) { return ty >= 13 || tx >= 20 ? TileCollision::Solid : TileCollision::None; };
            BoomBoom air(200, 80);
            for (int i = 0; i < 300; ++i) { const float px0 = air.x(); air.tick(900.0f, 0.4f, 400.0f); air.collide(room, 0.4f, px0, 400.0f); }
            CHECK(nearf(air.y(), 208.0f) && air.onGround(), "BoomBoom: placed in the air he falls and stands on the floor");
            CHECK(nearf(air.x(), 320.0f - BoomBoom::kHalfWidth), "BoomBoom: a wall stops his walk");
            const auto none = [](int, int) { return TileCollision::None; };
            BoomBoom pit(200, 80);
            for (int i = 0; i < 300 && !pit.gone(); ++i) { const float px0 = pit.x(); pit.tick(100.0f, 0.4f, 256.0f); pit.collide(none, 0.4f, px0, 256.0f); }
            CHECK(pit.gone(), "BoomBoom: falls into a pit and is gone");
        }
        BoomBoom hit(200, 200);
        int bbFires = 0;
        while (!hit.hurt(8)) { ++bbFires; wait(hit, 16); }
        CHECK(bbFires == 9, "BoomBoom: a fireball takes 8 of 75, the tenth defeats him (FUN_00491550)");

        Bowser dry(200, 200, true, true, false, 8, true, 3082u);
        for (int i = 0; i < 5; ++i) dry.hurt(Bowser::kHitDamage);
        CHECK(dry.hp() == 1500 && !dry.dying(), "Dry Bowser: 1700 per stomp of 10000 HP; five hits leave 1500");
        CHECK(dry.hurt(Bowser::kHitDamage) && dry.dying(), "Dry Bowser: the sixth hit collapses him (Bowser's death)");
    }

    // 3033 Boo, 3035 Monty Mole, 3083 Rex, 3031 Chargin' Chuck
    BooEnemy boo(200, 150);
    boo.tick(100, 150, true); // Mario at 100 facing right (+X) toward Boo at 200
    CHECK(boo.isHiding() && nearf(boo.x(), 200.0f), "Boo: hides and freezes when Mario faces toward it");
    boo.tick(100, 150, false); // Mario faces left (-X) away from Boo
    CHECK(!boo.isHiding() && boo.x() < 200.0f, "Boo: stalks toward Mario when Mario faces away");
    // Recovered (2019 decomp vfunction110 / vfunction115): accel 0.01 a tick, cap 0.75, friction 0.025, floor 0.1.
    CHECK(nearf(BooEnemy::kAccel, 0.01f) && nearf(BooEnemy::kCap, 0.75f) && nearf(BooEnemy::kFriction, 0.025f) && nearf(BooEnemy::kFloor, 0.1f),
          "Boo: constants accel 0.01, cap 0.75, friction 0.025, floor 0.1");
    BooEnemy fast(200, 150);
    fast.tick(100, 150, false);
    CHECK(nearf(fast.vx(), -0.01f), "Boo: one chase tick adds 0.01 px/tick");
    for (int i = 0; i < 99; ++i) fast.tick(100, 150, false);
    CHECK(nearf(fast.vx(), -0.75f), "Boo: after 100 chase ticks the speed is capped at 0.75");
    fast.tick(100, 150, true);  // Mario now faces Boo: it hides and friction slows it
    CHECK(fast.isHiding() && nearf(fast.vx(), -0.725f), "Boo: hiding applies friction 0.025 a tick (0.75 -> 0.725)");
    RexEnemy rex(200, 200);
    rex.stomp();
    CHECK(rex.squashedOnce() && nearf(rex.speed(), 1.0f), "Rex: 1st stomp squashes to half height and speeds up to 1.0 (FUN_004ac0d0 [C])");
    rex.stomp();
    CHECK(rex.defeated(), "Rex: 2nd stomp defeats Rex");

    // Stage Tiles (Donut 64, Flip 152, On/Off 176/178/183)
    DonutLiftState donut{5, 10};
    for (int i = 0; i < 64; ++i) donut.tick(true, false);
    CHECK(!donut.falling(), "DonutBlock: holds for 64 ticks (2.1: more than 0x40)");
    donut.tick(true, false);
    CHECK(donut.falling(), "DonutBlock: the 65th tick lets it fall");
    FlipBlockState flip{6, 10};
    CHECK(flip.counter == 0 && FlipBlockState::kSpinTicks == 240, "FlipBlock: a head hit starts the 240-tick spin");
    OnOffSystem onOff;
    CHECK(tileCollision(178) == TileCollision::Solid && tileCollision(182) == TileCollision::Solid &&
          tileCollision(179) == TileCollision::None && tileCollision(183) == TileCollision::None,
          "OnOff: collision of the swapped pairs is per id (solid 178/182, dotted 179/183)");
    CHECK(onOff.isOn && OnOffSystem::isSolidTile(178) && !OnOffSystem::isSolidTile(179), "OnOff: 178 is the solid On Block, 179 its dotted form");
    CHECK(OnOffSystem::isSolidTile(182) && !OnOffSystem::isSolidTile(183), "OnOff: 182 is the solid Off Block, 183 its dotted form");
    CHECK(OnOffSystem::partner(178) == 179 && OnOffSystem::partner(179) == 178, "OnOff: 178 <-> 179 swap both ways");
    CHECK(OnOffSystem::partner(182) == 183 && OnOffSystem::partner(183) == 182, "OnOff: 182 <-> 183 swap both ways");
    CHECK(OnOffSystem::partner(176) == 176 && OnOffSystem::partner(1) == 1, "OnOff: other tiles are not swapped");
    CHECK(onOff.press() && !onOff.isOn && onOff.busyTicks == 15, "OnOff: a press toggles the flag and starts the 15-tick timer");
    CHECK(!onOff.press() && !onOff.isOn, "OnOff: presses during the timer are ignored");
    for (int i = 0; i < 14; ++i) onOff.tick();
    CHECK(!onOff.canPress(), "OnOff: still busy after 14 ticks");
    onOff.tick();
    CHECK(onOff.canPress() && onOff.press() && onOff.isOn, "OnOff: second press after 15 ticks switches back ON");
    onOff.tick();
    for (int i = 0; i < 40; ++i) onOff.tick();
    CHECK(onOff.busyTicks == 0, "OnOff: timer stops at zero");
}

// --- B2 gizmos: 6044 Animated Pixel Art (real), 6063 / 6059 / 6065 / 6053 (Revival-only guesses) ---
static void stageGizmos() {
    StageGizmo a{6044, 0, 0, true};
    a.ids = {"Image1", "Image2", "Image3", "Image4"};
    a.delay = 10;
    CHECK(a.currentId() == "Image1", "Animated Pixel Art: starts on the first frame");
    for (int i = 0; i < 10; ++i) a.tick();
    CHECK(a.animFrame() == 1 && a.currentId() == "Image2", "Animated Pixel Art: Delay 10 -> next frame after 10 ticks");
    for (int i = 0; i < 30; ++i) a.tick();
    CHECK(a.animFrame() == 0, "Animated Pixel Art: loops back after the last frame");
    StageGizmo d{6044, 0, 0, true};
    d.ids = {"A", "B"};
    CHECK(d.delay == 16, "Animated Pixel Art / Pixel Art Wall: Delay default 16 (Demo 2.1 property list)");
    d.delay = 0;
    d.tick();
    CHECK(d.animFrame() == 1, "Animated Pixel Art: Delay 0 counts as 1 (attachable vf8 clamp)");
    d.animBase = 1;
    CHECK(d.animFrame() == 0, "Animated Pixel Art: AnimationBase offsets the frame");
    StageGizmo none{6044, 0, 0, true};
    CHECK(none.animFrame() == -1, "Animated Pixel Art: no frames -> nothing to draw");

    // Camera Boundary (CameraBoundary [C]): a 1 x 3 boundary at x 552 (Thwomp Caves). Locked, the view's right edge stops at
    // it; Mario crossing it never pins the view on the 16 px strip (the old rectangle clamp did: "the camera froze").
    StageGizmo cb{6053, 552, 32, true};
    cb.hTiles = 3;
    cb.camDir = 0;
    cb.unlockCond = 2;
    double cx = 300, cy = 0;
    cb.lockCamera(cx, cy, 416, 240, 400, 200);
    CHECK(nearf(static_cast<float>(cx), 568.0f - 416.0f), "Camera Boundary (Right): locked, the view's right edge stops at it");
    cx = 100;
    cb.lockCamera(cx, cy, 416, 240, 400, 200);
    CHECK(nearf(static_cast<float>(cx), 100.0f), "Camera Boundary: a view already left of it is not moved");
    cx = 500;
    cb.lockCamera(cx, cy, 416, 240, 700, 200);
    CHECK(nearf(static_cast<float>(cx), 500.0f), "Camera Boundary: Mario already past it: the view is free");
    CHECK(cb.touches(548, 40, 560, 72) && !cb.touches(500, 40, 540, 72), "Camera Boundary: touch test");
    CHECK(!cb.passedBy(560, 200) && cb.passedBy(569, 200), "Camera Boundary: walking past it (under it, untouched) opens it");
    cb.unlocked = true;  // opened while the view was held at 152: it catches up at most 8 px a tick, never a whole screen
    cb.held = 152;
    cb.catching = true;
    cx = 330;
    cb.lockCamera(cx, cy, 416, 240, 570, 60);
    CHECK(nearf(static_cast<float>(cx), 160.0f), "Camera Boundary: once open the view catches up smoothly (8 px a tick)");
    cx = 162;
    cb.lockCamera(cx, cy, 416, 240, 572, 60);
    CHECK(nearf(static_cast<float>(cx), 162.0f) && !cb.catching, "Camera Boundary: caught up, the view scrolls on freely");
    StageGizmo left{6053, 100, 0, true};
    left.hTiles = 15;
    left.camDir = 1;
    cx = 40;
    left.lockCamera(cx, cy, 416, 240, 300, 200);
    CHECK(nearf(static_cast<float>(cx), 100.0f), "Camera Boundary (Left): the view's left edge stays at it");
    StageGizmo bottom{6053, 0, 300, true};
    bottom.wTiles = 40;
    bottom.camDir = 2;
    cy = 200;
    bottom.lockCamera(cx, cy, 416, 240, 300, 250);
    CHECK(nearf(static_cast<float>(cy), 316.0f - 240.0f), "Camera Boundary (Bottom): the view's bottom edge stays at it");

    // Pixel Art Wall 6063: X is the centre of the whole Width x Height block and Y its bottom (Demo 2.1, measured on "Splunkin
    // Groveyard": a 64x64 tree at (320,176) covers x 288..352, y 112..176; a 29 x 1 strip of 16 px art at X 232 covers 0..464).
    {
        StageGizmo tree{6063, 320, 176, true};
        tree.wPx = 64;
        tree.hPx = 64;
        CHECK(nearf(tree.left(), 288.0f) && nearf(tree.right(), 352.0f) && nearf(tree.top(), 112.0f) && nearf(tree.bottom(), 176.0f),
              "Pixel Art Wall: anchored at the bottom-centre of its picture (Demo 2.1)");
        StageGizmo strip{6063, 232, 224, true};
        strip.wPx = 16;
        strip.hPx = 16;
        strip.wTiles = 29;
        CHECK(nearf(strip.left(), 0.0f) && nearf(strip.right(), 464.0f) && nearf(strip.top(), 208.0f),
              "Pixel Art Wall: a 29-wide strip is centred on X across the whole block (Demo 2.1)");
        // Behavior, Demo 2.1 @004f6720: 0 Fade if near (25% at 0, full from 150), 3 blink 16/16 hidden first, 5 appear if near,
        // 2 vanish under 32, 1 fades only when trollable.
        StageGizmo w{6063, 0, 0, true};
        w.behavior = 0;
        w.tickWallBehavior(0.0f, false);
        CHECK(nearf(w.wallAlpha, 0.25f), "Pixel Art Wall Fade if near: 25% when touching");
        w.tickWallBehavior(100.0f, false);
        CHECK(nearf(w.wallAlpha, 0.75f), "Pixel Art Wall Fade if near: 75% at 100 px");
        w.tickWallBehavior(200.0f, false);
        CHECK(nearf(w.wallAlpha, 1.0f), "Pixel Art Wall Fade if near: full from 150 px");
        w.behavior = 1;
        w.tickWallBehavior(0.0f, false);
        CHECK(nearf(w.wallAlpha, 1.0f), "Pixel Art Wall troll fade: no fade over solid ground");
        w.tickWallBehavior(0.0f, true);
        CHECK(nearf(w.wallAlpha, 0.25f), "Pixel Art Wall troll fade: fades over an empty tile");
        w.behavior = 3;
        w.age = 5;
        w.tickWallBehavior(500.0f, false);
        CHECK(w.wallAlpha == 0.0f, "Pixel Art Wall Blinking: hidden for the first 16 ticks");
        w.age = 20;
        w.tickWallBehavior(500.0f, false);
        CHECK(w.wallAlpha == 1.0f, "Pixel Art Wall Blinking: shown for the next 16");
        w.behavior = 5;
        w.tickWallBehavior(10.0f, false);
        CHECK(w.wallAlpha == 1.0f, "Pixel Art Wall Appear if near: full under 20 px");
        w.tickWallBehavior(80.0f, false);
        CHECK(w.wallAlpha == 0.0f, "Pixel Art Wall Appear if near: invisible from 70 px");
        w.behavior = 2;
        w.tickWallBehavior(40.0f, false);
        CHECK(!w.vanish, "Pixel Art Wall Disappear: stays at 40 px");
        w.tickWallBehavior(10.0f, false);
        CHECK(w.vanish, "Pixel Art Wall Disappear: goes under 32 px");
    }
    // A 32 x 32 solid box (a 2 x 2 Crate) for the shared push-out rules.
    StageGizmo wall{6065, 100, 100, true};
    wall.wTiles = 2;
    wall.hTiles = 2;
    SolidHit h = resolveAgainstRect(90, 110, 102, 126, 0, wall.left(), wall.top(), wall.right(), wall.bottom());
    CHECK(h.hit && !h.landOn && nearf(h.dx, -2.0f), "Solid box: Mario overlapping from the left is pushed out left");
    h = resolveAgainstRect(125, 110, 137, 126, 0, wall.left(), wall.top(), wall.right(), wall.bottom());
    CHECK(h.hit && nearf(h.dx, 7.0f), "Solid box: from the right pushed out right");
    h = resolveAgainstRect(110, 85, 122, 102, 1, wall.left(), wall.top(), wall.right(), wall.bottom());
    CHECK(h.hit && h.landOn && nearf(h.landY, 100.0f), "Solid box: landing on top");
    h = resolveAgainstRect(10, 10, 22, 26, 0, wall.left(), wall.top(), wall.right(), wall.bottom());
    CHECK(!h.hit, "Solid box: no overlap, no hit");
    // Beta 5.1 crate jitter: top / bottom contact before the sideways push.
    h = resolveAgainstRect(110, 92, 122, 108, 9, wall.left(), wall.top(), wall.right(), wall.bottom());  // fast fall, 8 px in
    CHECK(h.hit && h.landOn && nearf(h.landY, 100.0f) && nearf(h.dx, 0.0f), "Solid rect: a fast fall lands on top (no sideways shove)");
    h = resolveAgainstRect(110, 128, 122, 144, -5, wall.left(), wall.top(), wall.right(), wall.bottom());  // jump into the bottom
    CHECK(h.hit && h.headHit && nearf(h.headY, 132.0f) && nearf(h.dx, 0.0f), "Solid rect: jumping into the underside bumps the head");
    {  // Crate floats in water (Demo 2.1 FUN_00503a20): starting low in water it rises.
        StageGizmo fc{6065, 32, 150, true};
        auto open = [](int, int ty) { return ty >= 30; };
        const float y0 = fc.y;
        for (int i = 0; i < 60; ++i) fc.tickCrate(0.25f, 800, open, true, static_cast<uint32_t>(i * 7));
        CHECK(fc.y < y0 - 5.0f, "Crate: rises in water");
        StageGizmo dc{6065, 32, 150, true};
        for (int i = 0; i < 30; ++i) dc.tickCrate(0.25f, 800, open, false, 0);
        CHECK(dc.y > 150.0f, "Crate: falls out of water");
    }

    // Crate: floor at tile row 13 (y = 208) and a wall at tile column 10.
    auto solid = [](int tx, int ty) { return ty >= 13 || tx >= 10; };
    StageGizmo crate{6065, 64, 100, true};
    for (int i = 0; i < 80; ++i) crate.tickCrate(0.25f, 400, solid);
    CHECK(crate.onGround && nearf(crate.y, 208.0f - 16.0f), "Crate: falls and rests on the floor");
    CHECK(nearf(crate.pushX(5.0f, solid), 5.0f) && nearf(crate.x, 69.0f), "Crate: can be pushed sideways");
    const float moved = crate.pushX(200.0f, solid);
    CHECK(nearf(crate.x + 16.0f, 160.0f) && moved > 0, "Crate: stops flush against a wall tile");
    CHECK(nearf(crate.pushX(5.0f, solid), 0.0f), "Crate: cannot be pushed into the wall");

    {  // Crates are solid to each other (Demo 2.1 Crate FUN_00503db0: solid to any mover, every side) [C]. Beta 6: stacked crates
       // in water floated into each other, and a pushed crate slid into its neighbour.
        auto floor = [](int, int ty) { return ty >= 13; };  // floor at y 208
        auto overlap = [](const StageGizmo& a, const StageGizmo& b) {
            return a.left() < b.right() - 0.01f && a.right() > b.left() + 0.01f && a.top() < b.bottom() - 0.01f && a.bottom() > b.top() + 0.01f;
        };
        // Two 16 px crates stacked on the floor, in water: both float up, the lower one never rises into the upper one.
        std::vector<StageGizmo> st{StageGizmo{6065, 64, 192, true}, StageGizmo{6065, 64, 176, true}};
        bool apart = true;
        for (int i = 0; i < 120; ++i)
            for (StageGizmo& c : st) {
                const float py = c.y;
                c.tickCrate(0.25f, 800, floor, true, static_cast<uint32_t>(i * 13 + (&c == &st[0] ? 0 : 5)));
                c.settleOnCrates(st, py);
                apart = apart && !overlap(st[0], st[1]);
            }
        CHECK(apart && st[0].y < 192.0f, "Crates: a stack floating up in water never overlaps");
        // Three crates dropped as a column from the air settle as a neat stack, top crate handled first.
        std::vector<StageGizmo> col{StageGizmo{6065, 64, 100, true}, StageGizmo{6065, 64, 120, true}, StageGizmo{6065, 64, 140, true}};
        for (int i = 0; i < 120; ++i)
            for (StageGizmo& c : col) {
                const float py = c.y;
                c.tickCrate(0.25f, 800, floor);
                c.settleOnCrates(col, py);
            }
        CHECK(nearf(col[2].y, 192.0f) && nearf(col[1].y, 176.0f) && nearf(col[0].y, 160.0f), "Crates: a dropped column stacks 192 / 176 / 160");
        // Placed 8 px into each other on the floor (Pumpkin_Patch_Panic x 296, Demo 2.1 draw dump [T]): both stay on the floor.
        std::vector<StageGizmo> ov{StageGizmo{6065, 64, 176, true}, StageGizmo{6065, 72, 176, true}};
        ov[0].hTiles = 2;  // 32 tall, top 176 (bottom 208)
        ov[1].wTiles = 5; ov[1].hTiles = 3; ov[1].y = 160;  // 48 tall, top 160 (bottom 208)
        for (int i = 0; i < 60; ++i)
            for (StageGizmo& c : ov) {
                const float py = c.y;
                c.tickCrate(0.25f, 800, floor);
                c.settleOnCrates(ov, py);
            }
        CHECK(nearf(ov[0].bottom(), 208.0f) && nearf(ov[1].bottom(), 208.0f), "Crates: two placed overlapping both stay on the floor (not lifted onto each other)");
        // Side by side on the floor: a push stops at the neighbour.
        std::vector<StageGizmo> row{StageGizmo{6065, 64, 192, true}, StageGizmo{6065, 82, 192, true}};
        CHECK(nearf(row[0].crateRoomX(5.0f, row), 2.0f) && nearf(row[1].crateRoomX(-5.0f, row), -2.0f), "Crates: a push stops flush at the next crate");
        CHECK(nearf(row[1].crateRoomX(5.0f, row), 5.0f), "Crates: pushing away from the neighbour is free");
        StageGizmo above{6065, 70, 150, true};  // not level with row[1]: does not block it
        row.push_back(above);
        CHECK(nearf(row[0].crateRoomX(5.0f, row), 2.0f), "Crates: only a crate level with it blocks a push");
        const SolidBox sb = row[0].solidBox();
        CHECK(nearf(sb.l, 64.0f) && nearf(sb.t, 192.0f) && nearf(sb.r, 80.0f) && nearf(sb.b, 208.0f), "Crate: its solid box for enemies and items");
    }

    // Magnet (Demo 2.1 FUN_00591a00): holds what touches its box grown 16 px up / 4 px short at the bottom. Magnet at (744, 176)
    // = BeginnerBrothers 3's first one, a Goomba (14 x 16 box) standing on its top at y 160 is held.
    CHECK(StageGizmo::magnetHolds(744, 176, 737, 145, 750, 160), "Magnet: the Goomba a tile above it is held");
    CHECK(StageGizmo::magnetHolds(744, 176, 737, 129, 750, 144) == false, "Magnet: two tiles above: not held (box top y - 31)");
    CHECK(StageGizmo::magnetHolds(744, 176, 737, 157, 750, 172), "Magnet: overlapping its upper part: held");
    CHECK(StageGizmo::magnetHolds(744, 176, 737, 173, 750, 188) == false, "Magnet: below its y - 4 line: not held");
    CHECK(StageGizmo::magnetHolds(744, 176, 752, 145, 765, 160) == false && StageGizmo::magnetHolds(744, 176, 751, 145, 765, 160),
          "Magnet: x - 8 .. x + 7 wide");
}

// --- Inside the game: a blank level (ground top at y = 208) ---
static void put(LevelViewer& v, const char* group, nlohmann::json o) {
    nlohmann::json& list = v.levelData()[group];
    if (!list.is_array()) list = nlohmann::json::array();
    list.push_back(std::move(o));
    v.objectsChanged();
}

static void inGame(const std::vector<std::string>& dirs) {
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("batch 3 test", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    {
        LevelViewer v(r, dirs);
        v.setStopAtGoal(true);

        // Magnet 6059 (Demo 2.1 FUN_00591a00): a Goomba a tile above a magnet hangs in the air; one without a magnet falls; a
        // stomp ends the hold. Mario is not pulled.
        v.newLevel("b3magnet");
        put(v, "Enemy", {{"Type", 3001}, {"X", 200.0}, {"Y", 112.0}});
        put(v, "EventObject", {{"Type", 6059}, {"X", 200.0}, {"Y", 128.0}});
        put(v, "Enemy", {{"Type", 3001}, {"X", 340.0}, {"Y", 112.0}});
        v.startPlaytest(60, 208);
        for (int i = 0; i < 90; ++i) v.tick();
        {
            const Enemy* heldG = nullptr; const Enemy* freeG = nullptr;
            for (const Enemy& e : v.enemies()) (e.x() < 240 ? heldG : freeG) = &e;
            CHECK(heldG && heldG->magnetHeld() && std::fabs(heldG->y() - 112.0f) < 0.01f && std::fabs(heldG->x() - 200.0f) < 0.01f,
                  "Magnet: the Goomba on it hangs where it was placed (no walking, no gravity)");
            CHECK(freeG && !freeG->magnetHeld() && freeG->y() > 150.0f, "Magnet: the Goomba with no magnet under it falls to the ground");
            CHECK(std::fabs(v.playerX() - 60.0f) < 0.01f, "Magnet: Mario is not pulled");
        }
        {  // A held Paragoomba stomped loses only its wings (state stays Walk): the stomp still ends the hold, so it falls.
            Enemy pg(Enemy::Kind::Goomba, 100.0f, 100.0f);
            pg.setWinged(true);
            pg.holdByMagnet();
            CHECK(pg.magnetHeld() && pg.stomp(100.0f) && !pg.winged() && !pg.magnetHeld(),
                  "Magnet: stomping a held winged enemy takes its wings and lets it go");
        }

        // Enemy Generator: Bullet Bills from the right edge, at most MaxCount alive.
        v.newLevel("b3gen");
        put(v, "EventObject", {{"Type", 6012}, {"X", 200.0}, {"Y", 100.0}, {"EnemyType", 19}, {"GeneratePosition", 2}, {"Range", 1}, {"MaxCount", 2}});
        v.startPlaytest(60, 208);
        for (int i = 0; i < 120; ++i) v.tick();
        int bills = 0;
        for (const Enemy& e : v.enemies()) bills += e.type() == 3019 && e.state() != Enemy::State::Gone;
        CHECK(v.batch3().generators.size() == 1, "Generator: read from the level");
        CHECK(bills >= 1 && bills <= 2, "Generator: Bullet Bills appear and stay within MaxCount 2");

        const auto generate = [&](int choice) {
            v.newLevel("generated object");
            put(v, "EventObject", {{"Type", 6035}, {"X", 200.0}, {"Y", 160.0}, {"GenerateType", choice}, {"MaxCount", 1}});
            v.startPlaytest(60, 208);
            v.tick();
        };
        generate(6);
        CHECK(v.finalObjects().eggs.size() == 1, "Generated egg appears at the marker");
        for (int i = 0; i < 50; ++i) v.tick();
        CHECK(v.finalObjects().eggs.empty() && v.batch3().yoshis.size() == 1, "Generated egg hatches and its mount counts toward MaxCount");
        generate(28);
        CHECK(v.batch3().lightBlocks.size() == 1, "Generated Light Block uses the normal light list");
        const int generatedItems[] = {2022, 2026, 2027, 2029, 2030, 2031, 2032, 2033, 2034, 2042, 2047, 2048, 2049};
        for (int choice = 29; choice <= 41; ++choice) {
            generate(choice);
            CHECK(v.items().size() == 1 && v.items()[0].type() == generatedItems[choice - 29] &&
                  v.items()[0].winged() == (choice == 41), "Generated power-up preserves item ID and wings");
        }
        generate(42);
        CHECK(v.enemies().size() == 1 && v.enemies()[0].type() == 3026, "Generated Fire Piranha Plant");
        generate(43);
        CHECK(v.enemies().size() == 1 && v.enemies()[0].type() == 3020, "Generated Muncher");
        generate(44);
        CHECK(v.batch1().boomerangBros.size() == 1, "Generated Boomerang Bro");
        generate(45);
        CHECK(v.batch1().fireBros.size() == 1, "Generated Fire Bro");
        generate(46);
        CHECK(v.batch3().boos.size() == 1, "Generated Boo");
        generate(47);
        CHECK(v.batch3().fishBones.size() == 1, "Generated Fish Bone");
        generate(48);
        CHECK(v.batch3().montyMoles.size() == 1, "Generated Monty Mole");
        generate(49);
        CHECK(v.batch3().magikoopas.size() == 1, "Generated Magikoopa");
        generate(51);
        CHECK(v.batch3().bobombs.size() == 1 && v.batch3().bobombs[0].state() == Bobomb::State::Ignited, "Generated Bob-omb starts ignited");
        generate(52);
        CHECK(v.iceBrosForTests().size() == 1, "Generated Ice Bro");
        for (int choice : {53, 54}) {
            generate(choice);
            CHECK(v.batch3().variants.size() == 1 && v.batch3().variants[0].type == (choice == 53 ? 3060 : 3074),
                  "Generated Goombrat and Goombud use different walkers");
        }

        v.newLevel("generated wings");
        put(v, "EventObject", {{"Type", 6035}, {"X", 100.0}, {"Y", 144.0}, {"GenerateType", 11}, {"MaxCount", 1}});
        put(v, "EventObject", {{"Type", 6035}, {"X", 300.0}, {"Y", 144.0}, {"GenerateType", 13}, {"MaxCount", 1}});
        v.startPlaytest(60, 208);
        v.tick();
        CHECK(v.enemies().size() == 2 && !v.enemies()[0].winged() && v.enemies()[1].winged(),
              "Winged Koopa spawns even with one regular Koopa in the level");
        for (int choice : {55, 56, 57, 58}) {
            v.newLevel("generated shell");
            put(v, "EventObject", {{"Type", 6035}, {"X", 200.0}, {"Y", 160.0}, {"GenerateType", choice}});
            v.startPlaytest(60, 208);
            v.tick();
            constexpr int ids[] = {3002, 3004, 3017, 3018};
            CHECK(v.enemies().size() == 1 && v.enemies()[0].type() == ids[choice - 55] &&
                  v.enemies()[0].state() == Enemy::State::ShellSliding && v.enemies()[0].vx() < 0,
                  "Generated shell has the requested type and slides toward the player");
        }
        v.newLevel("generated spring");
        put(v, "EventObject", {{"Type", 6035}, {"X", 200.0}, {"Y", 160.0}, {"GenerateType", 27}});
        v.startPlaytest(60, 208);
        for (int t = 0; t < 72; ++t) v.tick();
        CHECK(v.batch2().springs.size() == 1 && v.beatCollision(12, 10) == TileCollision::Solid,
              "A generated spring is solid and later spawn attempts do not stack copies");

        v.newLevel("fire shooter");
        put(v, "EventObject", {{"Type", 6004}, {"X", 200.0}, {"Y", 160.0}});
        v.startPlaytest(60, 208);
        for (int t = 0; t < 2400 && v.batch2().flames.empty(); ++t) v.tick();
        CHECK(!v.batch2().flames.empty() && v.batch2().flames.front().dir() == -1 &&
              v.batch2().flames.front().x() > v.cameraX() + 416,
              "Fire generator shoots a real leftward flame from beyond the right edge");
        v.newLevel("fire shooter behind boss");
        put(v, "EventObject", {{"Type", 6004}, {"X", 200.0}, {"Y", 160.0}});
        put(v, "Enemy", {{"Type", 3008}, {"X", 300.0}, {"Y", 208.0}});
        v.startPlaytest(60, 208);
        v.tick();
        CHECK(!v.batch3().generators.empty() && v.batch3().generators.front().finished(),
              "An on-screen boss retires the approach fire generator");

        // Loop maze: no flag -> back; flag first -> passes.
        v.newLevel("b3loop");
        put(v, "EventObject", {{"Type", 6014}, {"X", 800.0}, {"Y", 208.0}, {"NextPage", 1}, {"RequiredCorrectWayCount", 1}});
        put(v, "EventObject", {{"Type", 6015}, {"X", 600.0}, {"Y", 208.0}});
        v.startPlaytest(800, 208);
        v.tick();
        CHECK(v.batch3().loops == 1 && v.playerX() < 100, "Loop: no flag touched, Mario is sent back 768 px");
        v.newLevel("b3loop2");
        put(v, "EventObject", {{"Type", 6014}, {"X", 800.0}, {"Y", 208.0}, {"NextPage", 1}, {"RequiredCorrectWayCount", 1}});
        put(v, "EventObject", {{"Type", 6015}, {"X", 790.0}, {"Y", 208.0}});
        v.startPlaytest(800, 208);
        v.tick();
        CHECK(v.batch3().loops == 0 && v.playerX() > 700, "Loop: the flag was touched first, Mario passes");

        // A level that LOADS Skewers: each is one Skewer (no Bowser Jr. beside it: the 3045 case once fell through into 3032), and
        // Direction 0 is the default (Down).
        v.newLevel("b3skewer");
        put(v, "Enemy", {{"Type", 3045}, {"X", 200.0}, {"Y", 80.0}});
        put(v, "Enemy", {{"Type", 3045}, {"X", 300.0}, {"Y", 208.0}, {"Direction", 2}});
        v.startPlaytest(60, 208);
        v.tick();
        CHECK(v.batch3().skewers.size() == 2 && v.batch3().bowserJrs.empty(), "Skewer: loads as Skewers only, no Bowser Jr. spawned");
        CHECK(v.batch3().skewers.size() == 2 && v.batch3().skewers[0].direction() == 0 && v.batch3().skewers[1].direction() == 2,
              "Skewer: no Direction key = 0 (Down), Direction 2 = Up");

        // The level options real 8.3.2 levels use (2.0).
        const auto still = [](int, int) { return TileCollision::None; };
        {
            CHECK(NonPlayerCharacter::giftId(2) == 2002 && NonPlayerCharacter::giftId(14) == 2041 && NonPlayerCharacter::giftId(15) == 0, "NPC gift table");
            CHECK(NonPlayerCharacter::voicePitch(' ', 0) == 0 && NonPlayerCharacter::voicePitch('n', 0) == 100 && NonPlayerCharacter::voicePitch('n', 1) == 200 &&
                      NonPlayerCharacter::voicePitch('p', 0) > NonPlayerCharacter::voicePitch('o', 0), "NPC voice: letters are notes, spaces silent, an octave doubles");
            const auto talkOut = [&](const char* name, int gift, int action) {  // talk, close the box, then 200 ticks
                v.newLevel(name);
                put(v, "EventObject", {{"Type", 6032}, {"X", 200.0}, {"Y", 208.0}, {"NpcType", 1}, {"Message", "Hi"}, {"ItemAfterEvent", gift}, {"ActionAfterEvent", action}});
                v.startPlaytest(220, 208);
                for (int i = 0; i < 400 && !(v.batch3().npcs[0].spent()); ++i) {
                    SDL_Event e{};
                    e.type = i & 1 ? SDL_KEYUP : SDL_KEYDOWN;
                    e.key.keysym.sym = SDLK_z;
                    v.handleEvent(e);
                    v.tick();
                }
                SDL_Event up{};
                up.type = SDL_KEYUP;
                up.key.keysym.sym = SDLK_z;
                v.handleEvent(up);
                return v.batch3().npcs[0].spent();
            };
            CHECK(talkOut("b3gift", 2, 2), "NPC with a gift: the talk ends in its after-talk clock");
            const size_t before2 = v.items().size();
            for (int i = 0; i < 6; ++i) v.tick();
            CHECK(v.items().size() == before2 + 1 && v.items().back().type() == 2002 && !v.batch3().npcs[0].gone(), "NPC gift: a Mushroom comes out 4 ticks later");
            for (int i = 0; i < 20; ++i) v.tick();
            CHECK(v.batch3().npcs[0].drawScaleX() < 1.0f && v.batch3().npcs[0].drawScaleX() > 0.5f, "NPC ActionAfterEvent 2: shrinks");
            for (int i = 0; i < 260 && !v.batch3().npcs[0].gone(); ++i) v.tick();  // the Mushroom may make Mario grow meanwhile
            CHECK(v.batch3().npcs[0].gone(), "...and is gone after 2 seconds");
            CHECK(talkOut("b3poof", 0, 4), "NPC ActionAfterEvent 4 starts");
            for (int i = 0; i < 10; ++i) v.tick();
            CHECK(v.batch3().npcs[0].gone(), "NPC ActionAfterEvent 4: gone in a puff at once");
            CHECK(talkOut("b3rocket", 0, 6), "NPC ActionAfterEvent 6 starts");
            for (int i = 0; i < 20; ++i) v.tick();
            CHECK(v.batch3().npcs[0].y() < 160.0f, "NPC ActionAfterEvent 6: shoots up");
        }
        {
            v.newLevel("b3shell");
            put(v, "Enemy", {{"Type", 3002}, {"X", 120.0}, {"Y", 208.0}, {"IsEmptyShell", true}});
            v.startPlaytest(60, 208);
            for (int i = 0; i < 700; ++i) v.tick();
            CHECK(!v.enemies().empty() && v.enemies()[0].emptyShell() && v.enemies()[0].isShell() && nearf(v.enemies()[0].x(), 120.0f), "IsEmptyShell: a resting shell nobody comes out of");
            Enemy h(Enemy::Kind::BulletBill, 100, 100);
            h.setType(3019);
            h.launch(2.0f);
            h.setHoming(true);
            CHECK(h.homing() && nearf(h.heading(), 0.0f), "IsHomingMode: starts level");
            Enemy g(Enemy::Kind::Goomba, 0, 0);
            g.setHoming(true);
            CHECK(!g.homing(), "IsHomingMode: Bullet Bills only");
            Item it = Item::gift(Item::Kind::Coin, 100, 100, 2001);
            CHECK(it.isGift() && !it.isStageItem(), "A handed-out item is not one of the level's own");
        }
        {
            v.newLevel("b3cannon");
            put(v, "EventObject", {{"Type", 6024}, {"X", 200.0}, {"Y", 208.0}, {"FasterProjectile", true}});
            put(v, "Enemy", {{"Type", 3031}, {"X", 300.0}, {"Y", 208.0}, {"BallAliveTime", 50}});
            put(v, "Enemy", {{"Type", 3031}, {"X", 340.0}, {"Y", 208.0}});
            v.startPlaytest(60, 208);
            CHECK(v.batch3().cannons.size() == 1 && v.batch3().cannons[0].faster(), "FasterProjectile: read");
            CHECK(v.batch3().chucks.size() == 2 && v.batch3().chucks[0].ballLife() == 3000 && v.batch3().chucks[1].ballLife() == 600, "BallAliveTime: seconds, 10 by default");
            RugbyBallEnemy longBall(100, 208, 0.0f, 3000);
            for (int i = 0; i < 700; ++i) longBall.tick(still, nullptr, 0.0f, 4000.0f);
            CHECK(!longBall.gone(), "BallAliveTime 50: still there after 700 ticks");
        }
        {
            std::vector<LoopHandler> hs{LoopHandler(500, 0, 0, 1, 0), LoopHandler(800, 0, 0, 1, 1)};
            CHECK(LoopFlag(400, 0, 1).findHandler(hs) == 1 && LoopFlag(400, 0, 0).findHandler(hs) == 0, "Loop: a flag belongs to the handler with its number");
            put(v, "EventObject", {{"Type", 6009}, {"X", 100.0}, {"Y", 60.0}, {"Text", "HI"}, {"ShinyColor", 65280}});
            WarpZoneText t;
            t.color = 0xFFFFFFFFu;
            t.shiny = true;
            t.shinyColor = 65280u;
            bool glint = false, plain = false;
            for (int x = 0; x < 416; x += 8) (t.colorAt(static_cast<float>(x)) == t.color ? plain : glint) = true;
            CHECK(glint && plain, "ShinyColor: a glint covers part of the text");
        }

        // Grinder V1 hurts.
        v.newLevel("b3grind");
        put(v, "Enemy", {{"Type", 3027}, {"X", 200.0}, {"Y", 208.0}});
        v.startPlaytest(200, 208);
        LevelViewer::Event ev = LevelViewer::Event::None;
        for (int i = 0; i < 600 && ev == LevelViewer::Event::None; ++i) { v.tick(); ev = v.takeEvent(); }
        CHECK(ev == LevelViewer::Event::Died, "Grinder V1: touching the saw kills small Mario");

        // NPC talk in play: from the tile beside (no overlap), Mario turns to face a person; a sign does not turn him.
        v.newLevel("b3npc");
        put(v, "EventObject", {{"Type", 6032}, {"X", 200.0}, {"Y", 208.0}, {"NpcType", 1}, {"Message", "Hi Mario"}});
        v.startPlaytest(220, 208);
        const bool facedRight = v.player().facing() == 1;
        v.tick();
        CHECK(!v.batch3().npcs.empty() && v.batch3().npcs[0].isTalking(), "NPC in play: walking up beside a touch NPC (20 px) talks");
        CHECK(facedRight && v.player().facing() == -1, "NPC in play: Mario turns to face the NPC he talks to");
        v.newLevel("b3sign");
        put(v, "EventObject", {{"Type", 6032}, {"X", 200.0}, {"Y", 208.0}, {"NpcType", 2}, {"Message", "READ"}});
        v.startPlaytest(180, 208);  // left of the sign, still facing left from the talk above: a sign must not turn him right
        const int before = v.player().facing();
        v.tick();
        CHECK(!v.batch3().npcs.empty() && v.batch3().npcs[0].isTalking() && v.player().facing() == before, "NPC in play: reading a sign does not turn Mario");
        v.newLevel("b3npc2");
        put(v, "EventObject", {{"Type", 6032}, {"X", 200.0}, {"Y", 208.0}, {"NpcType", 1}, {"Message", "far"}});
        put(v, "EventObject", {{"Type", 6032}, {"X", 236.0}, {"Y", 208.0}, {"NpcType", 1}, {"Message", "near"}});
        v.startPlaytest(220, 208);
        v.tick();
        CHECK(v.batch3().npcs.size() == 2 && !v.batch3().npcs[0].isTalking() && v.batch3().npcs[1].isTalking(),
              "NPC in play: two NPCs in range, only the nearest talks");
        v.newLevel("b3scale");
        put(v, "EventObject", {{"Type", 6044}, {"X", 100.0}, {"Y", 100.0}, {"Scale", 1000}, {"Delay", 1.0e300}});
        v.startPlaytest(60, 208);
        CHECK(v.batch3().gizmos.size() == 1 && v.batch3().gizmos[0].scale == 16 && v.batch3().gizmos[0].delay == 0x7fff,
              "Animated Pixel Art: Scale 1000 is clamped to 16 and a huge Delay to 0x7fff on load");
        v.newLevel("b3huge");
        put(v, "EventObject", {{"Type", 6063}, {"X", 100.0}, {"Y", 100.0}, {"Width", 1.0e9}, {"Height", 5000000}});
        put(v, "EventObject", {{"Type", 6065}, {"X", 300.0}, {"Y", 208.0}, {"Width", 2147483647}, {"Height", -5}});
        v.startPlaytest(60, 208);
        v.tick();
        CHECK(v.batch3().gizmos.size() == 2 && v.batch3().gizmos[0].wTiles == 256 && v.batch3().gizmos[0].hTiles == 256 &&
                  v.batch3().gizmos[1].wTiles == 256 && v.batch3().gizmos[1].hTiles == 1,
              "Pixel Art Wall / Crate: Width / Height from the level capped to 1..256 tiles (no stalled draw loop)");

        auto key = [&](SDL_Keycode k, bool down) {
            SDL_Event e{};
            e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
            e.key.keysym.sym = k;
            v.handleEvent(e);
        };
        auto ticks = [&](int n) { for (int i = 0; i < n; ++i) v.tick(); };

        // Pixel Art Wall (6063) is a picture layer, not a solid (Demo 2.1: no collision key, visibility-only Behaviors): Mario walks
        // through it, and dropped over one he falls to the floor (Splunkin Groveyard's trees stand in his path).
        v.newLevel("b3wall");
        put(v, "EventObject", {{"Type", 6063}, {"X", 220.0}, {"Y", 208.0}, {"Width", 2}, {"Height", 2}});
        v.startPlaytest(150, 208);
        key(SDLK_RIGHT, true);
        ticks(150);
        key(SDLK_RIGHT, false);
        CHECK(v.playerX() > 260.0f, "Pixel Art Wall in play: Mario walks through it");
        v.newLevel("b3wall3");
        put(v, "EventObject", {{"Type", 6063}, {"X", 240.0}, {"Y", 144.0}, {"Width", 3}, {"Height", 2}});
        v.startPlaytest(240, 100);
        ticks(60);
        CHECK(v.playerY() > 200.0f, "Pixel Art Wall 3 x 2: Mario dropped over it falls through to the floor");

        // Goombud (3074) in play (Pebble Path / New Adventure 2-3): Mario drops on it (stunned, Galoomba base), lands back on
        // its spot and kicks it away ONCE: one flying copy, +100 once, no Goombud left, and Mario walks on. Before, the kicked
        // Goombud kept its stun count, so every tick on the spot spawned another copy (a long green arc) and another +100.
        {
            v.newLevel("b3goombud");
            put(v, "Enemy", {{"Type", 3074}, {"X", 200.0}, {"Y", 208.0}});
            v.startPlaytest(192, 150);
            const int score0 = v.score();
            size_t maxGhosts = 0;
            bool stunned = false;
            for (int i = 0; i < 240; ++i) {
                v.tick();
                if (v.batch3().deathGhosts.size() > maxGhosts) maxGhosts = v.batch3().deathGhosts.size();
                for (const VariantEnemy& g : v.batch3().variants) stunned = stunned || g.stomped();
            }
            bool left = false;
            for (const VariantEnemy& g : v.batch3().variants) left = left || !g.gone();
            CHECK(stunned, "Goombud in play: Mario's stomp stuns it (Galoomba base)");
            CHECK(!left, "Goombud in play: kicked away after the stomp, none left in the level");
            CHECK(maxGhosts == 1, "Goombud in play: the kick makes exactly ONE flying copy (no green arc of copies)");
            CHECK(v.score() - score0 == 100, "Goombud in play: the kick scores 100 once (not 100 a tick)");
            const float x0 = v.playerX();
            key(SDLK_RIGHT, true);
            ticks(60);
            key(SDLK_RIGHT, false);
            CHECK(v.playerX() > x0 + 30.0f && v.batch3().deathGhosts.size() <= 1, "Goombud in play: Mario walks on, no new copies");
        }

        // Crate (6065, guess): Mario pushes it along the floor.
        v.newLevel("b3crate");
        put(v, "EventObject", {{"Type", 6065}, {"X", 200.0}, {"Y", 192.0}});
        v.startPlaytest(150, 208);
        key(SDLK_RIGHT, true);
        ticks(150);
        key(SDLK_RIGHT, false);
        CHECK(!v.batch3().gizmos.empty() && v.batch3().gizmos[0].x > 210.0f && v.playerX() < v.batch3().gizmos[0].x,
              "Crate in play: Mario pushes it and stays behind it");

        // Magnet holding a crate (3 x 3, bottom y 200, 8 px over the floor): it hangs; pushed by Mario it falls to the floor
        // (2.1 FUN_00568440: moved while HeldByMagnet -> state 9).
        v.newLevel("b3magcrate");
        put(v, "EventObject", {{"Type", 6065}, {"X", 200.0}, {"Y", 200.0}});
        put(v, "EventObject", {{"Type", 6059}, {"X", 200.0}, {"Y", 216.0}});
        put(v, "EventObject", {{"Type", 6065}, {"X", 400.0}, {"Y", 200.0}});
        put(v, "EventObject", {{"Type", 6059}, {"X", 400.0}, {"Y", 216.0}});
        v.startPlaytest(150, 208);
        {
            auto crateAt = [&](float cx) -> const StageGizmo* {
                for (const StageGizmo& g : v.batch3().gizmos)
                    if (g.type == 6065 && std::fabs(g.x + g.width() * 0.5f - cx) < 60.0f) return &g;
                return nullptr;
            };
            ticks(30);
            const StageGizmo* still = crateAt(400.0f);
            CHECK(still && still->magnetHeld && std::fabs(still->bottom() - 200.0f) < 0.01f, "Magnet: a crate on it hangs in place");
            key(SDLK_RIGHT, true);
            ticks(90);
            key(SDLK_RIGHT, false);
            ticks(30);
            const StageGizmo* pushed = crateAt(260.0f);  // pushed right from centre 200
            CHECK(pushed && !pushed->magnetHeld && std::fabs(pushed->bottom() - 208.0f) < 0.6f,
                  "Magnet: a held crate Mario pushes lets go and falls to the floor");
        }

        // Crates on flat ground (Demo 2.1 [C]: 3 x 3 tiles, centred on X, bottom at Y): one, one beside it, one dropped onto
        // the first. Each rests on what is under it (ground top y = 208): Anthony's "half a tile off".
        v.newLevel("b3crates");
        put(v, "EventObject", {{"Type", 6065}, {"X", 200.0}, {"Y", 208.0}});
        put(v, "EventObject", {{"Type", 6065}, {"X", 248.0}, {"Y", 208.0}});
        put(v, "EventObject", {{"Type", 6065}, {"X", 200.0}, {"Y", 120.0}});
        v.startPlaytest(60, 208);
        ticks(90);
        {
            // Found by place, not by list index (the gizmo list's order is not the level file's order after the batch-29
            // merges): at X 200 the lower crate is the one on the ground, the upper one was dropped; X 248 is beside it.
            std::vector<const StageGizmo*> at200, at248;
            for (const StageGizmo& g : v.batch3().gizmos) {
                if (g.type != 6065) continue;
                const float mid = (g.left() + g.right()) * 0.5f;
                if (nearf(mid, 200.0f)) at200.push_back(&g);
                else if (nearf(mid, 248.0f)) at248.push_back(&g);
                std::printf("   crate box x %.1f..%.1f y %.1f..%.1f\n", g.left(), g.right(), g.top(), g.bottom());
            }
            std::sort(at200.begin(), at200.end(), [](const StageGizmo* a, const StageGizmo* b) { return a->bottom() > b->bottom(); });
            const StageGizmo* ground = at200.size() == 2 ? at200[0] : nullptr;
            const StageGizmo* dropped = at200.size() == 2 ? at200[1] : nullptr;
            const StageGizmo* beside = at248.size() == 1 ? at248[0] : nullptr;
            CHECK(ground && nearf(ground->left(), 176.0f) && nearf(ground->top(), 160.0f) && nearf(ground->bottom(), 208.0f),
                  "Crate on the ground: 48 x 48 box, x 176..224, y 160..208");
            CHECK(beside && nearf(beside->bottom(), 208.0f) && nearf(beside->left(), 224.0f), "Crate beside it: on the same ground, flush");
            CHECK(dropped && nearf(dropped->bottom(), 160.0f), "Crate dropped onto a crate: rests on its top");
        }

        // Crate contents (Demo 2.1 FUN_0058ff30 / FUN_00590150 / FUN_005037c0 [C]). Crate box x 176..224, y 160..208. A coin in
        // cell (12, 11) = 192..208 x 176..192 lies inside it: taken in at play start. A coin in cell (10, 11) = 160..176 only
        // touches it and misses the box 4 px in (180..220): stays live, unhit.
        {
            v.newLevel("b3cratecoin");
            put(v, "EventObject", {{"Type", 6065}, {"X", 200.0}, {"Y", 208.0}});
            put(v, "Item", {{"Index", 11 * v.level().widthTiles + 12}, {"Type", 2001}});
            put(v, "Item", {{"Index", 11 * v.level().widthTiles + 10}, {"Type", 2001}});
            // Splunkin Groveyard: a coin in the crate's top-left tile (11, 10) = 176..192 x 160..176 is inside the crate's own
            // box (the 2.1 draw dump has such coins at the contents' priority 44) [C].
            put(v, "Item", {{"Index", 10 * v.level().widthTiles + 11}, {"Type", 2001}});
            v.startPlaytest(40, 208);
            ticks(30);
            size_t crate = 0;
            for (size_t i = 0; i < v.batch3().gizmos.size(); ++i)
                if (v.batch3().gizmos[i].type == 6065) crate = i;
            int liveInside = 0, liveBeside = 0;
            for (const Item& it : v.items()) {
                liveInside += it.type() == 2001 && nearf(it.x(), 200.0f, 1.0f);
                liveBeside += it.type() == 2001 && nearf(it.x(), 168.0f, 1.0f);
            }
            const int coins0 = v.coins();
            CHECK(v.batch3().crateItems.size() == 2 && liveInside == 0 && coins0 == 0,
                  "Crate contents: coins inside the crate (a middle tile and an edge tile) are taken in at play start");
            CHECK(liveBeside == 1, "Crate contents: a coin half over the crate stays live");
            v.damageCrate(crate, 6);
            v.flushCrateReleases();
            CHECK(v.coins() == coins0 + 2 && v.batch3().crateItems.empty() && !v.batch3().gizmos[crate].active,
                  "Crate contents: breaking the crate collects the coins inside (2001)");
        }
        // The level list path (AppContext::startLevel): the level is opened while not playing, then setPlaying(true). The
        // crate must still take its coins in (Mario's New Adventure! 2-3: they stayed loose and drew over the crate), once.
        {
            v.setPlaying(false);
            v.newLevel("b3cratemenu");
            put(v, "EventObject", {{"Type", 6065}, {"X", 200.0}, {"Y", 208.0}});
            put(v, "Item", {{"Index", 11 * v.level().widthTiles + 12}, {"Type", 2001}});
            put(v, "Item", {{"Index", 10 * v.level().widthTiles + 11}, {"Type", 2001}});
            const bool editorKeeps = v.batch3().crateItems.empty() && !v.cratesCaptured();
            v.setPlaying(true);
            const size_t held = v.batch3().crateItems.size();
            int live = 0;
            for (const Item& it : v.items()) live += it.type() == 2001;
            v.setPlaying(true);  // already playing: no second capture (it would clear the held list)
            CHECK(editorKeeps, "Crate contents: not taken in while the level is only open (editor / list)");
            CHECK(held == 2 && live == 0, "Crate contents: open, then setPlaying(true) -> the coins are taken in");
            CHECK(v.batch3().crateItems.size() == 2, "Crate contents: setPlaying(true) again keeps them (taken in once)");
            ticks(10);
            CHECK(v.batch3().crateItems.size() == 2, "Crate contents: still held after ticks");
        }
        // An enemy inside does not move (no tick) until the break, then walks again from where it was.
        {
            v.newLevel("b3crateenemy");
            put(v, "EventObject", {{"Type", 6065}, {"X", 200.0}, {"Y", 208.0}});
            put(v, "Enemy", {{"Type", 3001}, {"X", 200.0}, {"Y", 192.0}});
            v.startPlaytest(40, 208);
            size_t crate = 0;
            for (size_t i = 0; i < v.batch3().gizmos.size(); ++i)
                if (v.batch3().gizmos[i].type == 6065) crate = i;
            const bool taken = v.batch3().crateEnemies.size() == 1;
            ticks(60);
            const bool still = taken && v.batch3().crateEnemies.size() == 1 && nearf(v.batch3().crateEnemies[0].enemy.x(), 200.0f) &&
                               nearf(v.batch3().crateEnemies[0].enemy.y(), 192.0f);
            int liveGoombas = 0;
            for (const Enemy& e : v.enemies()) liveGoombas += e.type() == 3001 && e.state() != Enemy::State::Gone;
            CHECK(taken && still && liveGoombas == 0, "Crate contents: an enemy inside is taken in and does not move");
            v.damageCrate(crate, 6);
            v.flushCrateReleases();
            liveGoombas = 0;
            for (const Enemy& e : v.enemies()) liveGoombas += e.type() == 3001 && e.state() != Enemy::State::Gone;
            CHECK(liveGoombas == 1 && v.batch3().crateEnemies.empty(), "Crate contents: the break gives the enemy back");
        }
        CHECK(StageGizmo::crateBumpDamage(0) == 1 && StageGizmo::crateBumpDamage(2) == 0 && StageGizmo::crateBumpDamage(4) == 3 &&
                  StageGizmo::crateHitDamage(1, 3) == 2 && StageGizmo::crateHitDamage(1, 0) == 0 && StageGizmo::crateHitDamage(7, 0) == 1 &&
                  StageGizmo::crateHitDamage(0xd, 3) == 6 && StageGizmo::crateHitDamage(0xc, 2) == 0,
              "Crate damage table (FUN_00502b60 / vf61 case 0x33)");
        // Attacks (vf254 @00503ce0, vf61 @005019e0 case 0x4a, FUN_00502e00) [C].
        CHECK(StageGizmo::crateCanBeHit(2, 3) && !StageGizmo::crateCanBeHit(2, 0) && StageGizmo::crateCanBeHit(0xc, 2) &&
                  !StageGizmo::crateCanBeHit(4, 0) && !StageGizmo::crateCanBeHit(3, 0),
              "Crate attacks: fireball only hurts Ice; spin / stomp kinds 3 and 4 never reach it");
        CHECK(StageGizmo::crateAttackClass(5, false, 2, false) == 0xb && StageGizmo::crateAttackClass(7, false, 2, false) == 2 &&
                  StageGizmo::crateAttackClass(0xc, false, 2, false) == 0xd && StageGizmo::crateAttackClass(0x10, false, 2, false) < 0 &&
                  StageGizmo::crateAttackClass(0x10, false, 0xe, false) == 0x11 && StageGizmo::crateAttackClass(1, false, 2, false) == 3,
              "Crate attacks: kind -> class (shell 0xb, hammer 2, Bob-omb 0xd, Giant touch 0x11, tail 3)");
        CHECK(StageGizmo::crateHitDamage(StageGizmo::crateLandClass(true, false), 0) == 1 &&
                  StageGizmo::crateHitDamage(StageGizmo::crateLandClass(false, false), 3) == 3 &&
                  StageGizmo::crateHitDamage(StageGizmo::crateLandClass(false, true), 4) == 6,
              "Crate ground pound: Wooden 1, Ice 3 (big Mario), Crystal 6 (Goomba's Shoe)");
        {
            v.newLevel("b3crateattack");
            put(v, "EventObject", {{"Type", 6065}, {"X", 200.0}, {"Y", 208.0}});                     // Wooden
            put(v, "EventObject", {{"Type", 6065}, {"X", 296.0}, {"Y", 208.0}, {"SubType", 3}});    // Ice
            put(v, "Enemy", {{"Type", 3015}, {"X", 200.0}, {"Y", 200.0}});                          // a Hammer Bro inside the Wooden one
            v.startPlaytest(40, 208);
            ticks(5);
            size_t wooden = 0, ice = 0;
            for (size_t i = 0; i < v.batch3().gizmos.size(); ++i) {
                const StageGizmo& g = v.batch3().gizmos[i];
                if (g.type != 6065) continue;
                if (g.crateKind == 3) ice = i; else wooden = i;
            }
            CHECK(v.crateOtherCount() == 1 && v.batch1().hammerBros.empty(), "Crate contents: a Hammer Bro inside is taken in");
            const StageGizmo& w = v.batch3().gizmos[wooden];
            const StageGizmo& ic = v.batch3().gizmos[ice];
            const bool woodRefuses = !v.attackCrates(w.left(), w.top(), w.right(), w.bottom(), 2) && w.crateHp == 6;
            const bool iceTakes = v.attackCrates(ic.left(), ic.top(), ic.right(), ic.bottom(), 2) && ic.crateHp == 4;
            v.attackCrates(ic.left(), ic.top(), ic.right(), ic.bottom(), 2);
            const bool waited = ic.crateHp == 4;
            CHECK(woodRefuses && iceTakes && waited, "Crate attacks: a fireball hurts only the Ice crate (2), then 2 ticks of no hits");
            ticks(3);
            v.attackCrates(w.left(), w.top(), w.right(), w.bottom(), 0xc);  // Bob-omb blast: 3
            v.attackCrates(w.left(), w.top(), w.right(), w.bottom(), 0xc);  // within the wait: nothing
            CHECK(w.crateHp == 3 && w.active, "Crate attacks: a Bob-omb blast takes 3 from a Wooden crate");
            ticks(3);
            v.attackCrates(w.left(), w.top(), w.right(), w.bottom(), 5);  // a kicked shell: 3 more breaks it
            v.flushCrateReleases();
            CHECK(!w.active && v.crateOtherCount() == 0 && v.batch1().hammerBros.size() == 1 && v.batch3().cratePieces.size() == 19,
                  "Crate attacks: a shell breaks it; the Hammer Bro comes back; 3 x 3 tiles + 10 = 19 pieces");
        }
        // The break from inside the list loops, through the real tick: the returns wait until the end of the tick, so no list
        // grows while it is walked. The lists are shrunk to their size first, so a push in the loop would reallocate under it.
        {
            v.newLevel("b3crateshell");
            put(v, "EventObject", {{"Type", 6065}, {"X", 200.0}, {"Y", 208.0}});
            put(v, "Enemy", {{"Type", 3001}, {"X", 200.0}, {"Y", 192.0}});  // a Goomba inside
            put(v, "Enemy", {{"Type", 3002}, {"X", 120.0}, {"Y", 208.0}});  // a Koopa, kicked into a shell below
            v.startPlaytest(40, 208);
            ticks(2);
            size_t crate = 0;
            for (size_t i = 0; i < v.batch3().gizmos.size(); ++i)
                if (v.batch3().gizmos[i].type == 6065) crate = i;
            v.batch3ForTest().gizmos[crate].crateHp = 1;
            for (Enemy& e : v.enemiesForTest())
                if (e.type() == 3002) e.kick(0.0f);
            v.enemiesForTest().shrink_to_fit();
            const bool held = v.batch3().crateEnemies.size() == 1;
            for (int i = 0; i < 90 && v.batch3().gizmos[crate].active; ++i) v.tick();
            int goombas = 0;
            for (const Enemy& e : v.enemies()) goombas += e.type() == 3001;
            CHECK(held && !v.batch3().gizmos[crate].active && goombas == 1 && v.batch3().crateEnemies.empty(),
                  "Crate in play: a kicked shell breaks a crate holding a Goomba; the Goomba comes back after the loop");
        }
        {
            v.newLevel("b3crateblast");
            put(v, "EventObject", {{"Type", 6065}, {"X", 200.0}, {"Y", 208.0}});
            put(v, "Enemy", {{"Type", 3022}, {"X", 200.0}, {"Y", 208.0}});  // a Bob-omb inside
            put(v, "Enemy", {{"Type", 3022}, {"X", 160.0}, {"Y", 208.0}});  // a Bob-omb beside it (its blast, x +-24, reaches 184), lit below
            v.startPlaytest(40, 208);
            ticks(2);
            size_t crate = 0;
            for (size_t i = 0; i < v.batch3().gizmos.size(); ++i)
                if (v.batch3().gizmos[i].type == 6065) crate = i;
            v.batch3ForTest().gizmos[crate].crateHp = 1;
            const bool held = v.crateOtherCount() == 1 && v.batch3().bobombs.size() == 1;
            for (Bobomb& b : v.batch3ForTest().bobombs) { b.ignite(); b.setFuse(2); }
            v.batch3ForTest().bobombs.shrink_to_fit();
            for (int i = 0; i < 60 && v.batch3().gizmos[crate].active; ++i) v.tick();
            bool back = false;
            for (const Bobomb& b : v.batch3().bobombs) back = back || nearf(b.x(), 200.0f, 1.0f);
            CHECK(held && !v.batch3().gizmos[crate].active && v.crateOtherCount() == 0 && back,
                  "Crate in play: a Bob-omb blast breaks a crate holding a Bob-omb; it comes back after the loop");
        }
        // Custom enemies (3068) and the other lists 2.1 takes (vf272 / vf270 yes): a Splunkin-style custom enemy, a Dry Bones,
        // a Goombud (VariantEnemy) and a Chain Chomp are taken in, a Rocky Wrench (vf270 no) is not.
        {
            v.newLevel("b3crateothers");
            put(v, "EventObject", {{"Type", 6065}, {"X", 200.0}, {"Y", 208.0}, {"Width", 6}});
            put(v, "Enemy", {{"Type", 3068}, {"X", 168.0}, {"Y", 200.0}});
            put(v, "Enemy", {{"Type", 3025}, {"X", 184.0}, {"Y", 208.0}});
            put(v, "Enemy", {{"Type", 3074}, {"X", 200.0}, {"Y", 208.0}});
            put(v, "Enemy", {{"Type", 3021}, {"X", 216.0}, {"Y", 208.0}});
            put(v, "Enemy", {{"Type", 3036}, {"X", 240.0}, {"Y", 208.0}});
            v.startPlaytest(40, 208);
            ticks(2);
            const size_t taken = v.crateOtherCount();
            CHECK(taken == 4 && v.batch3().customEnemies.empty() && v.batch1().dryBones.empty() && v.batch3().variants.empty() &&
                      v.batch2().chomps.empty() && v.batch3().rockyWrenches.size() == 1,
                  "Crate contents: custom enemy, Dry Bones, Goombud, Chain Chomp taken in; Rocky Wrench (2.1 says no) stays");
            size_t crate = 0;
            for (size_t i = 0; i < v.batch3().gizmos.size(); ++i)
                if (v.batch3().gizmos[i].type == 6065) crate = i;
            v.damageCrate(crate, 6);
            v.flushCrateReleases();
            CHECK(v.crateOtherCount() == 0 && v.batch3().customEnemies.size() == 1 && nearf(v.batch3().customEnemies[0].x(), 168.0f) &&
                      nearf(v.batch3().customEnemies[0].y(), 200.0f) && v.batch3().variants.size() == 1 && v.batch1().dryBones.size() == 1,
                  "Crate contents: the break gives them back where they were placed");
        }

        // Camera Boundary (6053, CameraBoundary scroll lock, GizmosBatch4.h): Direction 1 (Left) keeps the view's left edge at
        // or right of it; Direction 0 (Right) keeps the view's right edge at or left of it, while Mario is on his side.
        v.newLevel("b3camb");
        put(v, "EventObject", {{"Type", 6053}, {"X", 300.0}, {"Y", 0.0}, {"Width", 1}, {"Height", 15}, {"Direction", 1}});
        v.startPlaytest(350, 208);
        ticks(30);
        CHECK(v.cameraX() >= 300.0 - 0.01, "Camera Boundary in play (Left): the view's left edge stays at the boundary");
        v.newLevel("b3camb2");
        put(v, "EventObject", {{"Type", 6053}, {"X", 600.0}, {"Y", 0.0}, {"Width", 1}, {"Height", 15}, {"Direction", 0}});
        v.startPlaytest(500, 208);
        ticks(30);
        CHECK(v.cameraX() + screenLayout().worldW <= 616.0 + 0.01, "Camera Boundary in play (Right): the view's right edge stays at the boundary");

        // Yoshi: Mario falls onto him and mounts, Up + Jump gets off (Demo FUN_005e8540 controller option 1 [C]).
        v.newLevel("b3yoshi");
        put(v, "Vehicle", {{"Type", 8001}, {"Hatched", true}, {"X", 200.0}, {"Y", 208.0}});
        v.startPlaytest(200, 150);
        for (int i = 0; i < 90 && v.batch3().yoshiRider < 0; ++i) v.tick();
        CHECK(v.batch3().yoshiRider == 0 && v.batch3().yoshis[0].mounted(), "Yoshi in play: Mario falling onto him mounts");
        ticks(5);
        {
            // Yoshi stays under Mario, 1 px ahead of him (rider x = Yoshi x -1 facing right / +1 facing left, FUN_00506a40 [C]).
            const YoshiVehicle& yv = v.batch3().yoshis[0];
            CHECK(std::fabs(yv.x() - (v.playerX() + yv.facing())) < 0.5f && std::fabs(yv.y() - v.playerY()) < 0.5f,
                  "Yoshi in play: Yoshi moves with Mario (1 px ahead of him)");
        }
        key(SDLK_UP, true); key(SDLK_z, true);
        ticks(2);
        key(SDLK_UP, false); key(SDLK_z, false);
        CHECK(v.batch3().yoshiRider < 0 && !v.batch3().yoshis[0].mounted() && v.playerY() < 208.0f - 0.5f,
              "Yoshi in play: Up + Jump gets off with a jump");
        ticks(5);

        // Hurt while mounted: Yoshi runs away, small Mario lives.
        v.newLevel("b3yoshihurt");
        put(v, "Vehicle", {{"Type", 8005}, {"Hatched", true}, {"X", 200.0}, {"Y", 208.0}});
        put(v, "Enemy", {{"Type", 3001}, {"X", 232.0}, {"Y", 208.0}});
        v.startPlaytest(200, 150);
        for (int i = 0; i < 90 && v.batch3().yoshiRider < 0; ++i) v.tick();
        const bool mountedFirst = v.batch3().yoshiRider == 0;
        ev = LevelViewer::Event::None;
        for (int i = 0; i < 300 && v.batch3().yoshiRider == 0; ++i) { v.tick(); ev = v.takeEvent(); }
        CHECK(mountedFirst && v.batch3().yoshiRider < 0 && v.batch3().yoshis[0].runaway() && ev == LevelViewer::Event::None,
              "Yoshi in play: a hit while mounted scares Yoshi away and Mario survives");

        // Tongue eats a Goomba in front of Yoshi.
        v.newLevel("b3yoshitongue");
        put(v, "Vehicle", {{"Type", 8001}, {"Hatched", true}, {"X", 200.0}, {"Y", 208.0}});
        put(v, "Enemy", {{"Type", 3001}, {"X", 248.0}, {"Y", 208.0}});
        v.startPlaytest(200, 150);
        for (int i = 0; i < 90 && v.batch3().yoshiRider < 0; ++i) v.tick();
        key(SDLK_x, true);
        ticks(1);
        key(SDLK_x, false);
        ticks(20);
        int alive = 0;
        for (const Enemy& e : v.enemies()) alive += e.type() == 3001 && e.state() != Enemy::State::Gone;
        CHECK(v.batch3().yoshiRider == 0 && alive == 0, "Yoshi in play: the tongue eats a Goomba");

        // Goomba's Shoe: Mario lands on it, it moves with him, Run + Down dismounts.
        v.newLevel("b7shoe");
        put(v, "Vehicle", {{"Type", 8004}, {"X", 200.0}, {"Y", 208.0}});
        v.startPlaytest(200, 150);
        for (int i = 0; i < 90 && v.batch3().shoeRider < 0; ++i) v.tick();
        CHECK(v.batch3().shoeRider == 0 && v.batch3().shoes[0].mounted(), "Goomba's Shoe in play: Mario falling onto it mounts");
        ticks(5);
        CHECK(std::fabs(v.batch3().shoes[0].x() - v.playerX()) < 0.5f && std::fabs(v.batch3().shoes[0].y() - v.playerY()) < 0.5f,
              "Goomba's Shoe in play: the shoe moves with Mario");
        key(SDLK_x, true); key(SDLK_DOWN, true);
        ticks(2);
        key(SDLK_x, false); key(SDLK_DOWN, false);
        CHECK(v.batch3().shoeRider < 0 && !v.batch3().shoes[0].mounted(), "Goomba's Shoe in play: Run + Down dismounts");
        ticks(5);

        // Goomba's Shoe hit: Mario is knocked off, the shoe stays (Demo 2.1).
        v.newLevel("b7shoehurt");
        put(v, "Vehicle", {{"Type", 8004}, {"X", 200.0}, {"Y", 208.0}});
        put(v, "Enemy", {{"Type", 3001}, {"X", 232.0}, {"Y", 208.0}});
        v.startPlaytest(200, 150);
        for (int i = 0; i < 90 && v.batch3().shoeRider < 0; ++i) v.tick();
        const bool shoeFirst = v.batch3().shoeRider == 0;
        ev = LevelViewer::Event::None;
        for (int i = 0; i < 300 && v.batch3().shoeRider == 0; ++i) { v.tick(); ev = v.takeEvent(); }
        CHECK(shoeFirst && v.batch3().shoeRider < 0 && v.batch3().shoes.size() == 1 && !v.batch3().shoes[0].mounted() && ev == LevelViewer::Event::None,
              "Goomba's Shoe in play: a hit knocks Mario off, he survives and the shoe stays");

        // Clown Car: Mario lands in it, holding Jump rises and he rises with it.
        v.newLevel("b7clown");
        put(v, "Vehicle", {{"Type", 8003}, {"X", 200.0}, {"Y", 208.0}});
        v.startPlaytest(200, 150);
        for (int i = 0; i < 90 && v.batch3().clownRider < 0; ++i) v.tick();
        CHECK(v.batch3().clownRider == 0 && v.batch3().clownCars[0].mounted(), "Clown Car in play: Mario falling into it mounts");
        key(SDLK_z, true);
        ticks(20);
        key(SDLK_z, false);
        CHECK(v.batch3().clownCars[0].y() < 200.0f && std::fabs(v.batch3().clownCars[0].y() - ClownCar::riderUp(v.player().height()) - v.playerY()) < 0.5f,
              "Clown Car in play: Jump lifts the car and Mario stays in it, his head over the rim");
        key(SDLK_x, true); key(SDLK_DOWN, true);
        ticks(2);
        key(SDLK_x, false); key(SDLK_DOWN, false);
        CHECK(v.batch3().clownRider < 0 && !v.batch3().clownCars[0].mounted(), "Clown Car in play: Run + Down gets out");
        ticks(5);

        // Helmets: touching a Spiny helmet wears it; a hit then uses it up, Mario survives.
        v.newLevel("b7helm");
        put(v, "Helmet", {{"Type", 9002}, {"X", 200.0}, {"Y", 208.0}});
        put(v, "Enemy", {{"Type", 3001}, {"X", 232.0}, {"Y", 208.0}});
        v.startPlaytest(200, 208);
        ticks(2);
        CHECK(v.batch3().helmetWorn == 0 && v.batch3().helmets[0].worn() && v.batch3().helmets[0].spikesOverhead(),
              "Helmet in play: touching a Spiny helmet wears it");
        ev = LevelViewer::Event::None;
        for (int i = 0; i < 300 && v.batch3().helmetWorn == 0; ++i) { v.tick(); ev = v.takeEvent(); }
        CHECK(v.batch3().helmetWorn < 0 && v.batch3().helmets[0].broken() && ev == LevelViewer::Event::None,
              "Helmet in play: a hit uses the helmet up and Mario survives");
    }
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
}

// --- B3 walkers: 3035 Monty Mole, 3036 Rocky Wrench, 3041 Magikoopa, 3083 Rex (rules: docs/object_index.md, B3 walkers) ---
static void walkers() {
    auto ground = [](int, int ty) { return ty >= 13; };  // ground top at y = 208
    bool s = false, h = false;

    // Monty Mole: side touch hurts; a stomp squashes it (frame 128), then it is gone.
    MontyMole mm(200, 208);
    for (int i = 0; i < 5; ++i) mm.tick(ground, 400.0f, 100.0f);
    CHECK(nearf(mm.y(), 208.0f) && (mm.frame() == 129 || mm.frame() == 130), "Monty Mole: stands on the ground, walk frame 129/130");
    CHECK(mm.checkMario(mm.x() + 10.0f, 208.0f, 12, 16, false, s, h) && h && !s && !mm.gone(), "Monty Mole: side touch hurts");
    CHECK(mm.checkMario(mm.x(), 196.0f, 12, 16, true, s, h) && s && !h && mm.squashed() && mm.frame() == 128,
          "Monty Mole: stomp from above squashes it (frame 128)");
    for (int i = 0; i < 30; ++i) mm.tick(ground, 400.0f, 100.0f);
    CHECK(mm.gone() && !mm.checkMario(mm.x(), 196.0f, 12, 16, true, s, h), "Monty Mole: squashed then gone, no more contact");

    // Rocky Wrench: hidden until it pops up; a stomp kills it; its Wrench throw hurts.
    RockyWrench rw(300, 208);
    CHECK(!rw.popped() && !rw.checkMario(300, 196, 12, 16, true, s, h), "Rocky Wrench: hidden at the start and cannot be stomped");
    int thrown = 0;
    for (int i = 0; i < 80; ++i) thrown += rw.tick(100.0f);  // sunk 20, rise 20, up: release 40 ticks in
    CHECK(rw.popped() && thrown == 1 && rw.wrenches().size() == 1, "Rocky Wrench: rises out of its hole and throws its first Wrench");
    CHECK(nearf(rw.y(), 198.0f) && nearf(rw.homeY(), 208.0f), "Rocky Wrench: placed Y is the hidden spot, it rises 10 px (2019 vfunction111)");
    const EnemyShot wr = rw.wrenches()[0];
    CHECK(nearf(wr.vx, -1.0f) && nearf(wr.vy, 0.0f) && !wr.gravity && wr.life == 0, "Rocky Wrench: the Wrench flies straight at Mario's side at 1.0 (Demo 2.1)");
    CHECK(nearf(wr.x, 300.0f - 16.0f), "Rocky Wrench: the Wrench spawns 16 px to the throwing side (confirmed)");
    CHECK(rw.hurtsMario(wr.x, wr.y, 12, 16) && !rw.hurtsMario(wr.x, wr.y, 12, 16), "Rocky Wrench: a Wrench touching Mario hurts once");
    // Mario falls onto it with his feet 6 px below its head (rw.y() 198, box 182..198): a stomp. It shows only 10 px over the
    // ground, so the stomp band is widened to the upper half of its body (feet up to 194).
    CHECK(rw.checkMario(300, 188, 12, 16, true, s, h) && s && rw.gone(), "Rocky Wrench: stomp kills it once it is up");
    RockyWrench rw2(300, 208);
    for (int i = 0; i < 60; ++i) rw2.tick(100.0f);
    CHECK(rw2.popped() && rw2.checkMario(300, 192, 12, 16, true, s, h) && s && !h && rw2.gone(),
          "Rocky Wrench: a falling Mario on its upper half (feet 192, head at 182) stomps it");
    RockyWrench rw4(300, 208);
    for (int i = 0; i < 60; ++i) rw4.tick(100.0f);
    CHECK(rw4.checkMario(310, 198, 12, 16, false, s, h) && h && !s && !rw4.gone(), "Rocky Wrench: a side touch (not falling) hurts");
    RockyWrench rw3(300, 208);
    CHECK(!rw3.popped() && !rw3.checkMario(300, 200, 12, 16, true, s, h) && !s && !h,
          "Rocky Wrench: sunk in the ground, no contact");
    int sunkAgain = 0;
    for (int i = 0; i < 400 && !sunkAgain; ++i) { rw3.tick(100.0f); if (i > 100 && !rw3.popped()) sunkAgain = 1; }
    CHECK(sunkAgain == 1, "Rocky Wrench: sinks back into the ground after its up phase");
    CHECK(RockyWrench::kPriorityBehindTiles == 14, "Rocky Wrench: draw priority 14, behind the tile layer 15 (2019 vfunction224)");

    // Burner (6033): Direction default 1 = up; 0 left, 2 right, 3 down; sprite rotation (Direction - 1) * 90 (2019 ctor @ 0x005a56e0,
    // Burner::vfunction40 @ 0x005a5d10). A burner with no Direction key (Jenn's 3rd Attempt) shoots up, standing on the ground.
    CHECK(BurnerHazard::kDefaultDirection == 1 && BurnerHazard(100, 208).direction() == 1, "Burner: default Direction 1 = up (confirmed)");
    CHECK(nearf(static_cast<float>(BurnerHazard::spriteAngle(1)), 0.0f) && nearf(static_cast<float>(BurnerHazard::spriteAngle(2)), 90.0f) &&
              nearf(static_cast<float>(BurnerHazard::spriteAngle(0)), -90.0f) && nearf(static_cast<float>(BurnerHazard::spriteAngle(3)), 180.0f),
          "Burner: sprite rotation (Direction - 1) * 90 (confirmed)");
    for (int d = 0; d < 4; ++d) {
        float fx = 0, fy = 0;
        BurnerHazard::flameSpot(100, 208, d, fx, fy);
        const BurnerHazard::FlameBox b = BurnerHazard::flameBox(100, 208, d);
        const float cx = (b.l + b.r) * 0.5f, cy = (b.t + b.b) * 0.5f;
        const bool vertical = d == 1 || d == 3;
        // The flame lies on the side its Direction names: left of / above / right of / below the 16x16 burner (92..108, 192..208).
        const bool side = d == 0 ? b.r < 92 : d == 1 ? b.b < 192 : d == 2 ? b.l > 108 : b.t > 208;
        CHECK(side && (vertical ? nearf(cx, 100.0f, 1.0f) : cy > 192 && cy < 208), "Burner: flame box on the side of its Direction");
        CHECK(vertical ? nearf(fx, 100.0f) : (d == 0 ? fx < 92 : fx > 108), "Burner: flame sprite on the side of its Direction");
    }
    {
        BurnerHazard up(100, 208);  // Action 0: in the flame state from the start; lit from tick 90 of the 180 cycle
        for (int i = 0; i < 100; ++i) up.tick();
        CHECK(up.flaming() && up.hurtsMario(100, 200, 12, 16) && !up.hurtsMario(140, 208, 12, 16), "Burner: an up flame hurts Mario above it, not beside it");
    }

    // Magikoopa: side touch hurts; a cast (counter 72) fires its aimed blast when the counter reaches 60 (tick 12), then it
    // teleports when the counter reaches 1 (tick 71). A stomp kills it.
    Magikoopa mk(200, 208);
    CHECK(mk.checkMario(210.0f, 208.0f, 12, 16, false, s, h) && h && !s && !mk.gone(), "Magikoopa: side touch hurts");
    Magikoopa mg(200, 208);
    mg.beginCast();
    CHECK(mg.castCounter() == 72, "Magikoopa: a cast starts the counter at 72 (confirmed 0x48)");
    for (int i = 0; i < 11; ++i) mg.tick(100.0f, 208.0f);
    CHECK(mg.blasts().empty(), "Magikoopa: no blast before the counter reaches 60 (tick 12)");
    mg.tick(100.0f, 208.0f);
    CHECK(mg.blasts().size() == 1 && mg.blasts()[0].vx < 0.0f && nearf(std::fabs(mg.blasts()[0].vx), 0.75f, 0.01f),
          "Magikoopa: fires an aimed blast at counter 60 (speed 0.75 toward Mario)");
    for (int i = 0; i < 59; ++i) mg.tick(100.0f, 208.0f);
    CHECK(mg.teleporting(), "Magikoopa: teleports when the counter reaches 1 (tick 71)");
    for (int i = 0; i < 60; ++i) mg.tick(100.0f, 208.0f);
    CHECK(std::fabs(mg.x() - 100.0f) >= 48.0f, "Magikoopa: relocates at teleport timer 60, at least 48 px from Mario [C]");
    for (int i = 0; i < 60; ++i) mg.tick(100.0f, 208.0f);
    CHECK(!mg.teleporting() && mg.visible(), "Magikoopa: back to idle at teleport timer 120");
    const EnemyShot bl = mg.blasts()[0];
    CHECK(mg.hurtsMario(bl.x, bl.y, 12, 16), "Magikoopa: its blast hurts Mario");
    CHECK(mk.checkMario(200.0f, 186.0f, 12, 16, true, s, h) && s && mk.gone(), "Magikoopa: stomp kills it");

    // Rex: side touch hurts; the first stomp squashes, the second defeats it.
    RexEnemy rx(200, 208);
    for (int i = 0; i < 3; ++i) rx.tick(ground, 400.0f);
    CHECK(rx.checkMario(rx.x(), 200.0f, 12, 16, false, s, h) && h && !rx.defeated(), "Rex: side touch hurts");
    CHECK(rx.checkMario(rx.x(), 196.0f, 12, 16, true, s, h) && s && rx.squashedOnce() && !rx.defeated(),
          "Rex: first stomp squashes it and it is not defeated yet");
    CHECK(rx.checkMario(rx.x(), 204.0f, 12, 16, true, s, h) && s && rx.defeated(), "Rex: second stomp defeats it");
    CHECK(rx.showingStomp(), "Rex: the second stomp shows the flat Stomped frame (Demo 2.1 FUN_004ac4e0 [C])");
    for (int i = 0; i < RexEnemy::kStompedTicks; ++i) rx.tick(ground, 400.0f);
    CHECK(!rx.showingStomp() && !rx.checkMario(rx.x(), 204.0f, 12, 16, true, s, h), "Rex: then it is gone (41 ticks [C])");
    {   // Demo 2.1 FUN_004ac3a0 / FUN_004ac0d0 [C]: the first stomp freezes it 21 ticks, then it walks on at 1.0
        RexEnemy rf(200, 208);
        rf.tick(ground, 400.0f);
        rf.stomp();
        const float x0 = rf.x();
        for (int i = 0; i < RexEnemy::kSquashFreezeTicks; ++i) rf.tick(ground, 400.0f);
        CHECK(nearf(rf.x(), x0), "Rex: stands still for 21 ticks after the first stomp");
        rf.tick(ground, 400.0f);
        CHECK(nearf(rf.x(), x0 - 1.0f), "Rex: then walks on squashed at 1.0 a tick");
    }
    {   // no ledge turn [C]: the factory never sets the ledge byte +0x138, so Rex walks off a ledge
        const auto ledge = [](int tx, int ty) { return ty >= 13 && tx >= 10; };
        RexEnemy rl(176, 208);
        for (int i = 0; i < 40; ++i) rl.tick(ledge, 400.0f);
        CHECK(rl.faceLeft() && rl.x() < 160.0f, "Rex: walks off a ledge instead of turning");
    }
    {   // it faces the way it walks (drawn mirrored while facing left, every enemy)
        const auto wallAt = [](int tx, int ty) { return ty >= 13 || tx >= 14; };
        RexEnemy rw(216, 208, false);
        bool turned = false;
        for (int i = 0; i < 60 && !turned; ++i) { rw.tick(wallAt, 400.0f); turned = rw.faceLeft(); }
        CHECK(turned, "Rex: turns at a wall and faces the other way");
    }
    RexEnemy rs(200, 208, true, true);
    CHECK(rs.squashedOnce(), "Rex: IsSquished starts it squashed (one stomp left)");
}

// --- 1.0 B3 enemy parity, batch 1: Boo ring, Eerie, FollowingCloud ---
static void b3EnemyParity() {
    // Boo CirclingBuddies: radius age^2 * 0.01 up to 40, then 1 degree a tick [C numbers]
    BooEnemy ring(200, 100, false, 0.0f);
    for (int i = 0; i < 10; ++i) ring.tick(0, 0, true);
    CHECK(nearf(ring.orbitRadius(), 0.81f) && ring.orbitAngleDeg() == 0.0f, "Boo ring: radius 9^2*0.01 after 10 ticks, no turn yet");
    for (int i = 0; i < 100; ++i) ring.tick(0, 0, true);
    CHECK(nearf(ring.orbitRadius(), 40.0f) && ring.orbitAngleDeg() > 0.0f, "Boo ring: capped at 40 px, then it turns");
    const float a0 = ring.orbitAngleDeg();
    ring.tick(0, 0, true);
    CHECK(nearf(ring.orbitAngleDeg() - a0, 1.0f) && !ring.isHiding(), "Boo ring: 1 degree a tick, never hides");
    BooEnemy wide(200, 100, true, 0.0f);
    for (int i = 0; i < 400; ++i) wide.tick(0, 0, false);
    CHECK(nearf(wide.orbitRadius(), 80.0f), "Boo ring: Winged radius 80");
    // Eerie: confirmed Demo 2.1 speeds / amplitude
    EerieEnemy straight(100, 100);
    straight.tick();
    CHECK(nearf(straight.x(), 99.0f) && nearf(straight.y(), 100.0f), "Eerie: straight, left at 1.0, no wave");
    EerieEnemy fast(100, 100, 0, 1, true);
    fast.tick();
    CHECK(nearf(fast.x(), 101.5f), "Eerie: Winged straight goes right at 1.5");
    EerieEnemy wave(100, 100, 1, 0);
    float lo = 1e9f, hi = -1e9f;
    for (int i = 0; i < 400; ++i) { wave.tick(); lo = std::min(lo, wave.y()); hi = std::max(hi, wave.y()); }
    CHECK(hi > 100 + 44 && lo < 100 - 44 && hi <= 145.01f && lo >= 54.99f, "Eerie: wave amplitude 45 px");
    EerieEnemy w1(100, 100, 1, 0), w2(100, 100, 2, 0);
    for (int i = 0; i < 5; ++i) { w1.tick(); w2.tick(); }
    CHECK(w1.y() != 100 && ((w1.y() > 100) != (w2.y() > 100)), "Eerie: MoveType 1 and 2 wave in opposite phase");
    CHECK(nearf(EerieEnemy(0, 0, 1, 0).facingRight() ? 1.0f : 0.0f, 0.0f) && EerieEnemy(0, 0, 0, 1).facingRight(), "Eerie: Direction 0 left, 1 right");
    // FollowingCloud: 5% chase, damps inside 16 px
    FollowingCloud c(0, 0);
    c.tick(100, 0);
    CHECK(nearf(c.vx(), 5.0f) && nearf(c.x(), 5.0f), "FollowingCloud: velocity = 0.05 x distance");
    FollowingCloud n(0, 0);
    n.tick(10, 0);
    n.tick(10, 0);
    CHECK(nearf(n.vx(), 0.0f) , "FollowingCloud: within 16 px the velocity decays by 0.9 (starts at 0)");
    FollowingCloud n2(0, 0);
    n2.tick(100, 0);
    n2.tick(30, 0);  // from x=5, vx 5; distance 25 > 16 -> re-aimed
    CHECK(nearf(n2.vx(), (30 - 5.0f) * 0.05f), "FollowingCloud: re-aims every tick while far");
    CHECK(c.frame() == 50 && nearf(c.scale(), 1.0f / 16.0f), "FollowingCloud: frame 50 at first, grows from 1/16");
    for (int i = 0; i < 16; ++i) c.tick(100, 0);
    CHECK(c.frame() == 51 && nearf(c.scale(), 1.0f), "FollowingCloud: frame steps every 16 ticks, full size after 16");
    c.tick(0, 0, false);
    CHECK(c.gone(), "FollowingCloud: gone when its target is gone");
    float tx, ty;
    FollowingCloud::playerTarget(50, 40, true, tx, ty);
    CHECK(nearf(tx, 54.0f) && nearf(ty, 40.0f), "FollowingCloud: trails 4 px to the player's facing side");
    // SpinySpike: headings and burst patterns
    CHECK(nearf(SpinySpike(0, 0, 0, -1.5f).angle(), 0.0f) && nearf(SpinySpike(0, 0, 1.5f, 0).angle(), 90.0f) &&
          nearf(SpinySpike(0, 0, 0, 1.5f).angle(), 180.0f) && nearf(SpinySpike(0, 0, -1.5f, 0).angle(), 270.0f) &&
          nearf(SpinySpike(0, 0, 1, 1).angle(), 135.0f) && nearf(SpinySpike(0, 0, -1, -1).angle(), 315.0f), "SpinySpike: angle table (vf52)");
    Enemy sp(Enemy::Kind::Spiny, 160, 160);
    sp.activate();
    auto room = [](int, int ty) { return ty >= 11 ? TileCollision::Solid : TileCollision::None; };
    int bursts = 0, firstAt = -1, secondAt = -1, firstKind = 0, secondKind = 0;
    for (int t = 1; t <= 400; ++t) {
        sp.tick(room, 0.33f);
        if (const int b = sp.takeSpikeBurst()) {
            ++bursts;
            if (firstAt < 0) { firstAt = t; firstKind = b; } else if (secondAt < 0) { secondAt = t; secondKind = b; }
        }
    }
    CHECK(firstKind == 1 && secondKind == 2 && secondAt - firstAt == 160 && bursts == 2, "Spiny: a burst every 160 ticks, cardinal then diagonal");
    CHECK(firstAt >= 128 && firstAt <= 134, "Spiny: first burst 50 ticks after the countdown starts at age 80");
    const auto card = SpinySpike::burst(false);
    CHECK(nearf(card[0][0], 1.5f) && nearf(card[3][1], -1.5f), "SpinySpike: cardinal speed 1.5");
}

// --- B4 ghosts: 3033 Boo, 3044 Stretch, 3085 Eerie, 3034 Fish Bone (rules: docs/object_index.md, B4 ghosts) ---
static void ghosts() {
    bool s = false, h = false;

    // Boo: invulnerable to stomps [C], so a fall onto it still just hurts. Hides (no contact) when Mario faces it [I].
    BooEnemy boo(200, 208);
    boo.tick(100.0f, 208.0f, true);  // Mario faces right, Boo is right of him: Mario faces Boo, so it hides
    CHECK(boo.isHiding() && !boo.checkMario(boo.x(), 208.0f, 12, 16), "Boo: hides and does no harm while Mario faces it");
    BooEnemy chase(200, 208);
    chase.tick(100.0f, 208.0f, false);  // Mario faces left, away from Boo: Boo chases
    CHECK(!chase.isHiding() && chase.checkMario(chase.x(), 204.0f, 12, 16), "Boo: chases, a touch hurts");
    CHECK(chase.checkMario(chase.x(), 210.0f, 12, 16) && !chase.checkMario(chase.x() + 100.0f, 208.0f, 12, 16),
          "Boo: a fall onto it hurts (invulnerable to stomps); no contact far away");

    // Stretch (3044, E3, Stretch.c): hidden at the start, relocates at tick 60, pops up after tick 120, walks 0.75 a tick
    // (left at the start), a stomp is the base rule, a touch hurts only while it walks. Over a hole it becomes a Boo [C].
    StretchEnemy st(200, 208);
    auto floorAll = [](int, int ty) { return ty >= 13; };
    bool s0 = false, h0 = false;
    CHECK(st.phase() == StretchEnemy::Phase::Hidden && st.frame() == -1 && !st.emerged(), "Stretch: hidden in the floor at the start (frame -1)");
    CHECK(!st.checkMario(st.x(), 204.0f, 12, 16, false, s0, h0) && !h0, "Stretch: hidden, no contact");
    for (int i = 0; i < 60; ++i) st.tick(floorAll, 400.0f);
    CHECK(std::fabs(std::fmod(st.x(), 16.0f) - 8.0f) < 0.01f, "Stretch: at tick 60 it relocates to a tile centre on the floor [C]");
    for (int i = 0; i < 60; ++i) st.tick(floorAll, 400.0f);
    CHECK(st.phase() == StretchEnemy::Phase::Hidden, "Stretch: still hidden after tick 120 [C: pops up when timer > 120]");
    st.tick(floorAll, 400.0f);
    CHECK(st.phase() == StretchEnemy::Phase::PopUp && st.frame() == 176, "Stretch: pops up at tick 121, first pop-up frame 176 [C]");
    for (int i = 0; i < 33; ++i) st.tick(floorAll, 400.0f);
    CHECK(st.phase() == StretchEnemy::Phase::Walk && st.frame() == 172, "Stretch: walks after its 32-tick pop-up, frame 172 [C]");
    const float x0 = st.x();
    st.tick(floorAll, 400.0f);
    CHECK(nearf(st.x(), x0 - 0.75f), "Stretch: walks left at 0.75 a tick (DAT_007a671c, facing left at the start) [C]");
    CHECK(st.checkMario(st.x(), 204.0f, 12, 16, false, s0, h0) && h0 && !s0, "Stretch: touch hurts while it walks");
    CHECK(st.checkMario(st.x(), 196.0f, 12, 16, true, s0, h0) && s0 && !h0 && st.gone(), "Stretch: a falling stomp kills it (base rule)");
    StretchEnemy ledge(200, 208);
    auto noFloor = [](int, int) { return false; };
    for (int i = 0; i < 154; ++i) ledge.tick(noFloor, 400.0f);  // hidden, relocate finds no floor, pop-up, walk
    ledge.tick(noFloor, 400.0f);
    CHECK(ledge.spawnedBoo() && ledge.gone(), "Stretch: over a hole it turns into a Boo and dies [C: factory 0xbd9 = Boo]");

    // Eerie: touch hurts, glides horizontally [guess].
    EerieEnemy ee(100, 100);
    ee.tick();
    CHECK(ee.checkMario(ee.x(), ee.y(), 12, 16) && !ee.checkMario(ee.x() + 60.0f, ee.y(), 12, 16),
          "Eerie: touch hurts, no contact 60 px away");

    // Fish Bone: a stomp from above kills it; a side touch hurts.
    FishBone fb(200, 208);
    CHECK(fb.checkMario(210.0f, 212.0f, 12, 16, false, s, h) && h && !s && !fb.gone(), "Fish Bone: side touch hurts");
    CHECK(fb.checkMario(200.0f, 204.0f, 12, 16, true, s, h) && s && !h && fb.gone(), "Fish Bone: stomp from above kills it");
    CHECK(!fb.checkMario(200.0f, 204.0f, 12, 16, true, s, h), "Fish Bone: no contact once it is dead");

    // Fish Bone (E2): triggers within 64 px [C]; 72-tick wind-up, then a unit-speed charge toward Mario [C values].
    FishBone far(200, 208);
    far.tick(300.0f, 208.0f);
    CHECK(!far.charging(), "Fish Bone: Mario 100 px away does not trigger it (radius 64, confirmed)");
    {   // Demo 2.1: wanders at 0.25; Winged at 0.5, sees Mario from 128 px and charges at 2.0
        FishBone slow(200, 208), wing(200, 208, true);
        slow.tick(500.0f, 208.0f); wing.tick(500.0f, 208.0f);
        CHECK(nearf(slow.x(), 199.75f) && nearf(wing.x(), 199.5f), "Fish Bone: wanders at 0.25, Winged 0.5");
        wing.tick(300.0f, 208.0f);
        CHECK(wing.charging(), "Fish Bone: a Winged one sees Mario from 100 px");
    }
    FishBone near(200, 208);
    near.tick(260.0f, 208.0f);  // 60 px: triggers
    CHECK(near.charging() && !near.aimed(), "Fish Bone: Mario 60 px away starts the charge state");
    for (int i = 0; i < 71; ++i) near.tick(260.0f, 208.0f);
    CHECK(!near.aimed(), "Fish Bone: no aim before the 72-tick wind-up ends");
    near.tick(260.0f, 208.0f);
    CHECK(near.aimed(), "Fish Bone: aims at wind-up tick 72 (confirmed 0x48)");
    const float fx0 = near.x();
    near.tick(260.0f, 208.0f);
    CHECK(near.x() - fx0 > 0.9f && near.x() - fx0 <= 1.001f, "Fish Bone: charges at 1 px a tick toward Mario (unit vector)");
}

// --- E2 faithful: 3035 Monty Mole, 3041 Magikoopa, 3034 Fish Bone, 3036 Rocky Wrench (constants from the 2019 decomp) ---
static void e2Faithful() {
    // Monty Mole: stomp 100 points, walk 0.1, hop -1.0 / -3.0 [C]; squashed frame 128, walk 129/130 on a 16-tick cycle [C].
    CHECK(MontyMole::kStompPoints == 100 && nearf(MontyMole::kWalkSpeed, 0.1f), "E2 Monty Mole: stomp 100 points, walk 0.1 (confirmed)");
    CHECK(nearf(MontyMole::kHopUp, -1.0f) && nearf(MontyMole::kHopBig, -3.0f), "E2 Monty Mole: hops -1.0 and third hop -3.0 (confirmed)");
    MontyMole mm(200, 208);
    auto ground = [](int, int ty) { return ty >= 13; };
    mm.tick(ground, 400.0f, 100.0f);
    const int f0 = mm.frame();
    for (int i = 0; i < 8; ++i) mm.tick(ground, 400.0f, 100.0f);
    CHECK(f0 == 129 || f0 == 130, "E2 Monty Mole: walk frame 129/130");
    CHECK(mm.frame() != f0, "E2 Monty Mole: walk frame flips every 8 ticks (16-tick cycle, confirmed)");

    // B6 (Demo 2.1 FUN_0048e660 / FUN_0048e530): it runs after Mario, 0.02 a tick up to 2.0; only a Winged mole hops.
    {
        MontyMole chase(200, 208);
        float minY = 208.0f;
        for (int i = 0; i < 400; ++i) { chase.tick(ground, 4000.0f, 6000.0f); minY = std::min(minY, chase.y()); }
        CHECK(chase.facingRight() && chase.vx() > 1.99f && chase.vx() < 2.03f, "B6 Monty Mole: turns toward Mario and speeds up to 2.0 (Demo 2.1: adds 0.02 while under 2.0)");
        CHECK(nearf(minY, 208.0f) && !chase.airborne(), "B6 Monty Mole: a plain mole never hops (the hop is the Winged state 7)");
        CHECK(chase.frame() >= 129 && chase.frame() <= 130, "B6 Monty Mole: running frames stay 129/130");
        MontyMole wing(200, 208, true);
        std::vector<float> hops;
        bool wasAir = false;
        for (int i = 0; i < 400 && hops.size() < 3; ++i) {
            wing.tick(ground, 400.0f, 100.0f);
            if (wing.airborne() && !wasAir) hops.push_back(wing.vy() - MontyMole::kGravity);  // vy right after the hop
            wasAir = wing.airborne();
        }
        CHECK(hops.size() == 3 && nearf(hops[0], -1.0f) && nearf(hops[1], -1.0f) && nearf(hops[2], -3.0f),
              "B6 Monty Mole: Winged hops -1, -1, then -3 (Demo 2.1 state 7 enter)");
        bool s2 = false, h2 = false;
        for (int i = 0; i < 400 && wing.airborne(); ++i) wing.tick(ground, 400.0f, 100.0f);
        CHECK(wing.checkMario(wing.x(), wing.y() - 12.0f, 12, 16, true, s2, h2) && s2 && !wing.winged() && !wing.squashed(),
              "B6 Monty Mole: a stomp takes a Winged mole's wings off first (2019 vf45)");
    }

    // Magikoopa: cast counter 72, fire at 60, teleport at 1; teleport timer 50/60/70/120; blast 0.75; relocation 48 px min [C].
    CHECK(Magikoopa::kCastStart == 72 && Magikoopa::kFireAt == 60 && Magikoopa::kTeleportAt == 1,
          "E2 Magikoopa: counter 72 / fire 60 / teleport 1 (confirmed)");
    CHECK(Magikoopa::kTeleportEffect == 50 && Magikoopa::kRelocateAt == 60 && Magikoopa::kTeleportEffect2 == 70 &&
              Magikoopa::kTeleportEnd == 120,
          "E2 Magikoopa: teleport timer 50 / 60 / 70 / 120 (confirmed)");
    CHECK(nearf(Magikoopa::kBlastSpeed, 0.75f) && nearf(Magikoopa::kRelocateMin, 48.0f), "E2 Magikoopa: blast 0.75, relocate 48 px (confirmed)");
    Magikoopa mg(200, 208);
    mg.beginCast();
    for (int i = 0; i < 24; ++i) mg.tick(100.0f, 208.0f);
    CHECK(mg.frame() == 151 || mg.frame() == 150 || mg.frame() == 152, "E2 Magikoopa: idle frame stays in 150-152");

    // Rocky Wrench: throw cycle 200, release at 40 [C]; Wrench 1.0 / -2.0 [C]; popped frame 133 while the throw timer is 21+ [C].
    CHECK(RockyWrench::kThrowInterval == 200 && RockyWrench::kThrowRelease == 40, "E2 Rocky Wrench: throw cycle 200, release 40 (confirmed)");
    CHECK(nearf(RockyWrench::kWrenchSpeedX, 1.0f), "E2 Rocky Wrench: Wrench 1.0 (confirmed)");
    RockyWrench rw(300, 208);
    CHECK(rw.frame() == 131, "E2 Rocky Wrench: hidden frame 131 (confirmed)");
    for (int i = 0; i < 50; ++i) rw.tick(100.0f);  // up phase starts at tick 40; the throw timer is 60 - 10 = 50 >= 21
    CHECK(rw.frame() == 133 && rw.holdingWrench(), "E2 Rocky Wrench: up with the Wrench in hand, frame 133 (confirmed)");
    for (int i = 0; i < 30; ++i) rw.tick(100.0f);  // released at throw timer 20
    CHECK(rw.frame() == 131 && !rw.holdingWrench(), "E2 Rocky Wrench: after the release frame 131 (confirmed)");

    // Fish Bone: trigger 64, wind-up 72, turn every 500 [C]; swim frames 124/125, charge 126/127 [C].
    CHECK(nearf(FishBone::kTriggerRadius, 64.0f) && FishBone::kWindupTicks == 72 && FishBone::kTurnInterval == 500,
          "E2 Fish Bone: trigger 64, wind-up 72, turn every 500 (confirmed)");
    FishBone fb(200, 208);
    CHECK(fb.frame() == 124 || fb.frame() == 125, "E2 Fish Bone: swim frame 124/125 (confirmed)");
}

// --- B6 classic variants: 3060 Goombrat, 3074 Goombud, 3051 Aggressive Piranha, 3084 Jumping Piranha (rules: docs/object_index.md, B6) ---
static void variants() {
    bool s = false, h = false;
    // Solid ground at y = 208 from tile column 12 on: a walker at x 184 is one step from a ledge (front tile column 11).
    auto ground = [](int tx, int ty) { return ty >= 13 && tx >= 12; };
    auto noFloor = [](int, int) { return false; };

    // Recovered (demo 2.1 FUN_00564cb0): the Goombrat turn threshold is 2.0 (DAT_00c326e0). The walk speed is still a guess.
    CHECK(nearf(VariantEnemy::kTurnProbe, 2.0f), "Goombrat: knock-away hit threshold 2.0 (demo FUN_00564cb0 [C])");
    // Goombrat walks at 0.5 a tick and turns at a ledge (grounded, no ground in front of the feet). 0.5 is a guess for Goombrat.
    VariantEnemy gb(3060, 184, 208);
    gb.tick(ground, 208.0f);  // first tick lands it, no ledge turn yet (not grounded before this tick)
    CHECK(nearf(gb.x, 183.5f) && nearf(gb.y, 208.0f), "Goombrat: walks left at 0.5 a tick and lands on the ground");
    gb.tick(ground, 208.0f);  // front column 10 has no ground: turns and steps back right
    CHECK(nearf(gb.x, 184.0f), "Goombrat: turns at a ledge and walks back right");
    CHECK(gb.checkMario(gb.x + 10.0f, 208.0f, 12, 16, false, s, h) && h && !s && !gb.gone(), "Goombrat: side touch hurts");
    // b6-smb1fix: a stomp leaves it flat on the spot ("Stomped", Demo 2.1 FUN_00465660 [C]) for 30 ticks, then it goes (it used
    // to vanish at once).
    const float gbx = gb.x;
    CHECK(gb.checkMario(gb.x, 196.0f, 12, 16, true, s, h) && s && !h && gb.stomped() && !gb.gone(), "Goombrat: a stomp flattens it (bounce)");
    CHECK(!gb.checkMario(gb.x, 196.0f, 12, 16, true, s, h), "Goombrat: no contact while it lies flat");
    for (int i = 0; i < VariantEnemy::kStompedTicks - 1; ++i) gb.tick(ground, 208.0f);
    CHECK(gb.stomped() && !gb.gone() && nearf(gb.x, gbx), "Goombrat: lies flat and still for 30 ticks");
    gb.tick(ground, 208.0f);
    CHECK(gb.gone() && !gb.checkMario(gb.x, 196.0f, 12, 16, true, s, h), "Goombrat: then it goes; no contact once it is dead");

    // Goombud: the same walker rule and stomp.
    VariantEnemy gd(3074, 100, 208);
    gd.tick(noFloor, 208.0f);
    CHECK(gd.checkMario(gd.x, 196.0f, 12, 16, true, s, h) && s && !h && gd.stomped(), "Goombud: a stomp defeats it");
    // 409d8c2e (rows 56, 73; played side by side in Demo 2.1): a stomped Goombud does not die. Its Galoomba base lies stunned
    // for kGoombudStunTicks, then gets up and walks on (it used to vanish after 30 ticks).
    for (int i = 0; i < VariantEnemy::kStompedTicks; ++i) gd.tick(noFloor, 208.0f);
    CHECK(gd.stomped() && !gd.gone(), "Goombud: still lies stunned after the Goombrat's 30 stomped ticks");
    for (int i = VariantEnemy::kStompedTicks; i < VariantEnemy::kGoombudStunTicks; ++i) gd.tick(noFloor, 208.0f);
    CHECK(!gd.stomped() && !gd.gone() && gd.walking(), "Goombud: gets up and walks on after its stun");

    // Aggressive Piranha (3051): the plain plant's cycle at 1.0 a tick, out when Mario is more than 16 px away [C].
    VariantEnemy ap(3051, 300, 208);
    const auto runV = [&](VariantEnemy& v, int n, float marioX) { for (int i = 0; i < n; ++i) v.tick(noFloor, 400.0f, marioX); };
    CHECK(nearf(ap.drawY(), 208.0f) && nearf(ap.bodyTop(), 184.0f), "Aggressive Piranha: starts out, feet on the pipe mouth");
    CHECK(ap.checkMario(300.0f, 194.0f, 12, 16, false, s, h) && h && !s, "Aggressive Piranha: touch while out hurts");
    CHECK(ap.checkMario(300.0f, 194.0f, 12, 16, true, s, h) && h && !s && !ap.gone(), "Aggressive Piranha: a falling stomp hurts instead, never stomped");
    {
        VariantEnemy held = ap;
        held.setFeet(190.0f);
        CHECK(nearf(held.drawY(), 190.0f), "Aggressive Piranha: setFeet puts the drawn feet there (a catch on Yoshi's tongue)");
    }
    runV(ap, 60 + 24, 260.0f);
    CHECK(nearf(ap.rise(), 0.0f) && nearf(ap.drawY(), 232.0f) && nearf(ap.bodyTop(), 208.0f), "Aggressive Piranha: in from tick 60 at 1.0 a tick, the whole body below the mouth");
    CHECK(!ap.checkMario(300.0f, 198.0f, 12, 16, false, s, h) && !h, "Aggressive Piranha: hidden, no contact");
    runV(ap, 96, 260.0f);
    CHECK(nearf(ap.rise(), 0.0f), "Aggressive Piranha: waits 120 ticks from the start of its sink (FUN_0046b6d0 [C])");
    runV(ap, 24, 260.0f);
    CHECK(nearf(ap.rise(), 24.0f), "Aggressive Piranha: then fully out in 24 ticks");
    runV(ap, 96, 260.0f);
    CHECK(nearf(ap.rise(), 24.0f), "Aggressive Piranha: still out at tick 120 of its out phase (FUN_0046b5f0, 0x78 [C])");
    runV(ap, 24, 260.0f);
    CHECK(nearf(ap.rise(), 0.0f), "Aggressive Piranha: back in the pipe 24 ticks later");
    VariantEnemy close(3051, 300, 208);
    runV(close, 400, 290.0f);  // Mario 10 px away
    CHECK(nearf(close.rise(), 0.0f), "Aggressive Piranha: Mario within 16 px keeps it in the pipe");

    // Jumping Piranha: goes in like the plain plant, then shoots out at 7 px a tick, slows down over the mouth and falls back in.
    VariantEnemy jp(3084, 300, 208);
    runV(jp, 180, 1000.0f);
    CHECK(nearf(jp.rise(), 0.0f), "Jumping Piranha: in the pipe after 60 ticks out and 120 in");
    float peak = 0.0f;
    int back = 0;
    for (int i = 1; i <= 200 && back == 0; ++i) {
        runV(jp, 1, 1000.0f);
        peak = std::max(peak, jp.rise() - 24.0f);
        if (i > 10 && jp.rise() <= 24.0f) back = i;
        if (i == 20) CHECK(jp.checkMario(300.0f, jp.drawY() - 2.0f, 12, 16, true, s, h) && h && !s, "Jumping Piranha: a falling stomp hurts instead, never stomped");
    }
    std::printf("Jumping Piranha: %.0f px over the mouth, back after %d ticks\n", peak, back);
    CHECK(peak > 170.0f && peak < 195.0f && back > 0, "Jumping Piranha: leaps high over its pipe and falls back (FUN_004ad490 [C])");
    runV(jp, 49, 1000.0f);
    CHECK(nearf(jp.rise(), 0.0f), "Jumping Piranha: goes back into the pipe");
    {
        const auto roof = [](int, int ty) { return ty <= 6; };  // underside at y 112, 96 px over the mouth
        VariantEnemy low(3084, 300, 208);
        float top = 208.0f;
        for (int i = 0; i < 260; ++i) { low.tick(roof, 400.0f, 1000.0f); top = std::min(top, low.drawY() - 24.0f); }
        CHECK(nearf(top, 112.0f), "Jumping Piranha: a ceiling stops the leap");
    }
    {
        const auto floor13 = [](int, int ty) { return ty >= 13; };
        for (const int type : {3051, 3084}) {  // off a pipe: falls to the floor; the plain one stays out, the jumping one hops
            VariantEnemy v(type, 300, 120);
            v.inPipe = false;
            bool in = false, hop = false;
            for (int i = 0; i < 400; ++i) { v.tick(floor13, 400.0f, 260.0f); in = in || v.rise() < 24.0f; hop = hop || v.rise() > 60.0f; }
            CHECK(nearf(v.y, 208.0f) && !in && hop == (type == 3084), "Aggressive / Jumping Piranha off a pipe: on the floor, never in it");
        }
    }

    // E5 (demo 2.1 FUN_004acd20): the launch speed is DAT_00c32b38 = -7.0, written as the int literal 0xC0E00000 [C].
    // Decoding the literal must give the same value the constant holds.
    {
        const uint32_t launchBits = 0xC0E00000u;
        float launch = 0.0f;
        std::memcpy(&launch, &launchBits, sizeof launch);
        CHECK(nearf(launch, -7.0f) && nearf(VariantEnemy::kLeapLaunchDecomp, launch),
              "E5 Jumping Piranha: decomp launch speed -7.0 (literal 0xC0E00000, FUN_004acd20)");
    }
}

// --- 3068 Custom Enemy: every template key runs (rules: game/objects/CustomEnemy.h, docs/object_index.md B12) ---
// B1 change: OnStomp is an enum (0 None, 1 Hurt attacker, 2 Paralyzed, 3 Squashed, 4 Damaged, 5 Die w/ smoke, 6 Flip over), no longer a
// 0/1 "stompable" bool. The old expectations changed: OnStomp 0 used to make a stomp hurt; now None = the default squash [guess]
// and OnStomp 1 is the one that hurts Mario (the shipped lifts and spiky things use 1).
static void customEnemy() {
    using nlohmann::json;
    auto floorOnly = [](int, int ty) { return ty >= 13; };
    auto mk = [](const json& obj, const json* tpls = nullptr) { return CustomEnemy(100.0f, 208.0f, resolveCustomEnemy(obj, tpls)); };

    json tpls = json::array();
    tpls.push_back({{"ID", "Walker1"}, {"PixelArtID", "Imported,Imported_1"}, {"WalkSpeed", 1.4}, {"HitBoxWidth", 14}, {"OnStomp", 3}});

    // Resolving: object keys win over the template; a missing template falls back to a walker.
    json withTpl = {{"Type", 3068}, {"X", 100}, {"Y", 208}, {"TemplateID", "Walker1"}, {"PixelArtID", "Grrrol"}};
    CustomEnemySpec a = resolveCustomEnemy(withTpl, &tpls);
    CHECK(a.found && a.pictureId == "Grrrol" && a.pictureIds.size() == 1, "Custom Enemy: the object's PixelArtID wins over the template's");
    CHECK(nearf(a.walkSpeed, 1.4f) && nearf(a.halfWidth, 7.0f) && a.onStomp == StompAction::Squashed && a.templateId == "Walker1",
          "Custom Enemy: template WalkSpeed, HitBoxWidth 14 and OnStomp 3 are read");
    CustomEnemySpec b = resolveCustomEnemy({{"Type", 3068}, {"PixelArtID", "Imported,Imported_1"}, {"WalkSpeed", 0.8}, {"HitBoxWidth", 26}, {"HitBoxHeight", 30}}, nullptr);
    CHECK(b.found && b.pictureId == "Imported" && b.pictureIds.size() == 2 && nearf(b.walkSpeed, 0.8f) && nearf(b.halfWidth, 13.0f) && nearf(b.height, 30.0f),
          "Custom Enemy: inline keys (no template) give the picture list, WalkSpeed and box");
    CustomEnemySpec m = resolveCustomEnemy({{"Type", 3068}, {"TemplateID", "Nope"}}, &tpls);
    CHECK(!m.found && nearf(m.walkSpeed, 0.5f) && nearf(m.halfWidth, 8.0f) && nearf(m.height, 16.0f) && m.behavior == Behavior::Walk && m.hp == 100,
          "Custom Enemy: a missing template gives the placeholder walker (Goomba speed and box) [guess]");
    CHECK(!resolveCustomEnemy(json(5), nullptr).found, "Custom Enemy: a non-object entry does not crash and gives the placeholder");
    // Play skips a template-less one entirely (draw, move, contact, hits: LevelViewer drawBatch3 / updateCustomEnemies); one
    // with a template or inline keys plays (Beta 6, "Bowser's Snow Base": an invisible 3068 still walked and hurt Mario).
    CHECK(!mk({{"Type", 3068}}).inPlay() && !mk({{"Type", 3068}, {"TemplateID", "Nope"}}, &tpls).inPlay(),
          "Custom Enemy: no template and no picture is not in play (nothing to see or touch)");
    CHECK(mk(withTpl, &tpls).inPlay() && CustomEnemy(100.0f, 208.0f, b).inPlay(), "Custom Enemy: a template or inline keys put it in play");
    CHECK(nearf(m.jumpSpeed, 3.0f) && m.pixelArtDelay == 16 && nearf(m.gravity, 0.15f) && m.canHurtPlayer, "Custom Enemy: defaults JumpSpeed 3.0, PixelArtDelay 16 (Demo 2.1), gravity 0.15, hurts");
    {  // a one-way top (semi-solid row, MINECRAFT's cloud blocks) holds a custom enemy that comes down onto it; a solid floor stays
        CustomEnemy onCloud(100, 180, b);
        auto noSolid = [](int, int ty) { return ty >= 20; };
        onCloud.setPlatformTest([](int, int ty) { return ty == 13; });
        for (int i = 0; i < 120; ++i) onCloud.tick(noSolid, 1000.0f);
        CHECK(nearf(onCloud.y(), 208.0f) && onCloud.grounded(), "Custom Enemy: lands on a one-way top (y 208) instead of falling through");
        CustomEnemy below(100, 230, b);  // starts under the top: passes it (one-way) and lands on the solid floor
        below.setPlatformTest([](int, int ty) { return ty == 13; });
        for (int i = 0; i < 200; ++i) below.tick(noSolid, 1000.0f);
        CHECK(nearf(below.y(), 320.0f), "Custom Enemy: a one-way top does not catch it from below");
        // Jumping up through it: a hopper on the floor (y 320) under a one-way top (row 18, y 288) rises past the top
        // (peak about 83 px with JumpSpeed 5, gravity 0.15) and lands on it coming down.
        CustomEnemySpec hop = resolveCustomEnemy({{"Type", 3068}, {"Behavior", 1}, {"JumpStyle", 1}, {"JumpSpeed", 5.0}}, nullptr);
        CustomEnemy hopper(100, 320, hop);
        hopper.setPlatformTest([](int, int ty) { return ty == 18; });
        float minY = 1.0e9f;
        for (int i = 0; i < 85; ++i) {
            hopper.tick(noSolid, 1000.0f);
            minY = std::min(minY, hopper.y());
        }
        CHECK(minY < 260.0f && nearf(hopper.y(), 288.0f) && hopper.grounded(),
              "Custom Enemy: jumps up through a one-way top (not caught from below) and lands on it");
    }

    // Every key of the C1 list, from a template alone.
    json full = {{"ID", "Full"}, {"BehaviorPreset", 4}, {"Behavior", 3}, {"HitBoxWidth", 20}, {"HitBoxHeight", 24}, {"AIUpdateFrequency", 7},
                 {"CanPlayerStandOn", true}, {"CanHurtPlayer", false}, {"ShowHPBar", true}, {"AbleToFlip", true}, {"Winged", true}, {"WingPosition", 2},
                 {"PixelArtID", "S1,S2"}, {"PixelArtID-Walk", "W1,W2,W3"}, {"PixelArtID-Jump", "J1"}, {"PixelArtID-Throw", "T1,T2"}, {"PixelArtDelay", 5},
                 {"RollingStyle", 4}, {"RollingSpeed", 3.4}, {"WalkSpeed", 0.9}, {"WalkStyle", 2}, {"JumpStyle", 5}, {"JumpSpeed", 5.0}, {"FlyStyle", 7},
                 {"FlyAngle", -90.0}, {"FlySpeed", 6.0}, {"FlyDistance", 250}, {"FlyWaveFrequency", 1.5}, {"FlyWaveAmount", 10}, {"SwimStyle", 3},
                 {"Weapon", 6}, {"WeaponInterval", 2}, {"WeaponChance", 15}, {"CanBeEaten", false}, {"CanInteractWithEnemies", true}, {"OnStomp", 4},
                 {"OnHitSpinJump", 6}, {"OnHitFireBall", 3}, {"OnHitIceBall", 2}, {"OnHitBoomerang", 1}, {"OnHitShell", 2}, {"OnHitObject", 3}, {"OnDie", 2},
                 {"TransformCondition", 4}, {"TransformConditionValue", 50}, {"TransformDelay", 9}, {"TransformID", "Next"}, {"TransformKeepPowerUp", true},
                 {"HP", 300}, {"PowerUp", 2}, {"MVR_Gravity", 0.3}, {"MVR_SoundStomp", "A"}, {"MVR_SoundHit", "B"}, {"MVR_SoundDie", "C"},
                 {"MVR_SoundJump", "D"}, {"MVR_SoundShoot", "E"}};
    CustomEnemySpec f = resolveCustomTemplate(full);
    CHECK(f.found && f.behaviorPreset == 4 && f.behavior == Behavior::Fly && nearf(f.halfWidth, 10.0f) && nearf(f.height, 24.0f) && f.aiUpdateFrequency == 7 &&
              f.canPlayerStandOn && !f.canHurtPlayer && f.showHPBar && f.ableToFlip && f.winged && f.wingPosition == 2,
          "Custom Enemy: template keys Base / Appearance (BehaviorPreset .. WingPosition) are all read");
    CHECK(f.pictureIds.size() == 2 && f.walkIds.size() == 3 && f.jumpIds.size() == 1 && f.throwIds.size() == 2 && f.pictureId == "W1" && f.pixelArtDelay == 5,
          "Custom Enemy: the PixelArtID / -Walk / -Jump / -Throw lists keep every frame, PixelArtDelay 5");
    CHECK(f.rollingStyle == RollingStyle::Always && nearf(f.rollingSpeed, 3.4f) && nearf(f.walkSpeed, 0.9f) && f.walkStyle == WalkStyle::Chase &&
              f.jumpStyle == JumpStyle::BowserJr && nearf(f.jumpSpeed, 5.0f) && f.flyStyle == FlyStyle::Patrol && nearf(f.flyAngle, -90.0f) && nearf(f.flySpeed, 6.0f) &&
              nearf(f.flyDistance, 250.0f) && nearf(f.flyWaveFrequency, 1.5f) && nearf(f.flyWaveAmount, 10.0f) && f.swimStyle == 3,
          "Custom Enemy: Rolling / Walk / Jump / Fly / Swim keys are read");
    CHECK(f.weapon == Weapon::FlyingFireBall && f.weaponInterval == 2 && f.weaponChance == 15 && !f.canBeEaten && f.canInteractWithEnemies &&
              f.onStomp == StompAction::Damaged && f.onHitSpinJump == StompAction::FlipOver && f.onHitFireBall == HitAction::Immune && f.onHitIceBall == IceAction::Immune &&
              f.onHitBoomerang == HitAction::Pushed && f.onHitShell == HitAction::Paralyzed && f.onHitObject == HitAction::Immune && f.onDie == DieAction::Bobomb,
          "Custom Enemy: Weapon / Interaction / OnHit* / OnDie keys are read");
    CHECK(f.transformCondition == TransformCondition::Farther && nearf(static_cast<float>(f.transformConditionValue), 50.0f) && f.transformDelay == 9 &&
              f.transformId == "Next" && f.transformKeepPowerUp && f.hp == 300 && f.powerUp == 2,
          "Custom Enemy: Transform* keys, HP and PowerUp are read");
    CHECK(nearf(f.gravity, 0.3f) && f.soundStomp == "A" && f.soundHit == "B" && f.soundDie == "C" && f.soundJump == "D" && f.soundShoot == "E",
          "Custom Enemy: ours: MVR_Gravity and the five MVR_Sound keys are read");
    // The object's key beats the template's; the template fills the rest.
    json oneTpl = json::array({full});
    CustomEnemySpec ov = resolveCustomEnemy({{"Type", 3068}, {"TemplateID", "Full"}, {"HP", 100}, {"WalkSpeed", 2.0}}, &oneTpl);
    CHECK(ov.hp == 100 && nearf(ov.walkSpeed, 2.0f) && ov.flyStyle == FlyStyle::Patrol && ov.hp != f.hp, "Custom Enemy: object key first, then the TemplateID template");
    CHECK(resolveCustomEnemy({{"Behavior", "Fly"}, {"FlyStyle", "wave"}}, nullptr).flyStyle == FlyStyle::Wave, "Custom Enemy: an option can also be its text");
    CHECK(kFlyStyleNames.size() == 9 && kOnStompNames.size() == 7 && kWeaponNames.size() == 7, "Custom Enemy: the option label lists exist for the editor");

    // Walking: 0.5 a tick by default, turns at a wall; Stupid walks off ledges.
    CustomEnemy w = mk({{"Type", 3068}});
    for (int i = 0; i < 10; ++i) w.tick(floorOnly, 208.0f);
    CHECK(nearf(w.x(), 95.0f), "Custom Enemy: placeholder walks left at 0.5 a tick");
    CustomEnemy fast(100.0f, 208.0f, a);
    for (int i = 0; i < 10; ++i) fast.tick(floorOnly, 208.0f);
    CHECK(nearf(fast.x(), 86.0f), "Custom Enemy: the template's WalkSpeed 1.4 is used");
    auto wall = [](int tx, int ty) { return ty >= 13 || (ty == 12 && tx <= 5); };
    CustomEnemy wl = mk({{"Type", 3068}});
    wl.tick(wall, 208.0f);
    wl.tick(wall, 208.0f);
    CHECK(wl.x() > 100.0f, "Custom Enemy: turns at a wall and walks right");
    auto ledge = [](int tx, int ty) { return ty >= 13 && tx >= 12; };  // no ground under x = 100 at all
    CustomEnemy ld = mk({{"Type", 3068}});
    for (int i = 0; i < 10; ++i) ld.tick(ledge, 400.0f);
    CHECK(ld.x() < 100.0f, "Custom Enemy: WalkStyle Stupid walks off a ledge");
    // No fall: ground under tx <= 5 only (x < 96); starts at x = 60 walking right, must turn at the edge and stay on the ground.
    auto island = [](int tx, int ty) { return ty >= 13 && tx <= 5; };
    CustomEnemy nf(60.0f, 208.0f, resolveCustomEnemy({{"Type", 3068}, {"WalkStyle", 1}, {"WalkSpeed", 1.0}}, nullptr));
    nf.setFaceLeft(false);
    nf.tick(island, 400.0f);
    float maxX = 0;
    bool fell = false;
    for (int i = 0; i < 200; ++i) {
        nf.tick(island, 400.0f);
        maxX = std::max(maxX, nf.x());
        if (nf.y() > 209.0f) fell = true;
    }
    CHECK(!fell && maxX < 100.0f && nf.x() < maxX - 1.0f, "Custom Enemy: WalkStyle No fall turns at the ledge instead of falling");
    CustomEnemy chase(100.0f, 208.0f, resolveCustomEnemy({{"Type", 3068}, {"WalkStyle", 2}, {"WalkSpeed", 1.0}, {"AIUpdateFrequency", 2}}, nullptr));
    for (int i = 0; i < 20; ++i) chase.tick(floorOnly, 208.0f, 200.0f, 208.0f);
    CHECK(chase.x() > 110.0f, "Custom Enemy: WalkStyle Chase walks toward Mario");

    // Jumping: JumpStyle hops at JumpSpeed (default 3.0).
    CustomEnemy jp = mk({{"Type", 3068}, {"Behavior", 1}, {"JumpStyle", 1}, {"WalkSpeed", 0}});
    float peak = 208.0f;
    bool jumpSound = false;
    for (int i = 0; i < 200; ++i) {
        jp.tick(floorOnly, 208.0f);
        peak = std::min(peak, jp.y());
        jumpSound = jumpSound || !jp.takeEvents().sounds.empty();
    }
    CHECK(peak < 190.0f && peak > 170.0f, "Custom Enemy: a Goomba-style hop rises about 30 px (JumpSpeed 3.0, gravity 0.15)");
    CHECK(jumpSound, "Custom Enemy: a jump asks for a sound");

    // Flying as Demo 2.1 does it [C] (FUN_004b1790 / FUN_004b2e90): FlyAngle 0 = left, 90 = up, 180 = right, 270 = down.
    auto flyer = [&](json k) { k["Type"] = 3068; k["Behavior"] = 3; return CustomEnemy(100.0f, 100.0f, resolveCustomEnemy(k, nullptr)); };
    CustomEnemy fl = flyer({{"FlyStyle", 1}, {"FlyDistance", 20}});
    for (int i = 0; i < 40; ++i) fl.tick(floorOnly, 400.0f);
    CHECK(nearf(fl.x(), 40.0f) && nearf(fl.y(), 100.0f) && fl.faceLeft(), "Custom Enemy: Straight without an angle flies left at 1.5 and never turns back");
    CustomEnemy up = flyer({{"FlyStyle", 1}, {"FlyAngle", 90}, {"FlySpeed", 2.0}});
    for (int i = 0; i < 10; ++i) up.tick(floorOnly, 400.0f);
    CHECK(nearf(up.y(), 80.0f, 0.05f) && nearf(up.x(), 100.0f, 0.05f), "Custom Enemy: FlyAngle 90 flies up");
    CustomEnemy wv = flyer({{"FlyStyle", 2}, {"FlySpeed", 1.0}, {"FlyAngle", 270}, {"FlyWaveAmount", 60}, {"FlyWaveFrequency", 20}});
    float lo = 1e9f, hi = -1e9f, down = 1e9f;
    for (int i = 0; i < 252; ++i) {  // two swings of 2 * pi * 20 ticks
        const float y0 = wv.y();
        wv.tick([](int, int) { return false; }, 1000.0f);
        lo = std::min(lo, wv.x());
        hi = std::max(hi, wv.x());
        down = std::min(down, wv.y() - y0);
    }
    CHECK(hi - lo > 25.0f && hi - lo < 45.0f && nearf(wv.x(), 100.0f, 1.0f) && down > 0.45f, "Custom Enemy: Wave swings its direction by FlyWaveAmount degrees (270 = a falling leaf)");
    CustomEnemy pt = flyer({{"FlyStyle", 7}, {"FlyAngle", 180}});
    float far = 0.0f;
    int turned = 0;
    for (int i = 0; i < 400; ++i) {
        const float x0 = pt.x();
        pt.tick(floorOnly, 400.0f);
        far = std::max(far, pt.x());
        if (pt.x() < x0) turned = turned ? turned : i;
    }
    CHECK(far > 202.0f && far < 205.0f && turned > 80, "Custom Enemy: Patrol slows down and turns 104 px out without a FlyDistance");
    // The Wonder library's enemies (pictures "W_...") keep the flight they were made with: 180 = left, a wave of px.
    CustomEnemy wo = flyer({{"FlyStyle", 1}, {"FlyAngle", 180}, {"FlySpeed", 1.0}, {"PixelArtID", "W_Condrop_0"}});
    for (int i = 0; i < 20; ++i) wo.tick(floorOnly, 400.0f);
    CHECK(nearf(wo.x(), 80.0f), "Custom Enemy: ours: a Wonder library flyer still goes left at 180");
    CustomEnemy cs(100.0f, 100.0f, resolveCustomEnemy({{"Type", 3068}, {"Behavior", 3}, {"FlyStyle", 3}, {"FlySpeed", 0.75}, {"AIUpdateFrequency", 3}}, nullptr));
    for (int i = 0; i < 200; ++i) cs.tick(floorOnly, 400.0f, 300.0f, 100.0f);
    CHECK(cs.x() > 140.0f && cs.vx() <= 0.76f, "Custom Enemy: Chase (Smooth)(Horz) flier speeds up toward Mario, capped at FlySpeed");

    // Rolling.
    CustomEnemy rl = mk({{"Type", 3068}, {"RollingStyle", 4}, {"RollingSpeed", 3.0}});
    for (int i = 0; i < 8; ++i) rl.tick(floorOnly, 208.0f);
    CHECK(rl.x() < 90.0f && std::fabs(rl.rotation()) > 1.0f, "Custom Enemy: rolling moves at RollingSpeed and the picture rotates");

    // Contact: a side touch hurts; stomp reactions by OnStomp.
    CustomEnemy side = mk({{"Type", 3068}});
    CustomEnemyContact c = side.checkMario(110.0f, 208.0f, 12, 16, 0.0f, 208.0f);
    CHECK(c.touched && c.hurt && !c.stomp && side.alive(), "Custom Enemy: side touch hurts");
    CustomEnemy sq = mk({{"Type", 3068}, {"OnStomp", 3}});
    c = sq.checkMario(100.0f, 196.0f, 12, 16, 2.0f, 190.0f);
    CHECK(c.stomp && !c.hurt && sq.mode() == CustomEnemy::Mode::Squashed, "Custom Enemy: OnStomp 3 Squashed: a falling stomp bounces and flattens it");
    for (int i = 0; i < 40; ++i) sq.tick(floorOnly, 208.0f);
    CHECK(sq.gone(), "Custom Enemy: a squashed one is removed after a moment");
    CustomEnemy none = mk({{"Type", 3068}});
    c = none.checkMario(100.0f, 196.0f, 12, 16, 2.0f, 190.0f);
    CHECK(c.stomp && !c.hurt && none.mode() == CustomEnemy::Mode::Squashed, "Custom Enemy: OnStomp missing / 0 None = the default squash [guess]");
    CustomEnemy hurtSt = mk({{"Type", 3068}, {"OnStomp", 1}});
    c = hurtSt.checkMario(100.0f, 196.0f, 12, 16, 2.0f, 190.0f);
    CHECK(c.hurt && !c.stomp && hurtSt.alive(), "Custom Enemy: OnStomp 1 (Hurt attacker): a stomp hurts Mario, the enemy lives");
    CustomEnemy noHurt = mk({{"Type", 3068}, {"OnStomp", 1}, {"CanHurtPlayer", false}});
    c = noHurt.checkMario(100.0f, 196.0f, 12, 16, 2.0f, 190.0f);
    CHECK(!c.hurt && !c.stomp, "Custom Enemy: CanHurtPlayer false never hurts");
    CustomEnemy par = mk({{"Type", 3068}, {"OnStomp", 2}});
    c = par.checkMario(100.0f, 196.0f, 12, 16, 2.0f, 190.0f);
    bool still = true;
    const float px0 = par.x();
    for (int i = 0; i < 10; ++i) {
        par.tick(floorOnly, 208.0f);
        still = still && nearf(par.x(), px0);
    }
    CHECK(c.stomp && par.paralyzed() && still, "Custom Enemy: OnStomp 2 Paralyzed stops it for a while");
    CustomEnemy dm = mk({{"Type", 3068}, {"OnStomp", 4}, {"HP", 200}});
    c = dm.checkMario(100.0f, 196.0f, 12, 16, 2.0f, 190.0f);
    CHECK(c.stomp && dm.alive() && dm.hp() == 100, "Custom Enemy: OnStomp 4 Damaged takes a hit of HP, not all of it");
    CustomEnemy sm = mk({{"Type", 3068}, {"OnStomp", 5}});
    sm.checkMario(100.0f, 196.0f, 12, 16, 2.0f, 190.0f);
    CHECK(sm.gone() && sm.takeEvents().smoke, "Custom Enemy: OnStomp 5 dies with smoke");
    CustomEnemy fo = mk({{"Type", 3068}, {"OnStomp", 6}});
    fo.checkMario(100.0f, 196.0f, 12, 16, 2.0f, 190.0f);
    CHECK(fo.mode() == CustomEnemy::Mode::Knocked && fo.flipY(), "Custom Enemy: OnStomp 6 flips it over and it falls away");

    // Standing on it: a solid top that carries Mario with it.
    CustomEnemy lift(100.0f, 100.0f, resolveCustomEnemy({{"Type", 3068}, {"Behavior", 3}, {"FlyStyle", 1}, {"FlyAngle", 90}, {"FlySpeed", 1.0}, {"CanPlayerStandOn", true},
                                                            {"CanHurtPlayer", false}, {"OnStomp", 1}, {"HitBoxWidth", 32}, {"HitBoxHeight", 8}}, nullptr));
    float marioY = 92.0f;
    int rode = 0;
    for (int i = 0; i < 30; ++i) {
        const float prev = marioY;
        lift.tick(floorOnly, 400.0f);
        const CustomEnemyContact lc = lift.checkMario(100.0f, marioY, 12, 16, 0.0f, prev);
        if (lc.standOn) {
            marioY = lc.standY;
            ++rode;
        }
    }
    CHECK(rode == 30 && nearf(marioY, lift.y() - 8.0f, 0.05f) && lift.y() < 80.0f, "Custom Enemy: CanPlayerStandOn gives a solid top Mario rides up with it (and OnStomp 1 does not hurt him)");
    CustomEnemy plat(100.0f, 100.0f, resolveCustomEnemy({{"Type", 3068}, {"CanPlayerStandOn", true}, {"CanHurtPlayer", false}, {"Behavior", 0}}, nullptr));
    CHECK(!plat.checkMario(108.0f, 100.0f, 12, 16, 0.0f, 100.0f).hurt, "Custom Enemy: a harmless platform does not hurt from the side");

    // Hits: HP, Immune, Pushed, Paralyzed, ice.
    CustomEnemy hp3 = mk({{"Type", 3068}, {"HP", 300}});
    CHECK(hp3.hit(HitKind::FireBall, 90.0f) == HitResult::Damaged && hp3.hp() == 200, "Custom Enemy: a fireball Damaged: HP 300 -> 200");
    CHECK(hp3.hit(HitKind::FireBall, 90.0f) == HitResult::Immune, "Custom Enemy: no second hit while it blinks");
    for (int i = 0; i < 30; ++i) hp3.tick(floorOnly, 208.0f);
    hp3.hit(HitKind::FireBall, 90.0f);
    for (int i = 0; i < 30; ++i) hp3.tick(floorOnly, 208.0f);
    CHECK(hp3.hit(HitKind::Boomerang, 90.0f) == HitResult::Killed && hp3.mode() == CustomEnemy::Mode::Knocked, "Custom Enemy: the third hit kills it (HP 100 per hit)");
    CustomEnemy one = mk({{"Type", 3068}});
    CHECK(one.hit(HitKind::Shell, 90.0f) == HitResult::Killed, "Custom Enemy: default HP dies in one hit");
    CustomEnemy imm = mk({{"Type", 3068}, {"OnHitFireBall", 3}});
    CHECK(imm.hit(HitKind::FireBall, 90.0f) == HitResult::Immune && imm.alive() && imm.hp() == 100, "Custom Enemy: OnHitFireBall Immune ignores it");
    CustomEnemy push = mk({{"Type", 3068}, {"OnHitObject", 1}, {"WalkSpeed", 0}});
    CHECK(push.hit(HitKind::Object, 50.0f) == HitResult::Pushed, "Custom Enemy: OnHitObject Pushed");
    for (int i = 0; i < 20; ++i) push.tick(floorOnly, 208.0f);
    CHECK(push.x() > 120.0f && push.alive(), "Custom Enemy: a pushed enemy slides away from the hit");
    CustomEnemy ice = mk({{"Type", 3068}});
    CHECK(ice.hit(HitKind::IceBall, 90.0f) == HitResult::Frozen && ice.frozen(), "Custom Enemy: OnHitIceBall Frozen freezes it");
    for (int i = 0; i < 5; ++i) ice.tick(floorOnly, 208.0f);
    CHECK(nearf(ice.x(), 100.0f), "Custom Enemy: a frozen one does not move");
    CHECK(ice.checkMario(100.0f, 192.0f, 12, 16, 0.0f, 192.0f).standOn, "Custom Enemy: a frozen one is a solid top");
    CustomEnemy evap = mk({{"Type", 3068}, {"OnHitIceBall", 1}});
    CHECK(evap.hit(HitKind::IceBall, 90.0f) == HitResult::Evaporated && !evap.frozen(), "Custom Enemy: OnHitIceBall Evaporate does nothing to it");
    CustomEnemy bob = mk({{"Type", 3068}, {"OnDie", 2}});
    bob.hit(HitKind::Object, 90.0f);
    CHECK(bob.gone() && bob.takeEvents().explode, "Custom Enemy: OnDie Bobomb asks for an explosion");
    CustomEnemy snd = mk({{"Type", 3068}, {"MVR_SoundDie", "Zap"}});
    snd.hit(HitKind::Object, 90.0f);
    const CustomEnemyEvents dev = snd.takeEvents();
    CHECK(!dev.sounds.empty() && dev.sounds.back() == "Zap", "Custom Enemy: MVR_SoundDie replaces the default die sound");
    CustomEnemy spin = mk({{"Type", 3068}, {"OnStomp", 3}, {"OnHitSpinJump", 1}});
    CHECK(spin.hit(HitKind::SpinJump, 100.0f) == HitResult::HurtAttacker && spin.alive(), "Custom Enemy: OnHitSpinJump is its own reaction");

    // Weapon: fires after its interval (2 s = 120 ticks), toward Mario, from the hand.
    CustomEnemy gun = mk({{"Type", 3068}, {"Behavior", 0}, {"Weapon", 2}, {"WeaponInterval", 2}, {"WeaponChance", 100}, {"PixelArtID-Throw", "T1"}});
    int fires = 0, firstTick = -1;
    for (int i = 1; i <= 130; ++i) {
        gun.tick(floorOnly, 208.0f, 40.0f, 208.0f);
        const CustomEnemyEvents e = gun.takeEvents();
        if (!e.fires.empty()) {
            ++fires;
            if (firstTick < 0) firstTick = i;
            CHECK(e.fires[0].weapon == Weapon::FireBall && e.fires[0].dir == -1 && e.fires[0].x < 100.0f, "Custom Enemy: the shot is a fireball from the hand, toward Mario");
            CHECK(!e.sounds.empty() && e.sounds[0] == "FireBall", "Custom Enemy: the shot makes the weapon's sound");
        }
    }
    CHECK(fires == 1 && firstTick == 120, "Custom Enemy: the weapon fires after its interval (WeaponInterval 2 = 120 ticks)");
    CHECK(gun.currentPictureId() == "T1", "Custom Enemy: the throw pictures show right after a shot");
    CustomEnemy never = mk({{"Type", 3068}, {"Behavior", 0}, {"Weapon", 1}, {"WeaponInterval", 1}, {"WeaponChance", 0}});
    int shots = 0;
    for (int i = 0; i < 300; ++i) {
        never.tick(floorOnly, 208.0f);
        shots += static_cast<int>(never.takeEvents().fires.size());
    }
    CHECK(shots == 0, "Custom Enemy: WeaponChance 0 never fires");

    // Transform: after N frames it becomes the template with that ID, in place.
    json tt = json::array();
    tt.push_back({{"ID", "G_Lift_Go"}, {"Behavior", 3}, {"FlyStyle", 1}, {"FlyAngle", 90}, {"FlySpeed", 1.0}, {"PixelArtID", "Go"}});
    json stand = {{"Type", 3068}, {"PixelArtID", "Stand"}, {"Behavior", 0}, {"TransformCondition", 2}, {"TransformConditionValue", 10}, {"TransformID", "G_Lift_Go"}, {"HP", 100}};
    auto shared = std::make_shared<const json>(tt);
    CustomEnemy tr(100.0f, 100.0f, resolveCustomEnemy(stand, shared.get()), shared);
    for (int i = 0; i < 9; ++i) tr.tick(floorOnly, 400.0f);
    CHECK(tr.spec().behavior == Behavior::Static, "Custom Enemy: before the frame count it is still the first template");
    tr.tick(floorOnly, 400.0f);
    CHECK(tr.spec().behavior == Behavior::Fly && tr.spec().pictureId == "Go" && tr.takeEvents().transformed, "Custom Enemy: TransformCondition After certain frame switches to the TransformID template");
    for (int i = 0; i < 10; ++i) tr.tick(floorOnly, 400.0f);
    CHECK(nearf(tr.x(), 100.0f) && tr.y() < 95.0f, "Custom Enemy: the transformed enemy keeps its position and then flies up");
    // Nearer than N px (the box gap), with a delay.
    json nearT = {{"Type", 3068}, {"Behavior", 0}, {"TransformCondition", 3}, {"TransformConditionValue", 20}, {"TransformDelay", 3}, {"TransformID", "G_Lift_Go"}};
    CustomEnemy nr(100.0f, 208.0f, resolveCustomEnemy(nearT, shared.get()), shared);
    for (int i = 0; i < 10; ++i) nr.tick(floorOnly, 208.0f, 200.0f, 208.0f);
    CHECK(nr.spec().behavior == Behavior::Static, "Custom Enemy: Mario far away: no transform");
    for (int i = 0; i < 2; ++i) nr.tick(floorOnly, 208.0f, 120.0f, 208.0f);
    CHECK(nr.spec().behavior == Behavior::Static, "Custom Enemy: TransformDelay holds the transform back");
    for (int i = 0; i < 3; ++i) nr.tick(floorOnly, 208.0f, 120.0f, 208.0f);
    CHECK(nr.spec().behavior == Behavior::Fly, "Custom Enemy: Mario nearer than N px, held for the delay: it transforms");
    // After certain HP.
    json hpT = {{"Type", 3068}, {"HP", 200}, {"Behavior", 0}, {"TransformCondition", 1}, {"TransformConditionValue", 100}, {"TransformID", "G_Lift_Go"}};
    CustomEnemy th(100.0f, 208.0f, resolveCustomEnemy(hpT, shared.get()), shared);
    th.hit(HitKind::FireBall, 0.0f);
    th.tick(floorOnly, 208.0f);
    CHECK(th.spec().behavior == Behavior::Fly, "Custom Enemy: TransformCondition After certain HP switches when HP is down to the value");

    // Picture frames: base / walk / jump / throw lists, one picture every PixelArtDelay ticks.
    CustomEnemy pic(100.0f, 208.0f, resolveCustomEnemy({{"Type", 3068}, {"PixelArtID-Walk", "W1,W2"}, {"PixelArtID", "S1"}, {"PixelArtDelay", 4}}, nullptr));
    pic.tick(floorOnly, 208.0f);
    const std::string p1 = pic.currentPictureId();
    for (int i = 0; i < 4; ++i) pic.tick(floorOnly, 208.0f);
    const std::string p2 = pic.currentPictureId();
    CHECK((p1 == "W1" || p1 == "W2") && p2 != p1 && (p2 == "W1" || p2 == "W2"), "Custom Enemy: the walk list animates, one picture every PixelArtDelay ticks");
    CustomEnemy still2(100.0f, 208.0f, resolveCustomEnemy({{"Type", 3068}, {"Behavior", 0}, {"PixelArtID-Walk", "W1,W2"}, {"PixelArtID", "S1"}}, nullptr));
    still2.tick(floorOnly, 208.0f);
    CHECK(still2.currentPictureId() == "S1", "Custom Enemy: a standing one shows the base list");
    CustomEnemy flip(100.0f, 208.0f, resolveCustomEnemy({{"Type", 3068}, {"AbleToFlip", true}}, nullptr));
    CHECK(flip.flipX(), "Custom Enemy: AbleToFlip mirrors the right-facing art while it heads left (2.1 +0xf0 = vx < 0)");
    flip.setFaceLeft(false);
    CHECK(!flip.flipX(), "Custom Enemy: heading right, the picture is drawn as it is");
    CustomEnemy flipDefault(100.0f, 208.0f, resolveCustomEnemy({{"Type", 3068}}, nullptr));
    CHECK(flipDefault.spec().ableToFlip && flipDefault.flipX(), "Custom Enemy: AbleToFlip absent = true (2.1 memory dump)");
    CustomEnemy noFlip(100.0f, 208.0f, resolveCustomEnemy({{"Type", 3068}, {"AbleToFlip", false}}, nullptr));
    CHECK(!noFlip.flipX(), "Custom Enemy: AbleToFlip false never mirrors");
    CustomEnemy grav(100.0f, 100.0f, resolveCustomEnemy({{"Type", 3068}, {"Behavior", 1}, {"MVR_Gravity", 0.6}}, nullptr));
    CustomEnemy grav0(100.0f, 100.0f, resolveCustomEnemy({{"Type", 3068}, {"Behavior", 1}}, nullptr));
    for (int i = 0; i < 10; ++i) {
        grav.tick(floorOnly, 400.0f);
        grav0.tick(floorOnly, 400.0f);
    }
    CHECK(grav.y() > grav0.y() + 5.0f, "Custom Enemy: ours: MVR_Gravity changes how fast it falls");

    // Ours: MVR_RunAway heads away from Mario, but what it throws (MVR_Shot: another template) still goes his way.
    const json coward = {{"Type", 3068}, {"Behavior", 2}, {"WalkStyle", 2}, {"WalkSpeed", 1.0}, {"AIUpdateFrequency", 1}, {"MVR_RunAway", true}, {"MVR_Shot", "Seed"}, {"WeaponInterval", 1}, {"WeaponChance", 100}};
    CustomEnemy run = mk(coward);
    int thrown = 0;
    for (int i = 0; i < 100; ++i) {
        run.tick(floorOnly, 208.0f, 60.0f, 208.0f);
        for (const FireRequest& f : run.takeEvents().fires) {
            ++thrown;
            CHECK(f.templateId == "Seed" && f.dir == -1, "Custom Enemy: ours: MVR_Shot asks for its template, toward Mario");
        }
    }
    CHECK(run.x() > 120.0f, "Custom Enemy: ours: MVR_RunAway runs from Mario");
    CHECK(thrown >= 1, "Custom Enemy: ours: MVR_Shot fires without a Weapon");
    json chaser = coward;
    chaser["MVR_RunAway"] = false;
    CustomEnemy hunter = mk(chaser);
    for (int i = 0; i < 30; ++i) hunter.tick(floorOnly, 208.0f, 40.0f, 208.0f);
    CHECK(hunter.x() < 100.0f, "Custom Enemy: without MVR_RunAway the same one chases Mario");

    // A thrown one that flies straight sticks to a wall when Mario can stand on it, harmless, then goes; else it breaks there.
    auto wallAt5 = [](int tx, int ty) { return tx <= 4 || ty >= 13; };
    json beak = {{"Type", 3068}, {"Behavior", 3}, {"FlyStyle", 1}, {"FlyAngle", 0}, {"FlySpeed", 2.0}, {"CanPlayerStandOn", true}};
    CustomEnemy stuck(120.0f, 160.0f, resolveCustomEnemy(beak, nullptr));
    stuck.setShot();
    stuck.setFaceLeft(true);
    for (int i = 0; i < 60; ++i) stuck.tick(wallAt5, 400.0f);
    const float at = stuck.x();
    for (int i = 0; i < 60; ++i) stuck.tick(wallAt5, 400.0f);
    CHECK(!stuck.gone() && nearf(stuck.x(), at) && at > 80.0f, "Custom Enemy: ours: a thrown beak stays in the wall");
    CHECK(!stuck.checkMario(stuck.x() + 4.0f, stuck.y(), 12.0f, 16.0f, 0.0f, stuck.y()).hurt, "Custom Enemy: ours: a stuck one does not hurt");
    for (int i = 0; i < CustomEnemy::kStuckTicks; ++i) stuck.tick(wallAt5, 400.0f);
    CHECK(stuck.gone(), "Custom Enemy: ours: and it goes after a while");
    beak["CanPlayerStandOn"] = false;
    CustomEnemy breaks(120.0f, 160.0f, resolveCustomEnemy(beak, nullptr));
    breaks.setShot();
    breaks.setFaceLeft(true);
    for (int i = 0; i < 60; ++i) breaks.tick(wallAt5, 400.0f);
    CHECK(breaks.gone(), "Custom Enemy: ours: a thrown one Mario cannot stand on breaks at the wall");

    // MVR_HD: a plain picture name and a rectangle; anything else is ignored (it comes from a level file).
    auto hd = [](const char* v) {
        const json art = json::array({{{"ID", "A"}, {"Width", 1}, {"Height", 1}, {"DataType", "ZippedBase64"}, {"Data", "eJz7////fwAJ+gP9"}, {"MVR_HD", v}}});
        const auto im = loadPixelArtImages(art);
        return im.empty() ? PixelArtImage{} : im[0];
    };
    CHECK(hd("W_Spike 2 3 40 50").hdSheet == "W_Spike" && hd("W_Spike 2 3 40 50").hdH == 50, "Custom Enemy: ours: MVR_HD names the sharp picture and its place");
    CHECK(hd("../secret 0 0 4 4").hdSheet.empty() && hd("W_Spike -1 0 4 4").hdSheet.empty() && hd("W_Spike 0 0").hdSheet.empty(), "Custom Enemy: ours: a bad MVR_HD is ignored");
}

// --- B9 chuck group: 3031 Chargin' Chuck, 3076 Rugby Ball, 3075 Boulder, 3080 Pokey (rules: docs/object_index.md, B9) ---
static void chuckGroup() {
    bool s = false, h = false;

    // Chargin' Chuck, Demo 2.1 state machine (ExtendedEnemies.h, parity pass 2026-12-10). Floor: rows 13+ solid (feet at 208).
    using CS = ChargingChuck::State;
    const auto floorSolid = [](int, int ty) { return ty >= 13; };
    const float floorY = 1000.0f;

    // Stomp count: 75 HP, 25 a hit = 3 stomps [C]; no damage during the hit stun (state 0x48) [C].
    ChargingChuck cc(100, 208);
    CHECK(cc.checkMario(100.0f, 208.0f, 12, 16, false, s, h) && h && !s && !cc.defeated(), "Chuck: side touch hurts");
    CHECK(cc.checkMario(100.0f, 186.0f, 12, 16, true, s, h) && s && !h && cc.hp() == 50 && cc.state() == CS::Hit,
          "Chuck: falling stomp bounces, 75 -> 50, hit state");
    CHECK(cc.checkMario(100.0f, 186.0f, 12, 16, true, s, h) && s && cc.hp() == 50, "Chuck: a stomp during the hit stun takes nothing [C]");
    for (int i = 0; i < ChargingChuck::kHitStunTicks; ++i) cc.tick(floorSolid, floorY, 100.0f, 208.0f);
    CHECK(cc.checkMario(100.0f, 186.0f, 12, 16, true, s, h) && s && cc.hp() == 25, "Chuck: second stomp after the stun, 25");
    for (int i = 0; i < ChargingChuck::kHitStunTicks; ++i) cc.tick(floorSolid, floorY, 100.0f, 208.0f);
    CHECK(cc.checkMario(100.0f, 186.0f, 12, 16, true, s, h) && s && cc.defeated() && cc.hits() == 3, "Chuck: third stomp defeats him");
    CHECK(!cc.checkMario(100.0f, 186.0f, 12, 16, true, s, h) && !s && !h, "Chuck: no contact once defeated");
    ChargingChuck strong(100, 208, 0, false, true);
    int strongHits = 0;
    while (!strong.defeated() && strongHits < 20) {
        strong.stomp();
        ++strongHits;
        for (int i = 0; i < ChargingChuck::kHitStunTicks; ++i) strong.tick(floorSolid, floorY, 100.0f, 208.0f);
    }
    CHECK(strongHits == 7, "Chuck: PowerUp takes 12 a hit: 7 stomps [C]");

    // Look -> charge: Mario in front (left, he faces left), 61 ticks of look, then the run at 1.75 (2.0 Winged) [C].
    ChargingChuck runner(200, 208);
    for (int i = 0; i < 60; ++i) runner.tick(floorSolid, floorY, 100.0f, 208.0f);
    CHECK(runner.state() == CS::Look && nearf(runner.x(), 200.0f), "Chuck: looks for 60 ticks first");
    runner.tick(floorSolid, floorY, 100.0f, 208.0f);
    CHECK(runner.state() == CS::Run && nearf(runner.vx(), -1.75f), "Chuck: tick 61 charges at -1.75 [C]");
    ChargingChuck wingedRunner(200, 208, 0, true);
    for (int i = 0; i < 61; ++i) wingedRunner.tick(floorSolid, floorY, 100.0f, 208.0f);
    CHECK(nearf(wingedRunner.vx(), -2.0f), "Chuck: Winged runs at 2.0 [C]");
    CHECK(nearf(runner.y(), 208.0f), "Chuck: stands on the floor");
    ChargingChuck faller(200, 150);
    for (int i = 0; i < 120; ++i) faller.tick(floorSolid, floorY, 100.0f, 208.0f);  // Mario within kActivateRange, or he stays Idle
    CHECK(nearf(faller.y(), 208.0f), "Chuck: falls to the floor (gravity; he used to float at the placed height)");

    // Turn cooldown (the shake): Mario walking back and forth over him, one px either side each tick. 2.1 re-faces at most once a
    // 30-tick turn; before, his direction flipped every tick.
    ChargingChuck shaker(300, 208);
    for (int i = 0; i < 61; ++i) shaker.tick(floorSolid, floorY, 200.0f, 208.0f);  // charging left now
    int flips = 0, moveReversals = 0, maxRunTurnGap = 1000;
    bool lastLeft = shaker.faceLeft();
    float lastVx = shaker.vx();
    int lastFlip = 0;
    for (int t = 1; t <= 900; ++t) {
        const float mx = shaker.x() + ((t / 20) % 2 == 0 ? -1.0f : 1.0f) * 6.0f;  // Mario 6 px either side, switching every 20 ticks
        shaker.tick(floorSolid, floorY, mx, 208.0f);
        if (shaker.faceLeft() != lastLeft) { ++flips; maxRunTurnGap = std::min(maxRunTurnGap, t - lastFlip); lastFlip = t; lastLeft = shaker.faceLeft(); }
        if (shaker.vx() * lastVx < 0.0f) ++moveReversals;  // straight from -v to +v in one tick: the old jitter
        lastVx = shaker.vx();
    }
    CHECK(moveReversals == 0, "Chuck: never reverses straight from one tick to the next (turns stop first) [C]");
    CHECK(flips <= 900 / ChargingChuck::kTurnTicks && maxRunTurnGap >= ChargingChuck::kTurnTicks,
          "Chuck: at most one turn per 30 ticks with Mario walking back and forth over him [C]");
    // Mario behind while running: the turn waits for timer % 30 == 0, then 30 ticks of turning (vx 0), then charges back.
    ChargingChuck turner(300, 208);
    for (int i = 0; i < 61; ++i) turner.tick(floorSolid, floorY, 200.0f, 208.0f);
    for (int i = 0; i < 5; ++i) turner.tick(floorSolid, floorY, 200.0f, 208.0f);
    turner.tick(floorSolid, floorY, 400.0f, 208.0f);  // Mario jumps over: behind now, run timer 6
    CHECK(turner.state() == CS::Run, "Chuck: no turn before the run timer reaches a multiple of 30 [C]");
    int toTurn = 0;
    while (turner.state() == CS::Run && toTurn < 40) { turner.tick(floorSolid, floorY, 400.0f, 208.0f); ++toTurn; }
    CHECK(turner.state() == CS::Turn && toTurn == 24 && nearf(turner.vx(), 0.0f), "Chuck: turns on run tick 30, stopping [C]");
    for (int i = 0; i < ChargingChuck::kTurnTicks; ++i) turner.tick(floorSolid, floorY, 400.0f, 208.0f);
    CHECK(turner.state() == CS::Run && !turner.faceLeft() && nearf(turner.vx(), 1.75f), "Chuck: after 30 turn ticks charges at Mario [C]");

    // Throwers: only SubType 2 (footballs) and 1 (rocks); a Clappin' Chuck (5) never throws, it hops and claps [C].
    ChargingChuck clapper(200, 208, 5);
    int clapThrows = 0, clapHops = 0;
    bool wasUp = false;
    for (int i = 0; i < 2000; ++i) {
        if (clapper.tick(floorSolid, floorY, 150.0f, 208.0f) != ChargingChuck::Throw::None) ++clapThrows;
        const bool up = clapper.vy() < 0.0f;
        if (up && !wasUp) ++clapHops;
        wasUp = up;
        clapper.takeClapSound();
    }
    CHECK(clapThrows == 0 && clapHops > 10 && nearf(clapper.x(), 200.0f), "Chuck SubType 5: hops and claps in place, never throws [C]");
    ChargingChuck passer(200, 208, 2, false, false, 3, 2);
    int firstThrow = -1, passThrows = 0;
    for (int i = 1; i <= 600; ++i)
        if (passer.tick(floorSolid, floorY, 150.0f, 208.0f, passThrows) == ChargingChuck::Throw::Football) {
            if (firstThrow < 0) firstThrow = i;
            ++passThrows;
        }
    CHECK(firstThrow == 61 + 20 && passThrows == 3, "Chuck SubType 2: first football 20 ticks into the pass, capped at BallMaxCount 3 [C]");

    // Rugby Ball: rolls on its own, hurts on any touch, never stomped; gone after its lifetime.
    const auto floor13 = [](int tx, int ty) { return ty >= 13 || tx >= 20 ? TileCollision::Solid : TileCollision::None; };
    const auto run = [&](auto& o, int n) { for (int i = 0; i < n; ++i) o.tick(floor13, nullptr, 0.4f, 256.0f); };
    RugbyBallEnemy rb(100, 208, -2.0f);
    run(rb, 1);
    CHECK(nearf(rb.x(), 98.0f), "Rugby Ball: rolls at its speed");
    CHECK(rb.checkMario(98.0f, 204.0f, 12, 16, true, s, h) && h && !s, "Rugby Ball: a falling stomp still hurts");
    CHECK(rb.checkMario(98.0f, 208.0f, 12, 16, false, s, h) && h, "Rugby Ball: side touch hurts");
    {
        RugbyBallEnemy pl(100, 80);
        pl.wake(400.0f);
        float top = 208, low = 0;
        for (int i = 0; i < 400; ++i) { run(pl, 1); low = std::max(low, pl.y()); if (i > 100) top = std::min(top, pl.y()); }
        CHECK(nearf(low, 208.0f) && top < 204.0f && pl.x() > 120.0f && !pl.gone(), "Rugby Ball: a placed one falls, hops along the floor toward Mario and stays");
    }
    run(rb, 600);
    CHECK(rb.gone() && !rb.checkMario(98.0f, 208.0f, 12, 16, false, s, h), "Rugby Ball: gone after its lifetime, no contact");

    // Boulder: rolls left, hurts on any touch, a stomp does nothing [guess].
    {
        BoulderEnemy pl(300, 208, 2), lazy(100, 208), drop(100, 100);
        run(pl, 40);
        CHECK(pl.x() < 312.0f && pl.vx() < 0, "Boulder: InitialDirection 2 rolls right at 0.5; a wall turns it");
        lazy.wake(400.0f);
        run(lazy, 40);
        CHECK(nearf(lazy.x(), 110.0f) && nearf(lazy.y(), 208.0f), "Boulder: rolls along the floor at 0.25 px a tick toward Mario (FUN_004a26f0 [C])");
        float low = 0;
        for (int i = 0; i < 60; ++i) { run(drop, 1); low = std::max(low, drop.y()); }
        CHECK(nearf(low, 208.0f), "Boulder: placed in the air it falls to the floor");
    }
    BoulderEnemy bl = BoulderEnemy::thrown(100, 208, -1.5f);
    run(bl, 1);
    CHECK(nearf(bl.x(), 98.5f), "Boulder: a thrown one keeps its speed");
    CHECK(bl.checkMario(98.5f, 196.0f, 12, 16, true, s, h) && h && !s, "Boulder: a falling stomp hurts, never stomped");
    CHECK(bl.checkMario(98.5f, 208.0f, 12, 16, false, s, h) && h, "Boulder: side touch hurts");
    run(bl, 600);
    CHECK(bl.gone() && !bl.checkMario(98.5f, 208.0f, 12, 16, false, s, h), "Boulder: gone after its lifetime, no contact");

    // Pokey: 4 segments (16 px each, feet at the ground); a side touch hurts; a falling stomp on the top removes one segment.
    PokeyEnemy pk(100, 208, 4);
    CHECK(pk.checkMario(100.0f, 208.0f, 12, 16, false, s, h) && h && !s, "Pokey: side touch hurts");
    CHECK(pk.checkMario(100.0f, 148.0f, 12, 16, true, s, h) && s && !h && pk.segments() == 3, "Pokey: falling stomp on the top bounces and removes a segment");
    CHECK(pk.checkMario(100.0f, 170.0f, 12, 16, false, s, h) && h && pk.segments() == 3, "Pokey: a non-falling touch on the top still hurts");
    pk.hitSegment();
    pk.hitSegment();
    CHECK(pk.segments() == 1 && !pk.defeated(), "Pokey: one segment left");
    CHECK(pk.checkMario(100.0f, 196.0f, 12, 16, true, s, h) && s && pk.defeated(), "Pokey: last stomp defeats it");
    CHECK(!pk.checkMario(100.0f, 208.0f, 12, 16, false, s, h) && !h, "Pokey: no contact once defeated");

    {
        const auto ledge = [](int tx, int ty) { return ty >= 13 && tx < 10 ? TileCollision::Solid : TileCollision::None; };
        PokeyEnemy w(120, 100);
        w.wake(400.0f);
        float right = 0;
        for (int i = 0; i < 300; ++i) { w.tick(ledge, nullptr, 0.4f, 256.0f); right = std::max(right, w.x()); }
        CHECK(nearf(w.y(), 208.0f) && right > 150.0f && right < 170.0f && w.x() < right && !w.defeated(), "Pokey: falls, walks at 0.5 and turns at a ledge (FUN_004a6d20 [C])");
        GoombaShoe shoe(100, 100);
        ShellHelmet helm(100, 100);
        Spring spr(Spring::Kind::Spring, 100, 100), tram(Spring::Kind::Trampoline, 100, 100);
        for (int i = 0; i < 80; ++i) {
            shoe.fall(ledge, nullptr, 0.4f, 256.0f); helm.fall(ledge, nullptr, 0.4f, 256.0f);
            spr.fall(ledge, nullptr, 0.4f, 256.0f); tram.fall(ledge, nullptr, 0.4f, 256.0f);
        }
        CHECK(nearf(shoe.y(), 208.0f) && nearf(helm.y(), 208.0f) && nearf(spr.y(), 208.0f), "Shoe, helmet and spring placed in the air fall to the floor (FUN_005636e0 [C])");
        CHECK(nearf(tram.y(), 100.0f), "Trampoline: stays where it is put [C]");
    }
    // E6 (demo 2.1): the ctor writes Length 5 (+0x1a4) and the cap 25 (+0x6a); segment step 16 [confirmed].
    CHECK(PokeyEnemy::kDefaultSegments == 5 && PokeyEnemy(0, 0).segments() == 5, "Pokey E6: default Length 5 [confirmed] (ctor FUN_004a5300)");
    CHECK(PokeyEnemy::kMaxSegments == 25 && PokeyEnemy(0, 0, 40).segments() == 25, "Pokey E6: Length capped at 25 [confirmed] (+0x6a)");
    CHECK(PokeyEnemy::kSegmentHeight == 16.0f, "Pokey E6: segment step 16 [confirmed] (DAT_00c32834)");
}

// B13 Banzai Bill (3069) and Banzai Bill Blaster (6054); B14 P Block tiles 80 / 81. Rules are [guess] unless noted in the headers.
static void banzaiBill() {
    bool s = false, h = false;
    BanzaiBill bb(200.0f, 208.0f, true);
    bb.tick();
    CHECK(nearf(bb.x(), 198.0f), "Banzai Bill: flies left at 2 px a tick");
    CHECK(bb.checkMario(190.0f, 200.0f, 12, 16, false, s, h) && h && !s && !bb.stomped(), "Banzai Bill: side touch hurts");
    CHECK(bb.checkMario(190.0f, 150.0f, 12, 16, true, s, h) && s && !h && bb.stomped(), "Banzai Bill: falling stomp bounces and knocks it out");
    CHECK(!bb.checkMario(190.0f, 150.0f, 12, 16, true, s, h) && !s && !h, "Banzai Bill: no contact once stomped");
    float fallY = bb.y();
    bb.tick(0.25f);
    CHECK(bb.y() > fallY, "Banzai Bill: a stomped bill falls");
    int ticks = 0;
    while (!bb.gone(416.0f, 240.0f) && ticks < 1000) { bb.tick(0.25f); ++ticks; }
    CHECK(bb.gone(416.0f, 240.0f) && ticks > 0 && ticks < 1000, "Banzai Bill: a stomped bill is gone once it falls out below the stage");

    BanzaiBill away(-200.0f, 208.0f, true);
    CHECK(away.gone(416.0f, 240.0f), "Banzai Bill: a flying bill far off the left edge is gone");
    BanzaiBill right(200.0f, 208.0f, false);
    right.tick();
    CHECK(nearf(right.x(), 202.0f), "Banzai Bill: faceLeft false flies right");
}

static void banzaiBlaster() {
    BanzaiBillBlaster dflt(100.0f, 208.0f);
    CHECK(dflt.period() == 300, "Banzai Blaster: default Interval 5 s = 300 ticks [guess]");

    BanzaiBillBlaster bl(100.0f, 208.0f, 2);  // 2 s = 120 ticks
    int fired = 0, first = -1;
    for (int t = 1; t <= 240; ++t)
        if (bl.tick(true)) {
            ++fired;
            if (first < 0) first = t;
        }
    CHECK(fired == 2 && first == 120, "Banzai Blaster: fires every Interval (2 s = 120 ticks) while on screen");

    BanzaiBillBlaster off(100.0f, 208.0f, 2);
    int offFired = 0;
    for (int t = 0; t < 500; ++t) offFired += off.tick(false) ? 1 : 0;
    int onFirst = -1;
    for (int t = 1; t <= 120 && onFirst < 0; ++t)
        if (off.tick(true)) onFirst = t;
    CHECK(offFired == 0 && onFirst == 120, "Banzai Blaster: off screen it does not fire and its timer does not run");

    BanzaiBill left = bl.fire(50.0f);
    left.tick();
    CHECK(nearf(left.x(), 66.0f), "Banzai Blaster: fires left at Mario when he is to the left (muzzle 32 px out)");
    BanzaiBill right = bl.fire(300.0f);
    right.tick();
    CHECK(nearf(right.x(), 134.0f), "Banzai Blaster: fires right at Mario when he is to the right");
}

static void pBlocks() {
    CHECK(tileCollision(80, false) == TileCollision::Solid && tileCollision(81, false) == TileCollision::None,
          "P Block: 80 is solid, 81 (inactive) is passable (TileCollision)");

    PBlockSystem pb;
    std::vector<uint16_t> tiles = {81, 0, 80, 81, 81};
    const std::vector<size_t> turned = pb.press(tiles);
    CHECK(turned.size() == 3 && turned[0] == 0 && turned[1] == 3 && turned[2] == 4 && pb.on,
          "P Block: a press lists the inactive 81s and leaves the placed 80 alone");
    for (size_t i : turned) tiles[i] = PBlockSystem::kSolid;
    CHECK(tiles[0] == 80 && tiles[3] == 80 && tiles[4] == 80 && tiles[2] == 80, "P Block: turned tiles are solid 80 while the timer runs");

    const std::vector<size_t> back = pb.release();
    CHECK(back.size() == 3 && !pb.on && pb.release().empty(), "P Block: release lists the same tiles once and clears the record");
    for (size_t i : back)
        if (tiles[i] == PBlockSystem::kSolid) tiles[i] = PBlockSystem::kInactive;
    CHECK(tiles == std::vector<uint16_t>({81, 0, 80, 81, 81}), "P Block: the timer's end reverts them to 81; the placed 80 stays solid");
}

// B15 / B16 block tiles (LevelViewerBlockTiles.cpp, StageTiles.h, Player ice grip).
static TileCollision flatFloorB(int, int ty) { return ty >= 20 ? TileCollision::Solid : TileCollision::None; }

static void blockTiles() {
    CHECK(tileCollision(138, false) == TileCollision::Solid && tileCollision(145, false) == TileCollision::None,
          "Safe Block 138 is solid and Vertical Line 145 is passable (TileCollision)");
    CHECK(tileCollision(66, false) == TileCollision::Solid && tileCollision(136, false) == TileCollision::Solid &&
              tileCollision(120, false) == TileCollision::Solid && tileCollision(152, false) == TileCollision::Solid,
          "Spike 66, Death 136, Ice 120 and Flip 152 are solid tiles");

    DonutLiftState d;
    int standing = 0;
    while (!d.falling() && standing < 100) { d.tick(true, false); ++standing; }
    CHECK(standing == DonutLiftState::kStandTicks && d.drop == 0.0f, "Donut: falls after kStandTicks on top");
    for (int i = 0; i < 40; ++i) d.tick(false, false);
    CHECK(d.vy == 4.0f && nearf(d.drop, 34.0f + 24 * 4.0f), "Donut: falls with 0.25 a tick, at most 4 [C]");
    d.tick(false, true);
    int grows = 0;
    while (!d.tick(false, true)) ++grows;
    CHECK(grows + 1 == DonutLiftState::kGrowTicks, "Donut: out of sight it grows back in 16 ticks [C]");
    DonutLiftState r;
    for (int i = 0; i < 20; ++i) r.tick(true, false);
    CHECK(r.tick(false, false) && !r.falling(), "Donut: stepping off forgets the counter");

    CHECK(FlipBlockState::bounceOffset(0) == -1 && FlipBlockState::bounceOffset(3) == -6 && FlipBlockState::bounceOffset(13) == 1 &&
              FlipBlockState::bounceOffset(7) == -7 && FlipBlockState::bounceOffset(16) == 0,
          "Flip: bounce offsets from the decomp table (16 ticks)");
    CHECK(FlipBlockState::frameFor(0) == 152 && FlipBlockState::frameFor(8) == 153 &&
              FlipBlockState::frameFor(31) == 155 && FlipBlockState::frameFor(32) == 152,
          "Flip: spin frames 152..155 cycle every 32 ticks");
    FlipBlockState f;
    bool early = false;
    for (int i = 0; i < FlipBlockState::kSpinTicks; ++i) early |= f.tick(false);
    CHECK(!early && f.tick(true) == false && f.tick(false) == true,
          "Flip: returns to 152 only after the 240-tick spin and only when empty");

    auto grid = [](int tx, int ty) -> uint16_t { return tx == 2 && ty == 3 ? 66 : 0; };
    CHECK(boxTouchesTile(grid, 36, 42, 36, 48, 66, 16), "Spike: standing on the spike touches it (feet tile)");
    CHECK(!boxTouchesTile(grid, 36, 42, 20, 32, 66, 16), "Spike: standing one tile higher does not touch it");
    CHECK(boxTouchesTile(grid, 47, 53, 42, 50, 66, 16), "Spike: a side touch counts");
    CHECK(!boxTouchesTile(grid, 49, 55, 40, 46, 66, 16), "Spike: a box one tile away does not");
    CHECK(!boxTouchesTile(grid, 36, 42, 36, 48, 136, 16), "Death: a spike is not a death block");

    Player plain, ice;
    plain.spawn(100, 320);
    ice.spawn(100, 320);
    ice.setSlippery(true);
    PlayerInput in;
    in.right = true;
    for (int i = 0; i < 2; ++i) { plain.tick(in, flatFloorB, 0.33f); ice.tick(in, flatFloorB, 0.33f); }
    for (int i = 0; i < 30; ++i) { plain.tick(in, flatFloorB, 0.33f); ice.tick(in, flatFloorB, 0.33f); }
    CHECK(ice.vx() > 0 && ice.vx() < plain.vx() * 0.5f, "Ice 120: the walk gains speed at kIceGrip (0.2) of the normal rate");
}

// R2 (ours): auto-scroll modes 14/15 have no speed, auto-scroll moves the view and the push carries Mario to the edge;
// the dark-cave spans leave a lit disc round a light and dark everywhere else.
// 3061 Angry Sun (AngrySun.h, classic SMB3 rule [I]): asleep until the view reaches it, then fixed in the top-right corner of the
// view; after its first delay and the warning shake it dives in a U to the top-left corner and rests there; knocked out it falls away.
static void angrySun() {
    using T = AngrySunTuning;
    AngrySun sun(300.0f, 40.0f);
    CHECK(sun.placedX() == 300.0f && sun.placedY() == 40.0f && !sun.awake(), "Angry Sun: editor preview uses the placement before activation");
    sun.tick(1000.0f, 0, 416, 240);  // the view is far away: still asleep
    CHECK(!sun.awake(), "Angry Sun: asleep until the view reaches where it was placed");
    sun.tick(0, 0, 416, 240);
    CHECK(sun.awake() && std::fabs(sun.x() - (416 - T::kCornerX)) <= T::kCircleRadius + 0.01f && std::fabs(sun.y() - T::kCornerY) <= T::kCircleRadius + 0.01f,
          "Angry Sun: wakes in the top-right corner of the view");
    sun.tick(100, 0, 416, 240);
    CHECK(std::fabs(sun.x() - (100 + 416 - T::kCornerX)) <= T::kCircleRadius + 0.01f, "Angry Sun: stays fixed on the screen when the view moves");
    int t = 0;
    while (sun.state() != AngrySun::State::Dive && t++ < 1000) sun.tick(100, 0, 416, 240);
    CHECK(t >= T::kFirstDelay + T::kDelayBeforeDive - 3 && t <= T::kFirstDelay + T::kDelayBeforeDive + 3, "Angry Sun: dives after its first delay and the warning");
    float lowest = 0;
    while (sun.state() == AngrySun::State::Dive && t++ < 2000) { sun.tick(100, 0, 416, 240); lowest = std::max(lowest, sun.y()); }
    CHECK(lowest > T::kCornerY + T::kDiveDepth * 0.9f, "Angry Sun: the dive goes DiveDepth down (the bottom of the U)");
    CHECK(sun.restingLeft() && std::fabs(sun.x() - (100 + T::kCornerX)) <= T::kCircleRadius + 1.0f && std::fabs(sun.y() - T::kCornerY) <= T::kCircleRadius + 1.0f,
          "Angry Sun: ends in the other (top-left) corner");
    CHECK(sun.harmful(), "Angry Sun: hurts on touch while it waits");
    sun.knockAway(0);
    for (int i = 0; i < 400 && !sun.gone(); ++i) sun.tick(100, 0, 416, 240);
    CHECK(sun.gone(), "Angry Sun: knocked out (Starman / shell) it falls off the screen");
}

static void autoScrollAndLight() {
    StageCamera cam;
    cam.viewW = 416;
    cam.viewH = 240;
    cam.levelW = 4096;
    cam.levelH = 240;
    double sx = 1, sy = 1;
    for (int m : {0, 14, 15}) {
        cam.autoScroll = m;
        cam.autoSpeed(sx, sy);
        CHECK(sx == 0 && sy == 0, ("AutoScroll " + std::to_string(m) + " has no speed (Dynamic / unused)").c_str());
    }
    cam.autoScroll = 3;  // Horz Slow: 1 px a frame [C]
    cam.x = 100;
    cam.y = 0;
    cam.follow(50, 120);
    CHECK(nearf(static_cast<float>(cam.x), 101), "AutoScroll 3 moves the view 1 px a frame whatever Mario does");
    // 13 Custom: the stage's AutoScrollXSpeed / AutoScrollYSpeed, added straight (devlog screenshot stage-settings_autoscroll-custom).
    cam.autoScroll = 13;
    cam.customX = 1.75;
    cam.customY = 0;
    cam.autoSpeed(sx, sy);
    CHECK(nearf(static_cast<float>(sx), 1.75f) && sy == 0, "AutoScroll 13 Custom: the speed is the stage's AutoScrollXSpeed");
    cam.x = 100;
    cam.follow(50, 120);
    CHECK(nearf(static_cast<float>(cam.x), 101.75f), "AutoScroll 13 Custom moves the view by AutoScrollXSpeed a frame");
    cam.customX = 0;
    cam.autoScroll = 0;
    CHECK(cam.scrollsRight() == false, "AutoScroll 0: the view does not scroll by itself");
    cam.autoScroll = 6;
    CHECK(cam.scrollsRight(), "AutoScroll 6 scrolls right");
    CHECK(nearf(static_cast<float>(StageCamera::pushX(100, 6, 120)), 126), "Push: Mario behind the left edge is carried to the edge + half width");
    CHECK(nearf(static_cast<float>(StageCamera::pushX(200, 6, 120)), 200), "Push: Mario inside the view is not moved");
    cam.x = 3900;  // CameraStop-free right end of a 4096 level
    cam.clamp();
    CHECK(nearf(static_cast<float>(cam.x), 4096 - 416), "Auto-scroll stops at the level's right edge (clamp)");

    // Dark cave spans
    const std::vector<LightSource> one{{208, 120, 96}};
    auto spans = darkSpans(120, 416, one);
    CHECK(spans.size() == 2 && spans[0].first == 0 && spans[0].second == 112 && spans[1].first == 304 && spans[1].second == 416,
          "Dark cave: a row through a 96 px light is lit from 112 to 304, dark outside");
    CHECK(darkSpans(10, 416, one).size() == 1 && darkSpans(10, 416, one)[0].second == 416, "Dark cave: a row above the disc is fully dark");
    const std::vector<LightSource> two{{100, 120, 40}, {120, 120, 40}};
    CHECK(darkSpans(120, 416, two).size() == 2, "Dark cave: overlapping lights merge into one lit span");
    CHECK(darkSpans(120, 416, {}).size() == 1, "Dark cave: no lights, the row is dark");
    auto verifyMask = [](const std::vector<LightSource>& lights) {
        std::vector<LightSpans> rows(240);
        int count = 0;
        darkRects(416, 240, lights, [&](int x, int y, int w, int h) {
            ++count;
            for (int i = y; i < y + h; ++i) rows.at(i).emplace_back(x, x + w);
        });
        for (int y = 0; y < 240; ++y)
            if (rows[y] != darkSpans(y, 416, lights)) return -1;
        return count;
    };
    CHECK(verifyMask({}) == 1 && verifyMask({{208, 120, 300}}) == 0, "Dark cave: uniform masks use at most one rectangle");
    CHECK(verifyMask(one) > 0 && verifyMask(one) < 240 && verifyMask(two) > 0 &&
          verifyMask({{-10, 0, 50}, {400, 230, 60}, {208.5f, 120.5f, 208}}) > 0,
          "Dark cave: merged rectangles reproduce every span for single, overlapping and clipped lights");
    // GradationLightInDarkStage: the layers add up to 80, 160 and the dark layer's own alpha from the middle outwards.
    for (int dark : {114, 165, 242, 255}) {
        float through = 1.0f;
        bool ok = true;
        const int want[3] = {std::min(80, dark), std::min(160, dark), dark};
        const auto layers = softLightLayers(dark);
        for (int i = 0; i < 3; ++i) {
            through *= 1.0f - static_cast<float>(layers[static_cast<size_t>(i)].alpha) / 255.0f;
            ok = ok && std::fabs((1.0f - through) * 255.0f - static_cast<float>(want[i])) < 1.5f;
        }
        CHECK(ok && layers[0].inset == 16.0f && layers[1].inset == 8.0f && layers[2].inset == 0.0f,
              "Dark cave: the soft light edge is two 8 px rings at 80 and 160, never darker than the cave");
    }
    // UseChainSpriteSizeForBallNChainGap: links one picture apart, as many as fit in Length * 16.
    BallNChain plain(100, 100, 5, 0, 0), tight(100, 100, 5, 0, 0), none(100, 100, 5, 0, 0);
    tight.setLinkPicture(12, 14);
    none.setLinkPicture(0, 14);
    CHECK(plain.gap() == 16 && plain.length() == 5 && nearf(plain.ballX(), 164), "BallNChain: 16 px links by default");
    CHECK(tight.gap() == 13 && tight.length() == 6 && nearf(tight.ballX(), 165), "BallNChain: a 12x14 link gives six points 13 px apart");
    CHECK(none.gap() == 16 && none.length() == 5, "BallNChain: a picture with no size changes nothing");
    CHECK(std::string(Enemy::sheetKey(3082)) == "E_DryBowser", "Dry Bowser: his own sheet, not Bowser's");
    {  // a theme add-on moves one frame of a sheet; the maker's file and the other frames stay as they are
        namespace fs = std::filesystem;
        const fs::path style = fs::temp_directory_path() / "mvr_sprite_addon_test";
        std::error_code ec;
        fs::create_directories(style / "Sprite", ec);
        fs::create_directories(style / "ThemeAddOns" / "Sprite", ec);
        std::ofstream(style / "Sprite" / "Effect.sprite") << R"({"Frames":[{"Offset":"1 2","Rect":"0 0 8 8"},{"Offset":"3 4","Rect":"8 0 16 8"}]})";
        std::ofstream(style / "ThemeAddOns" / "Sprite" / "Effect.json")
            << R"({"Frames":{"1":{"Rect":"20 30 43 60","Offset":"11 30"},"9":{"Rect":"0 0 4 4"},"x":{"Rect":"0 0 4 4"},"0":{"Rect":"9 9 2 2"}}})";
        const SpriteSheet s = loadSprite((style / "Sprite").string(), "Effect");
        CHECK(s.frames.size() == 2 && s.frames[1].x == 20 && s.frames[1].y == 30 && s.frames[1].w == 23 && s.frames[1].h == 30 &&
              s.frames[1].ox == 11 && s.frames[1].oy == 30, "Sprite add-on: frame 1 is put right");
        CHECK(s.frames[0].x == 0 && s.frames[0].w == 8 && s.frames[0].ox == 1, "Sprite add-on: a bad box, a missing frame and a bad key change nothing");
        fs::remove_all(style, ec);
    }
    // Dry Bowser draws his own frames, not Bowser's (2.1 FUN_004731e0, FUN_00451a30, FUN_00452fe0).
    Bowser dry(100, 100, true, true, false, 8, true, 3082u);
    CHECK(dry.dryFrame() == 0xe5 && dry.frame() == 0x68, "Dry Bowser: his own walking frame");
    BowserFire flame(0, 0, 1, 0), dryFlame(0, 0, 1, 0);
    dryFlame.dry = true;
    ThrownHammer hammer(0, 0, 1), bone(0, 0, 1);
    bone.bone = true;
    CHECK(flame.frame() == 4 && dryFlame.frame() == 0x26, "Dry Bowser: his flame has its own picture");
    CHECK(hammer.frame() == 6 && bone.frame() == 0x28, "Dry Bowser: he throws bones");
    CHECK(dry.hurt(Bowser::kHp) && dry.dying(), "Dry Bowser: beaten");
    dry.vanish();
    CHECK(dry.gone(), "Dry Bowser: gone once he has fallen apart");
}

// B5 batch 2: Safe Block star dust (F1), Light Brightness (F11), Generator items (F4), Magic Orb (F24).
static void b5Batch2() {
    StarDust d;
    CHECK(d.frame() == 0x29, "StarDust: starts on Effect frame 0x29 [C]");
    d.tick();
    CHECK(d.frame() == 0x2a, "StarDust: alternates to 0x2a on the next tick [C]");
    for (int i = 0; i < 0x12; ++i) d.tick();
    CHECK(d.alpha() < 255 && !d.done(), "StarDust: fades after age 0x12 and lives until 0x16 [C]");
    for (int i = 0; i < 4; ++i) d.tick();
    CHECK(d.done(), "StarDust: removed at age 0x16 (22 ticks) [C]");

    PixelArt lit(0, 0, "a", true, 100, 2, false, false, 0, 0, 40);
    PixelArt dim(0, 0, "a", true, 100, 2, false, false, 0, 0, 0);
    CHECK(lit.brightness() == 40 && dim.brightness() == 0, "Light: Pixel Art Brightness is kept (the glow radius in px)");
    const std::vector<LightSource> glow{{100, 120, static_cast<float>(lit.brightness())}};
    CHECK(darkSpans(120, 416, glow).size() == 2 && darkSpans(120, 416, glow)[0].second == 60, "Light: Brightness 40 lights x 60..140 of a dark row");

    EnemyGenerator::Params p;
    p.generateType = 3;  // table DAT_008773e0: {-1, 2002, 2003, 2004, 2005, 2018, 2019}
    EnemyGenerator items(0, 0, p);
    CHECK(items.spawnId() == 2004, "Generator: GenerateType 3 makes item 2004 (Fire Flower) [C]");
    p.range = 1;
    EnemyGenerator ride(0, 0, p);
    ride.place(1000, 0, 1416, 240, 4096, 0, 0);
    CHECK(nearf(ride.x(), 1128), "Generator: Range 1 rides with the camera at camera left + 128 [C]");

    MagicOrb orb(100, 100);
    CHECK(!orb.checkCollect(300, 100, 12, 24), "Magic Orb: far away does not collect");
    CHECK(orb.checkCollect(100, 100, 12, 24) && orb.collected(), "Magic Orb: touching collects it once");
    CHECK(!orb.checkCollect(100, 100, 12, 24), "Magic Orb: a collected orb does not trigger again");
}

// Costume fly-off (ours, Effects.h FlyingCostume): up and away, falls under gravity, spins, gone after at most 150 ticks.
static void costumeFlyOff() {
    FlyingCostume c;
    c.x = 100; c.y = 100; c.vx = -1.4f;
    float minY = c.y;
    int n = 0;
    while (!c.done(240) && n < 400) { c.tick(); minY = std::fmin(minY, c.y); ++n; }
    CHECK(minY < 100 - 20, "Costume fly-off: it rises well above Mario first (a parabola)");
    CHECK(c.x < 100 - 40 && std::fabs(c.angle) > 90.0f, "Costume fly-off: it moves away and spins");
    CHECK(c.done(240) && n <= FlyingCostume::kMaxAge, "Costume fly-off: gone off-screen / after 150 ticks at the latest");
}

// Effects batch 1 (Dust 5009, Twinkle 5015, Hit 5011, FireBoom 5004): frames, lives, size and fade [C] (Effects.h).
static void effectsBatch1() {
    Effect d; d.kind = FxKind::Dust;
    CHECK(d.frame() == 0x23 && nearf(d.scale(), 0.5f), "Dust: starts on Effect frame 0x23 (0x20 + 3) at half size [C]");
    for (int i = 0; i < 8; ++i) d.tick();
    CHECK(nearf(d.scale(), 1.0f) && d.alpha() == 255 && d.frame() == 0x22, "Dust: full size at age 8, frame 0x22 [C]");
    for (int i = 0; i < 4; ++i) d.tick();
    CHECK(d.frame() == 0x20 && d.alpha() == 255 - 4 * 16, "Dust: ends on frame 0x20 and fades 0x10 a tick [C]");
    d.tick(); d.tick();
    CHECK(d.done() && d.frame() == -1, "Dust: gone after 14 ticks [C]");
    {  // Demo 2.1 frame by frame (FUN_004c7af0: age * 0.0625 + 0.5 for ages 0-7, then 1) and the pixel-grid sizes of the
       // SMB puff frame 0x23 (13 x 15 px) in pixel styles (ours: whole source pixels, never 6.5 x 7.5).
        static constexpr int kW[8] = {7, 7, 8, 9, 10, 11, 11, 12}, kH[8] = {8, 8, 9, 10, 11, 12, 13, 14};
        Effect g; g.kind = FxKind::Dust;
        bool sizes = true, grid = true, grows = true;
        int lastW = 0, lastH = 0;
        for (int a = 0; a < 8; ++a, g.tick()) {
            sizes = sizes && nearf(g.scale(), static_cast<float>(a) / 16.0f + 0.5f);
            const float w = Effect::pixelScale(g.scale(), 13) * 13, h = Effect::pixelScale(g.scale(), 15) * 15;
            grid = grid && nearf(w, static_cast<float>(kW[a])) && nearf(h, static_cast<float>(kH[a])) &&
                   nearf(w, std::round(w)) && nearf(h, std::round(h));
            grows = grows && static_cast<int>(std::lround(w)) >= lastW && static_cast<int>(std::lround(h)) >= lastH;
            lastW = static_cast<int>(std::lround(w));
            lastH = static_cast<int>(std::lround(h));
        }
        CHECK(sizes, "Dust: age / 16 + 0.5 for ages 0-7, the Demo 2.1 size [C]");
        CHECK(grid && grows, "Dust: pixel styles draw whole source pixels (7x8, 7x8, 8x9 ... 12x14), never shrinking while it grows");
        CHECK(nearf(g.scale(), 1.0f) && nearf(Effect::pixelScale(1.0f, 13), 1.0f), "Dust: 1x (13 x 15) from age 8, unchanged by the snap");
        CHECK(nearf(Effect::pixelScale(0.01f, 7) * 7, 1.0f), "pixelScale: never under one source pixel");
    }
    Effect t; t.kind = FxKind::Twinkle;
    CHECK(t.frame() == 0x2e, "Twinkle: starts on frame 0x2e [C]");
    for (int i = 0; i < 4; ++i) t.tick();
    CHECK(t.frame() == 0x2e + 3, "Twinkle: age 4 shows 0x2e + 3 [C]");
    for (int i = 0; i < 14; ++i) t.tick();
    CHECK(t.done(), "Twinkle: gone after 18 ticks [C]");
    Effect w; w.kind = FxKind::Twinkle; w.age = -5;
    CHECK(!w.visible() && w.frame() == -1, "Effects wait while age < 0 (the delay) [C]");
    Effect h; h.kind = FxKind::Hit;
    CHECK(h.frame() == 0x28 && !h.flipX(), "Hit: frame 0x28 [C]");
    h.tick(); h.tick();
    CHECK(h.flipX(), "Hit: mirrored on ages 2 and 3 [C]");
    for (int i = 0; i < 8; ++i) h.tick();
    CHECK(nearf(h.scale(), 0.7f), "Hit: from age 8 the size drops 0.1 a tick (age 10 = 0.7) [C]");
    for (int i = 0; i < 3; ++i) h.tick();
    CHECK(h.done(), "Hit: gone at age 13 [C]");
    Effect b; b.kind = FxKind::FireBoom;
    CHECK(b.frame() == 0x0f, "FireBoom: starts on frame 0x0f [C]");
    for (int i = 0; i < 4; ++i) b.tick();
    CHECK(b.frame() == 0x11, "FireBoom: age 4 = frame 0x11 (capped) [C]");
    for (int i = 0; i < 3; ++i) b.tick();
    CHECK(b.done(), "FireBoom: gone at age 7 [C]");
}

// Effects batch 2 (Effects.h): Demo 2.1's bubble, spin sparkle, eggshell, bones, lava and magic effects [C].
// Which picture an enemy shows and which way it looks (Demo 2.1's picture routines [C]).
static void enemyLooks() {
    FishBone swim(200, 208), right(200, 208);
    const float was = swim.x();
    for (int i = 0; i < 10; ++i) swim.tick(900, 208);
    CHECK(swim.faceLeft() == (swim.x() < was) && swim.angle() == 0, "Fish Bone: looks where it swims");
    for (int i = 0; i < 400 && !right.charging(); ++i) right.tick(240, 180);
    CHECK(right.charging() && !right.faceLeft() && right.angle() < 0 && right.frame() >= 126, "Fish Bone: dashes looking up and right at Mario");
    Magikoopa mk(200, 208);
    mk.tick(100, 208);
    CHECK(mk.faceLeft(), "Magikoopa: looks at Mario on his left");
    Magikoopa mr(200, 208);
    mr.tick(300, 208);
    CHECK(!mr.faceLeft(), "Magikoopa: looks at Mario on his right");
    HeavyBrothers fire(3078, 0, 0, 1), ice(3079, 0, 0, 1), boom(3077, 0, 0, 1);
    CHECK(fire.type() == 3078 && ice.type() == 3079 && boom.type() == 3077, "Heavy brothers keep their number");
    CHECK(boom.frame(0) == 216 && fire.frame(8) == 221 && ice.frame(0) == 223, "Heavy brothers: pictures of their own");
    VariantEnemy jump(3084, 100, 100), angry(3051, 100, 100);
    CHECK(jump.plantFrame(0) == 240 && jump.plantFrame(31) == 243 && angry.plantFrame(8) == 46, "Jumping Piranha Plant: pictures 240 to 243");
}

static void effectsBatch2() {
    auto make = [](FxKind k, float vx, float vy, int variant, bool classic) {
        Effect e; e.kind = k; e.vx = vx; e.vy = vy; e.variant = variant; e.classic = classic; e.y = 100;
        return e;
    };
    auto run = [](Effect& e, int n) { for (int i = 0; i < n; ++i) e.tick(); };
    Effect bub = make(FxKind::AirBubble, 0, 0, 0, false);
    run(bub, 60);
    CHECK(bub.frame() == 0x13 && bub.y < 100.0f && bub.y > 40.0f, "AirBubble: frame 0x13, rises 0 or 1 px a tick, about half of the time");
    Effect sp = make(FxKind::SpinSplash, 0, 0, 0, false);
    CHECK(sp.frame() == 0x6b, "SpinSplash: starts on 0x6b");
    run(sp, 25);
    CHECK(sp.frame() == 0x77 && !sp.done(), "SpinSplash: ends on 0x77");
    run(sp, 1);
    CHECK(sp.done(), "SpinSplash: gone after 26 ticks");
    Effect shell = make(FxKind::EggShell, -0.5f, -3.0f, 1, true);
    CHECK(shell.frame() == 0x15, "EggShell: piece 1 is frame 0x15");
    run(shell, 17);
    CHECK(shell.frame() == 0x19 && nearf(shell.vy, -3.0f + 17 * 0.25f) && nearf(shell.vx, -0.5f), "EggShell, Classic: falls 0.25 a tick, frame + 4 after 16");
    Effect soft = make(FxKind::EggShell, 1.0f, 1.0f, 3, false);
    run(soft, 23);
    CHECK(!soft.done() && soft.scale() < 0.5f && soft.vx < 0.35f, "EggShell, other styles: slows down and shrinks");
    run(soft, 1);
    CHECK(soft.done(), "EggShell, other styles: gone after 24 ticks");
    Effect bone = make(FxKind::Bones, 0.7f, -2.0f, 0, true);
    CHECK(bone.frame() == 0x2b && make(FxKind::Bones, 0, 0, 3, true).frame() == 0x3d, "Bones: Dry Bones 0x2b.., Fish Bone 0x3d..");
    run(bone, 100);
    CHECK(nearf(bone.vy, 4.0f) && bone.angle() == 0 && bone.falls(), "Bones: vy += 0.125 up to 4, never turned in the Classic pack");
    Effect chain = make(FxKind::ChainBits, 0, 0, 0, false);
    run(chain, 20);
    CHECK(chain.frame() == 0x43 && chain.vy >= 3.0f && chain.vy < 3.25f, "ChainBits: 0.2 a tick until 3");
    Effect sp2 = make(FxKind::FireSplash, 0, 0, 0, false);
    CHECK(sp2.frame() == 0x65 && nearf(sp2.scale(), 0.5f), "FireSplash: half size on 0x65");
    run(sp2, 8);
    CHECK(sp2.frame() == 0x66 && nearf(sp2.scale(), 1.0f), "FireSplash: full size on 0x66 at age 8");
    run(sp2, 32);
    CHECK(sp2.frame() == 0x69, "FireSplash: age 40 shows 0x65 + 4");
    Effect fl = make(FxKind::MagicFlash, 0, 0, 0, false);
    CHECK(fl.frame() == 0x55 && fl.overFrame() == 0x58, "MagicFlash: lines with a ring over them");
    run(fl, 16);
    CHECK(fl.frame() == 0x57 && fl.overFrame() == 0x5a, "MagicFlash: last pictures from age 16");
    DryBone dry(100, 100);
    CHECK(!dry.takeScatter(), "Dry Bones: whole, no pieces");
    dry.knockAway(90);
    CHECK(dry.takeScatter() && !dry.takeScatter(), "Dry Bones: comes apart once");
}

int main(int argc, char** argv) {
    generator();
    chuckGroup();
    grinderV1();
    loops();
    expandedBatch3();
    stageGizmos();
    walkers();
    e2Faithful();
    ghosts();
    b3EnemyParity();
    variants();
    customEnemy();
    banzaiBill();
    banzaiBlaster();
    pBlocks();
    blockTiles();
    autoScrollAndLight();
    angrySun();
    b5Batch2();
    effectsBatch1();
    enemyLooks();
    effectsBatch2();
    costumeFlyOff();
    if (argc > 1) inGame(std::vector<std::string>(argv + 1, argv + argc));
    std::printf("\n%s (%d failures)\n", failures ? "FAILED" : "all passed", failures);
    return failures ? 1 : 0;
}
