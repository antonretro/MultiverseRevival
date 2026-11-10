// Behaviour checks for "batch 3" objects (Enemy Generator 6012, Grinder V1 3027, Loop Handler 6014, Loop Flag 6015) against the
// decomp numbers quoted in each class header.
// Run: build/mvr_batch3_tests [game data folder ...]   (exit code 0 = all passed; the folders add the in-game checks)
#include <SDL.h>
#include <SDL_image.h>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include "game/objects/Bobomb.h"
#include "game/objects/Bosses.h"
#include "game/objects/Cannon.h"
#include "game/objects/ConveyorBelt.h"
#include "game/objects/EnemyGenerator.h"
#include "game/objects/EnemyStop.h"
#include "game/objects/ExtendedEnemies.h"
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
#include "game/objects/Vehicles.h"
#include "game/objects/Wiggler.h"
#include "game/states/LevelViewer.h"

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
    rg.place(2900, 0, 3316, 240, 3000, 5, 7);
    CHECK(nearf(rg.x(), 3000), "Generator: Range 1 stops at the stage width");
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
    gb.tick(0);
    CHECK(gb.card() == GoalBox::Card::Mushroom && gb.cardFrame() == 0, "GoalBox: tick 0 shows Mushroom");
    gb.tick(8);
    CHECK(gb.card() == GoalBox::Card::Flower && gb.cardFrame() == 1, "GoalBox: tick 8 flips to Flower");
    gb.tick(16);
    CHECK(gb.card() == GoalBox::Card::Star && gb.cardFrame() == 2, "GoalBox: tick 16 flips to Star");
    CHECK(gb.checkHit(200, 155, 12, 16) && gb.hit(), "GoalBox: Mario touching triggers hit");
    float cy = gb.cardY();
    gb.tick(24);
    CHECK(gb.cardY() < cy && gb.card() == GoalBox::Card::Star, "GoalBox: hit locks card and floats upward at vy = -1");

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

    // 6041 Light Block
    LightBlock lb(100, 100, 96.0f);
    CHECK(nearf(lb.radius(), 96.0f), "LightBlock: default illumination radius 96 px");
    lb.tick(0.5f, 150.0f);
    CHECK(lb.y() > 100.0f, "LightBlock: falls under gravity when not carried");

    // 6024 Cannon & 3037 Cannon Ball
    Cannon can(160, 160, 0, 30); // dir 0 = right, interval 30
    bool fired = false;
    for (int i = 0; i < 30; ++i) fired = can.tick();
    CHECK(fired && can.balls().size() == 1, "Cannon: fires CannonBall after interval");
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

    // 3045 Skewer
    Skewer sk(100, 100, 1, 4); // Down, 4 tiles = 64 px
    bool slammedSkewer = false;
    for (int i = 0; i < 200 && !slammedSkewer; ++i) slammedSkewer = sk.tick();
    CHECK(slammedSkewer && nearf(sk.extension(), 64.0f), "Skewer: thrusts to full 64 px extension and slams");
    CHECK(sk.checkMario(100, 140, 12, 16), "Skewer: extended pillar hits Mario");

    // 6032 NPC
    NonPlayerCharacter npc(150, 200, 0, NonPlayerCharacter::Trigger::Touch, "HELLO MARIO!");
    CHECK(npc.checkTrigger(150, 200, 12, 16, false) && npc.isTalking(), "NPC: touch trigger starts dialogue");
    int soundTicks = 0;
    for (int i = 0; i < 30; ++i) if (npc.tickTalk()) soundTicks++;
    CHECK(npc.isTextComplete() && soundTicks == 12, "NPC: typewriter reveals all 12 chars with sound");

    // 8001 / 8005 / 8006 / 8007 Yoshi, 8004 Shoe, 8003 Clown Car, 9001/9002 Helmets
    YoshiVehicle redYoshi(100, 200, YoshiVehicle::Color::Red);
    YoshiVehicle blueYoshi(100, 200, YoshiVehicle::Color::Blue);
    blueYoshi.setMouthItem(3002);
    CHECK(redYoshi.spitsTripleFire() && blueYoshi.canFly(), "Yoshi: Red spits triple fire, Blue flies with shell in mouth");
    // Yoshi mount / dismount (Mario lands from above; mount trigger is a guess, see Vehicles.h)
    YoshiVehicle gy(100, 200);
    CHECK(gy.canMount(100, 185, 2.0f) && !gy.canMount(100, 185, -1.0f) && !gy.canMount(100, 150, 2.0f) && !gy.canMount(140, 185, 2.0f),
          "Yoshi: mounts only when Mario falls onto his back");
    gy.mount();
    gy.syncRider(120, 190, -1);
    CHECK(gy.mounted() && nearf(gy.x(), 120) && nearf(gy.y(), 190) && gy.facing() == -1, "Yoshi: mounted Yoshi follows Mario's feet");
    gy.dismount();
    CHECK(!gy.mounted() && !gy.canMount(120, 175, 2.0f), "Yoshi: dismount frees him and blocks an instant re-mount");
    for (int i = 0; i < 31; ++i) gy.tick(0.0f, 1000.0f);
    CHECK(gy.canMount(gy.x(), gy.y() - 15, 2.0f), "Yoshi: can be mounted again after the cooldown");
    // Hurt while mounted: knocked with the confirmed msg 0x37 numbers, then runs off and is gone
    YoshiVehicle hy(100, 200);
    hy.mount();
    hy.scareAway(true);
    CHECK(!hy.mounted() && hy.runaway() && nearf(hy.vx(), -3.0f) && nearf(hy.vy(), -2.0f), "Yoshi: scared away with x-speed 3, y-speed -2 (confirmed Knocked numbers)");
    CHECK(!hy.canMount(hy.x(), hy.y() - 15, 2.0f), "Yoshi: a scared Yoshi cannot be mounted");
    for (int i = 0; i < 200; ++i) hy.tick(0.0f, 1000.0f);
    CHECK(hy.gone(), "Yoshi: scared Yoshi is gone after running away");
    // Ground: lands on a solid tile row
    YoshiVehicle fy(40, 100);
    for (int i = 0; i < 200; ++i) fy.tick(0.15f, 1000.0f, [](int, int ty) { return ty >= 13; });
    CHECK(nearf(fy.y(), 208.0f), "Yoshi: falls onto solid ground");
    // Tongue: +4 per tick out, -4 per tick back, max 48
    YoshiVehicle ty(100, 200);
    ty.startTongue();
    ty.tick(0.0f, 1000.0f);
    CHECK(ty.tongueOut() && nearf(ty.tongueLength(), 4.0f), "Yoshi tongue: extends +4 per tick (confirmed)");
    for (int i = 0; i < 11; ++i) ty.tick(0.0f, 1000.0f);
    CHECK(nearf(ty.tongueLength(), 48.0f) && !ty.tongueExtending(), "Yoshi tongue: stops at 48 and turns back");
    ty.tick(0.0f, 1000.0f);
    CHECK(nearf(ty.tongueLength(), 44.0f), "Yoshi tongue: retracts -4 per tick (confirmed)");
    for (int i = 0; i < 11; ++i) ty.tick(0.0f, 1000.0f);
    CHECK(!ty.tongueOut() && nearf(ty.tongueLength(), 0.0f), "Yoshi tongue: fully back in");
    ty.startTongue();
    ty.tick(0.0f, 1000.0f); ty.tick(0.0f, 1000.0f);
    ty.eat(3002);
    ty.tick(0.0f, 1000.0f);
    CHECK(ty.hasMouthItem() && !ty.tongueExtending() && nearf(ty.tongueLength(), 4.0f), "Yoshi tongue: eating something pulls it back with the food in the mouth");
    for (int i = 0; i < 5; ++i) ty.tick(0.0f, 1000.0f);
    ty.startTongue();
    CHECK(!ty.tongueOut(), "Yoshi tongue: no new tongue while the mouth is full");
    CHECK(ty.spit() == 3002 && !ty.hasMouthItem(), "Yoshi: spit empties the mouth");
    // Colour abilities
    YoshiVehicle yy(100, 200, YoshiVehicle::Color::Yellow);
    YoshiVehicle gn(100, 200, YoshiVehicle::Color::Green);
    yy.mount(); gn.mount();
    yy.startPound(); gn.startPound();
    CHECK(yy.pounding() && !gn.pounding() && !yy.landQuake(false) && yy.landQuake(true) && !yy.pounding(),
          "Yoshi Yellow: ground-pound quake on landing, Green has none");
    YoshiVehicle by(100, 200, YoshiVehicle::Color::Blue);
    CHECK(!by.flightTick(true, false), "Yoshi Blue: no flight without a shell");
    by.eat(3002);
    CHECK(by.flightTick(true, false) && !by.flightTick(false, false) && !by.flightTick(true, true), "Yoshi Blue: flies in the air with a shell while Jump is held");
    int lifts = 0;
    for (int i = 0; i < 400; ++i) lifts += by.flightTick(true, false);
    CHECK(lifts == YoshiVehicle::kFlightMax, "Yoshi Blue: flight time is limited");
    YoshiVehicle ry(100, 200, YoshiVehicle::Color::Red);
    YoshiVehicle gy2(100, 200, YoshiVehicle::Color::Green);
    CHECK(ry.spitsTripleFire() && !gy2.spitsTripleFire() && !ry.canFly(), "Yoshi Red: triple fire only for Red");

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

    // 3032 Bowser Jr., 3042 Boom Boom, 3082 Dry Bowser
    BowserJr bj(200, 200);
    CHECK(bj.stomp() && bj.state() == BowserJr::State::ShellSpin && bj.hp() == 2, "BowserJr: 1st stomp enters ShellSpin");
    BoomBoom bm(200, 200);
    CHECK(bm.stomp() && bm.state() == BoomBoom::State::SpikedShell && !bm.stompSafe(), "BoomBoom: hides in SpikedShell between stomps");
    DryBowser db(200, 200);
    CHECK(db.fireImmune() && db.hp() == 5, "DryBowser: immune to fire, 5 HP");

    // 3033 Boo, 3035 Monty Mole, 3083 Rex, 3031 Chargin' Chuck
    BooEnemy boo(200, 150);
    boo.tick(100, 150, true); // Mario at 100 facing right (+X) toward Boo at 200
    CHECK(boo.isHiding() && nearf(boo.x(), 200.0f), "Boo: hides and freezes when Mario faces toward it");
    boo.tick(100, 150, false); // Mario faces left (-X) away from Boo
    CHECK(!boo.isHiding() && boo.x() < 200.0f, "Boo: stalks toward Mario when Mario faces away");
    RexEnemy rex(200, 200);
    rex.stomp();
    CHECK(rex.squashedOnce() && nearf(rex.speed(), 1.2f), "Rex: 1st stomp squashes to half height and speeds up to 1.2");
    rex.stomp();
    CHECK(rex.defeated(), "Rex: 2nd stomp defeats Rex");

    // Stage Tiles (Donut 64, Flip 152, On/Off 176/178/183)
    DonutLiftState donut{5, 10};
    for (int i = 0; i < 30; ++i) donut.tick(true);
    CHECK(donut.falling, "DonutBlock: standing for 30 ticks triggers drop");
    FlipBlockState flip{6, 10};
    flip.triggerSpin();
    CHECK(flip.isSpinning(), "FlipBlock: spins for 90 ticks when hit");
    OnOffSystem onOff;
    CHECK(onOff.isTileSolid(178) && !onOff.isTileSolid(183), "OnOff: ON state makes 178 solid and 183 dotted");
    onOff.toggle();
    CHECK(!onOff.isTileSolid(178) && onOff.isTileSolid(183), "OnOff: toggling to OFF flips 178 and 183 solidity");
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

        // Enemy Generator: Bullet Bills from the right edge, at most MaxCount alive.
        v.newLevel("b3gen");
        put(v, "EventObject", {{"Type", 6012}, {"X", 200.0}, {"Y", 100.0}, {"EnemyType", 19}, {"GeneratePosition", 2}, {"Range", 1}, {"MaxCount", 2}});
        v.startPlaytest(60, 208);
        for (int i = 0; i < 120; ++i) v.tick();
        int bills = 0;
        for (const Enemy& e : v.enemies()) bills += e.type() == 3019 && e.state() != Enemy::State::Gone;
        CHECK(v.batch3().generators.size() == 1, "Generator: read from the level");
        CHECK(bills >= 1 && bills <= 2, "Generator: Bullet Bills appear and stay within MaxCount 2");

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

        // Grinder V1 hurts.
        v.newLevel("b3grind");
        put(v, "Enemy", {{"Type", 3027}, {"X", 200.0}, {"Y", 208.0}});
        v.startPlaytest(200, 208);
        LevelViewer::Event ev = LevelViewer::Event::None;
        for (int i = 0; i < 600 && ev == LevelViewer::Event::None; ++i) { v.tick(); ev = v.takeEvent(); }
        CHECK(ev == LevelViewer::Event::Died, "Grinder V1: touching the saw kills small Mario");

        // Yoshi: Mario falls onto him and mounts, Run + Down dismounts.
        auto key = [&](SDL_Keycode k, bool down) {
            SDL_Event e{};
            e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
            e.key.keysym.sym = k;
            v.handleEvent(e);
        };
        auto ticks = [&](int n) { for (int i = 0; i < n; ++i) v.tick(); };
        v.newLevel("b3yoshi");
        put(v, "Vehicle", {{"Type", 8001}, {"X", 200.0}, {"Y", 208.0}});
        v.startPlaytest(200, 150);
        for (int i = 0; i < 90 && v.batch3().yoshiRider < 0; ++i) v.tick();
        CHECK(v.batch3().yoshiRider == 0 && v.batch3().yoshis[0].mounted(), "Yoshi in play: Mario falling onto him mounts");
        ticks(5);
        CHECK(std::fabs(v.batch3().yoshis[0].x() - v.playerX()) < 0.5f && std::fabs(v.batch3().yoshis[0].y() - v.playerY()) < 0.5f,
              "Yoshi in play: Yoshi moves with Mario");
        key(SDLK_x, true); key(SDLK_DOWN, true);
        ticks(2);
        key(SDLK_x, false); key(SDLK_DOWN, false);
        CHECK(v.batch3().yoshiRider < 0 && !v.batch3().yoshis[0].mounted() && v.playerY() < 208.0f - 0.5f,
              "Yoshi in play: Run + Down dismounts with a hop");
        ticks(5);

        // Hurt while mounted: Yoshi runs away, small Mario lives.
        v.newLevel("b3yoshihurt");
        put(v, "Vehicle", {{"Type", 8005}, {"X", 200.0}, {"Y", 208.0}});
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
        put(v, "Vehicle", {{"Type", 8001}, {"X", 200.0}, {"Y", 208.0}});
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
    }
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
}

int main(int argc, char** argv) {
    generator();
    grinderV1();
    loops();
    expandedBatch3();
    if (argc > 1) inGame(std::vector<std::string>(argv + 1, argv + argc));
    std::printf("\n%s (%d failures)\n", failures ? "FAILED" : "all passed", failures);
    return failures ? 1 : 0;
}
