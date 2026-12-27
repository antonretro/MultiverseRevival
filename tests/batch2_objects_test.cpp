// Behaviour checks for "batch 2" objects (Boss Bridge + Axe, Bowser, Bill Blaster, Chain Chomp, Princess, Goal Post, Spring,
// Trampoline, Wall, Water, Pixel Art) against the decomp numbers quoted in each class header.
// Run: build/mvr_batch2_tests [game data folder ...]   (exit code 0 = all passed; the folders add the checks that play the
// objects inside the game: the castle ending, goal post, princess, trampoline / spring, blaster, wall, water, chomp, pixel art)
// MVR_TEST_LEVELS=<folder of .sfmb_map files> adds the embedded-picture checks on real level bytes (online levels carry their
// pixel art in "Texture"; not in git: they are other people's levels).
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <vector>
#include "engine/assets/Codec.h"
#include "engine/assets/Level.h"
#include "engine/assets/LevelWriter.h"
#include "engine/audio/Audio.h"
#include "game/objects/BillBlaster.h"
#include "game/objects/BossBridge.h"
#include "game/objects/Bowser.h"
#include "game/objects/ChainChomp.h"
#include "game/objects/GoalPost.h"
#include "game/objects/MapObjectTiles.h"
#include "game/objects/NonPlayerCharacter.h"
#include "game/objects/PixelArt.h"
#include "game/objects/Princess.h"
#include "game/objects/Spring.h"
#include "game/states/LevelViewer.h"
#include "engine/platform/Screen.h"

using namespace mvr;

static int failures = 0;
#define CHECK(cond, msg)                                                                         \
    do {                                                                                         \
        if (!(cond)) { std::printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } \
        else std::printf("ok:   %s\n", msg);                                                     \
    } while (0)

static bool nearf(float a, float b, float eps = 0.01f) { return std::fabs(a - b) < eps; }

// Flat ground: solid from tile row 13 (y = 208) down.
static TileCollision ground(int tx, int ty) {
    if (tx < 0) return TileCollision::Solid;
    return ty >= 13 ? TileCollision::Solid : TileCollision::None;
}

static void bridgeAxe() {
    BossBridge b(40, 176, 4, true, 1);
    CHECK(b.tileX() == 2 && b.tileY() == 10, "Boss Bridge: x 40 y 176 -> first tile column 2, row 10");
    CHECK(nearf(b.left(), 32) && nearf(b.right(), 96) && nearf(b.top(), 161), "Box x-8 .. x-8+16*Length, y-15 .. y");
    CHECK(nearf(b.chainX(), 40 + 3 * 16) && nearf(b.chainY(), 160), "Chain sits on the last tile, one tile up");
    CHECK(b.tick(0.33f) == false && b.chain(), "Not cutting: nothing happens");
    b.startCut();
    CHECK(b.tick(0.33f) && !b.chain() && b.length() == 4, "Age 0: the chain snaps, no tile yet");
    CHECK(b.pieces().size() == 5, "...into five chain bits");
    std::vector<int> drops;
    for (int t = 1; t < 40; ++t) {
        const int before = b.length();
        b.tick(0.33f);
        if (b.length() < before) drops.push_back(t);
    }
    CHECK(drops.size() == 4 && drops[0] == 4 && drops[1] == 8 && drops[2] == 12 && drops[3] == 16, "A tile goes every 4th tick (ages 4, 8, 12, 16)");
    CHECK(b.empty(), "...until the bridge is empty");
    bool fell = false;
    for (const BossBridge::Piece& p : b.pieces()) fell = fell || p.y > 176;
    CHECK(fell, "Pieces fall");

    BossBridgeAxe a{100, 128};
    CHECK(a.frame(0) == 28 && a.frame(23) == 28 && a.frame(24) == 29 && a.frame(32) == 30 && a.frame(40) == 29 && a.frame(48) == 28, "Axe frames 28 / 29 / 30 / 29 on the clock % 48");
    CHECK(a.touches(94, 120, 106, 128) && !a.touches(120, 120, 130, 128), "Axe box 16 x 16");
}

static void bowser() {
    Bowser w(100, 208, false, false, false, 8, true, 5);
    for (int i = 0; i < 12; ++i) CHECK(!w.hurt(), "Bowser survives a fireball");
    CHECK(w.hp() == 10000 - 12 * 800 && w.flash() == 16, "800 per fireball (2.1's 8 of 100, x100), flashes 16 ticks");
    CHECK(w.hurt() && w.dying(), "The thirteenth fireball kills him");
    Bowser p(100, 208, false, false, true, 8, true, 5);
    int n = 0;
    while (!p.hurt()) ++n;
    CHECK(n == 24, "PowerUp: half damage, twenty-five fireballs");

    // Walking and hopping on the ground (classic).
    Bowser c(100, 208, false, false, false, 8, true, 7);
    float minX = 1e9f, maxX = -1e9f, minY = 1e9f, maxStep = 0, prevX = c.x();
    for (int i = 0; i < 6000; ++i) {
        c.tick(ground, 0.33f, 400);
        minX = std::fmin(minX, c.x());
        maxX = std::fmax(maxX, c.x());
        minY = std::fmin(minY, c.y());
        maxStep = std::fmax(maxStep, std::fabs(c.x() - prevX));
        prevX = c.x();
    }
    std::printf("info: bowser x range %.1f .. %.1f\n", minX, maxX);
    CHECK(nearf(maxStep, 0.4f, 0.001f), "Walks at 0.4");
    CHECK(minX > 100 - 64 - 3 && maxX < 100 + 16 + 6, "Stays between post - 64 and post + 16");
    CHECK(minY < 208 - 20 && minY > 208 - 27, "Classic hop: vy -2.0, gravity 0.08 -> about 25 px high");
    CHECK(c.facing() == 1, "Faces Mario (x <= Mario x faces right)");

    // Breath: starts by chance, flame at age 60, walks on at 120.
    Bowser f(100, 208, true, false, false, 8, true, 9);
    int start = -1, fireAt = -1, endAt = -1, fires = 0;
    bool wasBreath = false;
    for (int i = 0; i < 20000; ++i) {
        const Bowser::Output o = f.tick(ground, 0.33f, 400);
        if (f.breathing() && !wasBreath && start < 0) start = i;
        if (o.fire) { ++fires; if (fireAt < 0) fireAt = i; }
        if (start >= 0 && endAt < 0 && !f.breathing()) endAt = i;
        wasBreath = f.breathing();
    }
    CHECK(fireAt - start == 60, "The flame leaves 60 ticks after the breath starts");
    CHECK(endAt - start == 120, "He walks on after 120 ticks (classic)");
    CHECK(fires > 30 && fires < 120, "Classic: about one breath per 160 + 120 ticks");
    Bowser h(100, 208, false, true, false, 8, true, 3);
    int firstHammer = -1, hammers = 0;
    for (int i = 0; i < 600; ++i) {
        const Bowser::Output o = h.tick(ground, 0.33f, 400);
        if (o.hammer) { ++hammers; if (firstHammer < 0) firstHammer = i + 1; }
    }
    CHECK(firstHammer == 9, "The first hammer leaves when the loop counter reaches 8 (tick 9)");
    CHECK(hammers > 8, "...and he keeps throwing");
    CHECK(nearf(h.handX() - h.x(), -2.0f) || nearf(h.handX() - h.x(), 2.0f), "Hand x -+ 2");
    CHECK(nearf(h.handY(), h.y() - 36), "Hand y - 36");

    BowserFire fire(100, 192, -1, 172);
    for (int i = 0; i < 10; ++i) fire.tick();
    CHECK(nearf(fire.x(), 80) && nearf(fire.y(), 182), "Flame: 2.0 sideways, 1.0 toward its target row");
    for (int i = 0; i < 20; ++i) fire.tick();
    CHECK(nearf(fire.y(), 172), "...and it holds the row");
    CHECK(fire.frame() == 4 || fire.frame() == 5, "Bullet.sprite 4 / 5");
    Bowser g(100, 208, false, false, false, 8, true, 11);
    bool rows[4] = {false, false, false, false};
    for (int i = 0; i < 200; ++i) {
        const float t = g.nextFireTarget();
        for (int k = 0; k < 4; ++k) rows[k] = rows[k] || nearf(t, 208 + 12 - 16.0f * k);
    }
    CHECK(rows[0] && rows[1] && rows[2] && rows[3], "Target rows y + 12, y - 4, y - 20, y - 36");
}

static void blaster() {
    CHECK(BillBlaster::fireId(13) == 3019 && BillBlaster::fireId(0) == -1 && BillBlaster::fireId(7) == 3001 && BillBlaster::fireId(99) == -1, "FireType table: 13 -> 3019, 0 -> none");
    BillBlaster b(120, 208, 3, 13, 10, 100, 5, 1);
    int first = -1, second = -1;
    for (int i = 0; i < 600; ++i) {
        const BillBlaster::Shot s = b.tick(true, false, 0, 50);
        if (s.fired) {
            if (first < 0) {
                first = i;
                CHECK(nearf(s.x, 120) && nearf(s.y, 160 + 14) && s.dir == -1 && s.id == 3019, "Shot: from the centre, 14 px under the top, toward Mario (left), Bullet Bill");
            } else if (second < 0) second = i;
        }
    }
    CHECK(first == 23 && second == 23 + 240, "Fires when age % (Interval * 24) == 23");
    BillBlaster blocked(120, 208, 3, 13, 10, 100, 5, 1);
    int shots = 0;
    for (int i = 0; i < 600; ++i) shots += blocked.tick(true, true, 0, 50).fired;
    CHECK(shots == 0, "A solid tile in front: no shot");
    BillBlaster out(120, 208, 3, 13, 10, 100, 5, 1);
    for (int i = 0; i < 600; ++i) shots += out.tick(false, false, 0, 50).fired;
    CHECK(shots == 0, "Out of range: no shot");
    BillBlaster cap(120, 208, 3, 13, 10, 100, 2, 1);
    for (int i = 0; i < 600; ++i) shots += cap.tick(true, false, 2, 50).fired;
    CHECK(shots == 0, "MaxCount reached: no shot");
    BillBlaster endless(120, 208, 3, 13, 10, 100, -1, 1);
    for (int i = 0; i < 600; ++i) shots += endless.tick(true, false, 99, 500).fired;
    CHECK(shots == 3, "MaxCount -1: no limit");
    {
        const auto fired = [](int maxFire, bool better) {
            BillBlaster l(120, 208, 3, 13, 1, 100, -1, 1);
            l.setOptions(better, maxFire);
            int n = 0;
            for (int i = 0; i < 24 * 20; ++i) n += l.tick(true, false, 0, 500).fired;
            return n;
        };
        CHECK(fired(4, false) == 4 && fired(0, false) == 0, "MaxFireCount: stops after that many shots");
        CHECK(fired(-1, false) == 20 && fired(-2, false) == 20, "MaxFireCount -1 and -2: never stops");
        BillBlaster red(120, 208, 3, 13, 1, 100, 5, 1), gun(120, 208, 3, 7, 1, 100, 5, 1);
        CHECK(std::string(red.fireSound()) == "Cannon" && gun.shotSpeed() == 3.0f, "A plain launcher: Cannon, 3.0");
        red.setOptions(true, -1);
        gun.setOptions(true, -1);
        CHECK(std::string(red.fireSound()) == "CannonHoming" && std::string(gun.fireSound()) == "CannonFast" && gun.shotSpeed() == 4.0f, "BetterProjectile: homing Bills, the rest at 4.0");
        CHECK(BillBlaster::tileId(0, true) == 112 && BillBlaster::tileId(1, true) == 128 && BillBlaster::tileId(2, true) == 144, "BetterProjectile: the red tiles");
        BossBridgeAxe a{100, 100}, small{100, 100, false, 2}, tall{100, 100, false, 1};
        CHECK(a.big(false) && !a.big(true) && !small.big(false) && tall.big(true), "AxeVersion: 0 by pack, 1 big, 2 small");
        CHECK(small.frame(0, false) == 28 && tall.frame(24, true) == 67 && tall.frame(32, true) == 68, "Axe pictures 28.. and 66..");
        CHECK(!small.touches(95, 60, 105, 80, false) && tall.touches(95, 60, 105, 80, true), "The big axe is 46 px tall");
    }
    BillBlaster right(120, 208, 3, 13, 1, 100, 5, 1);
    BillBlaster::Shot s;
    for (int i = 0; i < 30 && !s.fired; ++i) s = right.tick(true, false, 0, 500);
    CHECK(s.fired && s.dir == 1, "Mario to the right: fires right; Interval 1 = every 24 ticks");
    BillBlaster nothing(120, 208, 3, 0, 1, 100, 5, 1);
    int none = 0;
    for (int i = 0; i < 200; ++i) none += nothing.tick(true, false, 0, 500).fired;
    CHECK(none == 0, "FireType 0 fires nothing");
    BillBlaster rare(120, 208, 3, 13, 1, 0, 5, 1);
    int few = 0;
    for (int i = 0; i < 24 * 200; ++i) few += rare.tick(true, false, 0, 500).fired;
    CHECK(few < 20, "Chance 0: rand % 100 <= 0 is about 1 in 100");
    CHECK(BillBlaster::tileId(0) == 119 && BillBlaster::tileId(1) == 135 && BillBlaster::tileId(2) == 151 && BillBlaster::tileId(7) == 151, "Tiles 119 / 135 / 151");
}

static void chomp() {
    ChainChomp c(200, 208, true, false, 3);
    CHECK(nearf(c.anchorX(), 200) && nearf(c.anchorY(), 206), "The chain anchors 2 px above the stake");
    // B6: the plain chomp hops with gravity (vf52: -2.0 on the ground, then 1.0 x stage gravity); the sine bob is the Winged one.
    {
        float top = 208;
        int landings = 0;
        bool wasUp = false;
        for (int k = 1; k <= 60; ++k) {
            c.tick(ground, 0.33f, 60, 200);
            top = std::fmin(top, c.y());
            if (wasUp && c.onGround()) ++landings;
            wasUp = !c.onGround();
        }
        CHECK(top < 204.0f && top > 199.0f && landings >= 3, "B6 Chain Chomp: small -2.0 hops that come back to the ground (vf52)");
        ChainChomp air(200, 120, true, false, 3);  // placed several tiles above the ground
        for (int k = 0; k < 120; ++k) air.tick(ground, 0.33f, 60, 200);
        CHECK(nearf(air.stakeY(), 208) && air.chained() && air.y() > 196.0f && air.y() <= 208.0f,
              "B6 Chain Chomp: a chomp placed in the air drops to the ground with its stake");
        ChainChomp wing(200, 208, true, false, 3, true);
        float expect = 208;
        for (int k = 1; k <= 40; ++k) {
            wing.tick(ground, 0.33f, 60, 200);
            expect += -std::sin(2.0f * k * 3.14159265f / 180.0f) * 0.5f;
        }
        CHECK(nearf(wing.y(), expect, 0.02f), "Winged chomp: vy = -sin(2 deg * age) * 0.5 (vf115)");
    }
    int standTicks = 0, lungeTicks = 0, lunges = 0;
    float maxDist = 0, maxStep = 0, px = c.x(), py = c.y();
    ChainChomp::State prev = c.state();
    for (int i = 0; i < 6000; ++i) {
        c.tick(ground, 0.33f, 232, 200);
        if (c.state() == ChainChomp::State::Stand) ++standTicks;
        if (c.state() == ChainChomp::State::Lunge) ++lungeTicks;
        if (c.state() == ChainChomp::State::Lunge && prev != ChainChomp::State::Lunge) ++lunges;
        prev = c.state();
        maxDist = std::fmax(maxDist, std::hypot(c.x() - c.anchorX(), c.y() - 4 - c.anchorY()));
        if (c.state() == ChainChomp::State::Lunge) maxStep = std::fmax(maxStep, std::fmax(std::fabs(c.x() - px), std::fabs(c.y() - py)));
        px = c.x();
        py = c.y();
    }
    CHECK(lunges > 5, "It keeps lunging");
    CHECK(standTicks == lunges * 36 || standTicks == (lunges + 1) * 36 - 0 || std::abs(standTicks - lunges * 36) <= 36, "Stands 36 ticks before a lunge");
    CHECK(std::abs(lungeTicks - lunges * 24) <= 24, "A lunge lasts 24 ticks");
    CHECK(maxStep <= 4.001f, "Lunge speed is clamped to 4 per axis");
    CHECK(maxDist < 48 + 5 + 4, "The chain stops it about 48 px from the anchor");
    CHECK(c.chained(), "...and never snaps at that reach");
    ChainChomp free(200, 208, false, false, 3);
    for (int i = 0; i < 50; ++i) free.tick(ground, 0.33f, 600, 200);
    CHECK(nearf(free.x(), 250, 0.5f), "Free chomp: walks 1.0 per tick toward Mario");
    free.knockAway(0);
    CHECK(free.dying(), "A star knocks it away");
}

static void goalPrincess() {
    GoalPost g(100, 208);
    g.tick();
    CHECK(nearf(g.offset(), -2), "Goal Post bar starts at the bottom moving up 2 per tick");
    float lo = 0, hi = 0;
    for (int i = 0; i < 400; ++i) {
        g.tick();
        lo = std::fmin(lo, g.offset());
        hi = std::fmax(hi, g.offset());
    }
    CHECK(nearf(lo, -130) && hi <= 2.01f && hi >= 0, "...between -130 (Demo 2.1 turns once past -128) and the bottom");
    {
        // Every tick the same 2 px step (no stall at either end), and the drawn bar glides between ticks (ours).
        GoalPost m(100, 208);
        bool even = true;
        for (int i = 0; i < 300; ++i) {
            m.savePrev();
            const float before = m.offset();
            m.tick();
            even = even && nearf(std::fabs(m.offset() - before), 2);
            if (i == 10) {
                CHECK(nearf(m.drawOffset(0.0), before) && nearf(m.drawOffset(1.0), m.offset()) &&
                          nearf(m.drawOffset(0.5), (before + m.offset()) / 2),
                      "Goal Post: the drawn bar is between its last two ticks at the frame's alpha");
            }
        }
        CHECK(even, "Goal Post: the bar moves exactly 2 px every tick, turning without a held frame");
        m.savePrev();
        CHECK(nearf(m.drawOffset(0.3), m.offset()), "Goal Post: a tick it did not move draws still (no jitter)");
    }
    GoalPost s(100, 208);
    GoalPost s2(100, 208);
    for (int i = 0; i < 32; ++i) s.tick();
    CHECK(s.score() == 4400, "Offset -64 scores int(100 * 64 / 144) * 100 = 4400");
    for (int i = 0; i < 64; ++i) s2.tick();
    CHECK(s2.score() == 8800, "Offset -128 scores 8800");
    CHECK(s2.touch(20, 70, 30, 90) == false, "Out of the posts' reach: no touch");
    CHECK(s2.touch(96, 70, 106, 90) == true && s2.hit() && !s2.touch(96, 70, 106, 90), "Mario meets the bar strip: touch once");
    Princess p{100, 208};
    CHECK(p.touches(96, 190, 104, 208) && !p.touches(130, 190, 140, 208), "Princess box 16 x 24");
    CHECK(p.frame() == 33, "without IsReal it is a Toad who waits");
    p.isReal = true;
    CHECK(p.frame() == 34, "IsReal: the princess herself");
    p.isReal = false;
    CHECK(p.facesLeft(50) && !p.facesLeft(150) && p.frame() == 33, "Faces Mario, frame 33");
}

static void springs() {
    Spring t(Spring::Kind::Trampoline, 100, 208);
    CHECK(nearf(t.height(), 32) && t.frame() == 16, "Trampoline: 32 tall, frame 16");
    CHECK(!t.tick(true) && t.squashing(), "A rider starts the squash");
    CHECK(nearf(t.height(), 32) && t.frame() == 17, "Age 0: 32 tall, frame 17");
    int launchAt = -1;
    float h6 = 0;
    for (int i = 1; i < 20 && launchAt < 0; ++i) {
        if (t.tick(false)) launchAt = i;
        else if (i == 6) h6 = t.height();
    }
    CHECK(launchAt == 7, "Launch when the squash reaches age 7");
    CHECK(nearf(h6, 32 - 12), "Height 32 - 2 * age");
    CHECK(nearf(t.height(), 24) && t.frame() == 17, "Recovery: 24 tall for 4 ticks");
    for (int i = 0; i < 8; ++i) t.tick(true);
    CHECK(!t.squashing() && nearf(t.height(), 32), "...then rests again");
    Spring s(Spring::Kind::Spring, 100, 208);
    CHECK(nearf(s.height(), 16) && s.frame() == 19, "Spring: 16 tall, frame 19");
    s.tick(true);
    const float hs[8] = {15, 14, 13, 12, 11, 12, 13, 14};
    bool ok = nearf(s.height(), hs[0]);
    for (int i = 1; i < 7; ++i) { s.tick(false); ok = ok && nearf(s.height(), hs[i]); }
    CHECK(ok, "Spring squash heights 16 - (age + 1) then age + 7");
    CHECK(Spring::kLaunch == -7.4f && Spring::kLaunchHeld == -10.7f && Spring::kLift == 6.0f, "Launch -7.4 / -10.7, lift 6");
}

static void pixelArt() {
    const uint8_t px[16] = {255, 0, 255, 255, 1, 2, 3, 255, 4, 5, 6, 255, 7, 8, 9, 255};
    nlohmann::json tex = nlohmann::json::array();
    tex.push_back({{"ID", "Dot"}, {"Width", 2}, {"Height", 2}, {"DataType", "ZippedBase64"},
                   {"Data", codec::base64Encode(codec::zlibDeflate(std::vector<uint8_t>(px, px + 16)))}});
    tex.push_back({{"ID", "Broken"}, {"Width", 2}, {"Height", 2}, {"DataType", "ZippedBase64"}, {"Data", "nonsense"}});
    tex.push_back({{"ID", "Short"}, {"Width", 8}, {"Height", 8}, {"DataType", "ZippedBase64"},
                   {"Data", codec::base64Encode(codec::zlibDeflate(std::vector<uint8_t>(px, px + 16)))}});
    const auto imgs = loadPixelArtImages(tex);
    CHECK(imgs.size() == 1 && imgs[0].id == "Dot" && imgs[0].rgba.size() == 16 && imgs[0].rgba[0] == 4 && imgs[0].rgba[8] == 255 && imgs[0].rgba[13] == 2, "RGBA rows decoded bottom-up -> top-down; broken and short pictures skipped");
    PixelArt a(0, 0, "Dot", true, 50, 1, false, false, 0, 4);
    CHECK(a.drawScale() == 1, "A stored Scale of 1 draws at 1 (v7.8 attachable clamp 1..16; Grassy Green Plains trunks are 16 px)");
    CHECK(PixelArt(0, 0, "x", true, 100, 0, false, false, 0, 4).drawScale() == 1 &&
          PixelArt(0, 0, "x", true, 100, -3, false, false, 0, 4).drawScale() == 1, "Scale 0 / negative draws at 1");
    CHECK(PixelArt::firstId("treebush1") == "treebush1" && PixelArt::firstId(" a , b,c") == "a" && PixelArt::firstId(",x").empty(),
          "6040 PixelArtID: the first ID of a comma list (2.1 list mode 0)");
    CHECK(PixelArt(0, 0, "x", true, 100, 40, false, false, 0, 4).drawScale() == 16, "Scale is clamped to 16");
    CHECK(a.alpha() == 127, "Opacity 50 -> alpha 127");
    CHECK(PixelArt(0, 0, "x", true, 100, 3, false, false, 0, 4).alpha() == 255, "Opacity 100 -> opaque");
    PixelArt blink(0, 0, "Dot", false, 100, 2, false, false, 0, 3);
    int hidden = 0;
    for (int i = 0; i < 64; ++i) { blink.tick(500, 500, 2); hidden += !blink.visible(); }
    CHECK(hidden == 32, "Behavior 3 blinks: 16 ticks hidden, 16 shown");
    PixelArt near(100, 100, "Dot", false, 100, 2, false, false, 0, 2);
    near.tick(500, 500, 2);
    CHECK(near.visible(), "Behavior 2: far away it stays");
    near.tick(104, 104, 2);
    CHECK(!near.visible() && near.gone(), "Behavior 2: Mario within 32 px, it breaks");
    PixelArt tall(100, 160, "Tall", true, 100, 3, false, false, 0, 2, 40);
    CHECK(tall.centreY(32) == 112, "6040: lighting and proximity use the scaled picture centre above the anchor");
    tall.tick(124, 208, 32);
    CHECK(tall.visible(), "6040: approaching empty space below the art does not break it");
    tall.tick(100, 112, 32);
    CHECK(tall.gone(), "6040: the visible centre triggers a break");
    Batch2State pictures;
    pictures.setImages({{"A", 8, 32, {}}, {"B", 16, 16, {}}, {"A", 4, 8, {}}});
    CHECK(pictures.imageIndex("A") == 0 && pictures.imageIndex("B") == 1 && !pictures.imageFor("C"),
          "6040: the first matching picture wins and missing IDs stay missing");
    pictures.setImages({{"C", 2, 4, {}}});
    CHECK(!pictures.imageFor("A") && pictures.imageIndex("C") == 0 && pictures.maxImageHeight == 4 &&
          pictures.maxImageWidth == 2 && pictures.artTextures.size() == 1, "6040: editor replacement rebuilds indices and bounds");
    pictures.reset();
    CHECK(!pictures.imageFor("C") && pictures.maxImageHeight == 0, "6040: resetting a level forgets its pictures");
    PixelArt plain(100, 100, "Dot", false, 100, 2, false, false, 0, 4);
    plain.tick(104, 104, 2);
    CHECK(plain.visible(), "Behavior 4 stays whatever happens");
}

static void mapTiles() {
    auto tileAt = [](int, int ty) { return ty >= 13 ? 1 : 0; };
    const auto wall = wallCells(5, -3, 2);
    int top = 0, body = 0;
    bool anySolid = false;
    for (const MapCell& c : wall) { top += c.tile == 113; body += c.tile == 114; anySolid = anySolid || c.solid; }
    CHECK(wall.size() == 26 && top == 2 && body == 24 && !anySolid, "Wall: Width x 13, a castle-head row (113) over castle bricks (114), passable scenery");
    const auto shortWall = wallCells(10, 10, 3, 2);
    CHECK(shortWall.size() == 6 && shortWall[2].tile == 113 && shortWall.back().tile == 114 &&
          shortWall.back().tx == 12 && shortWall.back().ty == 11, "Skewer Sanctum wall ends at row 11");
    const auto fill = wallCells(0, 0, 1, 1, true);
    CHECK(fill.size() == 1 && fill.front().tile == 114 && !fill.front().solid, "Body-only wall has no head");
    std::vector<MapCell> cells;
    const WaterRect z = waterCells(4, 5, tileAt, cells);
    int tops = 0, bodies = 0;
    for (const MapCell& c : cells) { tops += c.tile == 85; bodies += c.tile == 101; }
    CHECK(cells.size() == 16 * 8 && tops == 16 && bodies == 112, "Water: 16 wide (the cap), 8 tall (down to the ground), 85 over 101");
    CHECK(nearf(z.left, 64) && nearf(z.top, 88) && nearf(z.right, 320) && nearf(z.bottom, 208), "Swim zone: y + 8 down to the floor");
    CHECK(z.contains(100, 100) && !z.contains(100, 80) && !z.contains(330, 100), "Zone test");
    std::vector<MapCell> none;
    auto walls = [](int tx, int ty) { return tx == 9 ? 1 : (ty >= 13 ? 1 : 0); };
    waterCells(4, 5, walls, none);
    CHECK(none.size() == 5 * 8, "A solid column stops the width scan");
    CHECK(blasterLength(10, 10, -1, tileAt) == 3 && blasterLength(10, 10, 2, tileAt) == 3 && blasterLength(10, 10, 0, tileAt) == 1, "Blaster length 1 + Height; -1 runs down to the first tile");
    const auto stack = blasterCells(10, 10, 3);
    CHECK(stack.size() == 3 && stack[0].tile == 119 && stack[1].tile == 135 && stack[2].tile == 151 && stack[2].ty == 12, "Blaster cells 119 / 135 / 151");

    // 1024 Poison Water and 1025 Lava: the same size scan as Water, their own top / body tiles.
    std::vector<MapCell> poison;
    const WaterRect pz = liquidCells(4, 5, tileAt, poison, kPoisonTop, kPoisonBody);
    int pt = 0, pb = 0;
    for (const MapCell& c : poison) { pt += c.tile == 82; pb += c.tile == 98; }
    CHECK(poison.size() == 16 * 8 && pt == 16 && pb == 112, "Poison Water: 16 x 8, 0x52 over 0x62");
    CHECK(nearf(pz.top, 88) && nearf(pz.bottom, 208), "Poison Water: its hurt / swim zone starts at y + 8");
    std::vector<MapCell> lavaCells;
    liquidCells(4, 5, tileAt, lavaCells, kLavaTop, kLavaBody);
    int lt = 0, lb = 0;
    for (const MapCell& c : lavaCells) { lt += c.tile == 83; lb += c.tile == 99; }
    CHECK(lavaCells.size() == 16 * 8 && lt == 16 && lb == 112, "Lava: 16 x 8, 0x53 over 0x63");

    // 1014 River: body cells that already hold a tile are left alone (vfunction4 param 2); the top row is always written.
    auto riverTiles = [](int tx, int ty) {
        if (ty >= 13) return 1;
        if (ty == 6 && tx == 5) return 85;  // already a water-top cell: the scan allows it, the body pass leaves it
        return 0;
    };
    std::vector<MapCell> river;
    riverCells(4, 5, riverTiles, river);
    int riverTop = 0, riverBody = 0;
    bool written = false;
    for (const MapCell& c : river) {
        riverTop += c.tile == 85;
        riverBody += c.tile == 101;
        if (c.tx == 5 && c.ty == 6) written = true;
    }
    CHECK(river.size() == 16 * 8 - 1 && riverTop == 16 && riverBody == 111 && !written,
          "River: only empty body cells are filled (a cell already holding 85 is left alone)");
}

// --- Inside the game: a blank level (ground top at y = 208), objects added through the level data ---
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

static void put(LevelViewer& v, const char* group, nlohmann::json o) {
    nlohmann::json& list = v.levelData()[group];
    if (!list.is_array()) list = nlohmann::json::array();
    list.push_back(std::move(o));
    v.objectsChanged();
}

static void inGame(const std::vector<std::string>& dirs) {
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("batch 2 test", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    {
        LevelViewer v(r, dirs);
        v.setStopAtGoal(true);

        // The castle ending: axe -> chain snaps -> tiles drop -> Bowser falls -> jingle -> stage clear.
        v.newLevel("b2castle");
        put(v, "EventObject", {{"Type", 6005}, {"X", 200.0}, {"Y", 160.0}, {"Length", 3}, {"Chain", true}});
        put(v, "EventObject", {{"Type", 6006}, {"X", 264.0}, {"Y", 160.0}});
        put(v, "Enemy", {{"Type", 3008}, {"X", 216.0}, {"Y", 144.0}, {"CanFire", false}, {"CanThrowHammer", false}, {"PowerUp", false}, {"RealType", 8}, {"Winged", false}});
        v.startPlaytest(120, 208);
        play(v, 60);  // Bowser stands on the bridge
        const float bowserY = v.batch2().bowsers.empty() ? 0 : v.batch2().bowsers[0].y();
        CHECK(std::fabs(bowserY - 144) < 0.5f, "Bowser stands on the bridge (top y 144)");
        v.startPlaytest(264, 160);
        play(v, 2);
        CHECK(v.batch2().seq == Batch2State::Seq::Cut && !v.batch2().bridges[0].chain(), "Cut: the chain has snapped");
        const float mx = v.playerX();
        play(v, 30);
        CHECK(v.batch2().bridges[0].empty() && v.batch2().emptyAnnounced, "Cut: the bridge is empty after 4 ticks a tile");
        CHECK(std::fabs(v.playerX() - mx) < 0.01f, "Mario stands still during the cut");
        play(v, 60);
        CHECK(v.batch2().bowsers.empty() || v.batch2().bowsers[0].y() > 150, "Bowser fell with the bridge");
        play(v, 20);
        CHECK(v.batch2().walk && v.batch2().keepJingle, "64 ticks after the bridge is gone the castle jingle plays and Mario walks on");
        LevelViewer::Event ev = LevelViewer::Event::None;
        for (int i = 0; i < 1000 && ev == LevelViewer::Event::None; ++i) { v.tick(); ev = v.takeEvent(); }
        CHECK(ev == LevelViewer::Event::Cleared, "...and the stage clears 600 ticks later");

        // An axe taken in the air beside its ledge: he hangs there until the jingle and then gets onto the ledge, he does not fall into
        // the pit the bridge leaves (Classic 7-4).
        v.newLevel("b2axeair");
        std::vector<std::array<int, 3>> pit;
        for (int x = 8; x <= 14; ++x)
            for (int y = 13; y < 16; ++y) pit.push_back({x, y, 0});
        for (int y = 9; y < 13; ++y) pit.push_back({15, y, 1});
        v.editTiles(pit);
        put(v, "EventObject", {{"Type", 6005}, {"X", 136.0}, {"Y", 176.0}, {"Length", 7}, {"Chain", true}});
        put(v, "EventObject", {{"Type", 6006}, {"X", 248.0}, {"Y", 144.0}, {"AxeVersion", 2}});
        v.startPlaytest(234, 126);
        int falls = 0;
        for (int i = 0; i < 300; ++i) { v.tick(); falls = std::max(falls, static_cast<int>(v.playerY())); }
        CHECK(v.batch2().walk && falls <= 210, "axe taken in the air: he lands on the ledge, not in the lava");

        // Whoever waits past the axe says thanks. In a Classic level the camera stop goes on with him; elsewhere it stays.
        for (const bool classic : {true, false}) {
            const std::filesystem::path dir = std::filesystem::temp_directory_path() / "mvr_castle_end" / "Resources" / "Map" / (classic ? "Classic" : "Other");
            std::filesystem::create_directories(dir);
            v.newLevel("b2castle");
            put(v, "MapObject", {{"Type", 1011}, {"X", 31}, {"Y", 8}});
            put(v, "EventObject", {{"Type", 6005}, {"X", 360.0}, {"Y", 176.0}, {"Length", 7}, {"Chain", true}});
            put(v, "EventObject", {{"Type", 6006}, {"X", 488.0}, {"Y", 208.0}});
            put(v, "EventObject", {{"Type", 6007}, {"X", 680.0}, {"Y", 208.0}, {"IsReal", false}, {"ThankWord", "Thank you Mario!"}});
            const std::filesystem::path file = dir / "1-4.sfmb_map";
            Level saved = v.level();
            saved.raw = v.levelData();
            saveLevel(saved, file.string());
            CHECK(v.openLevel(v.addLevelFile(file.string())), "the castle opens");
            v.startPlaytest(470, 208);
            PlayerInput right;
            right.right = true;
            v.setTestInput(right);
            for (int i = 0; i < 30 && v.batch2().seq == Batch2State::Seq::None; ++i) v.tick();
            v.setTestInput({});
            CHECK(v.batch2().seq == Batch2State::Seq::Cut, "he takes the axe");
            int t = 0;
            bool inView = true;
            for (; t < 900 && v.batch2().seq == Batch2State::Seq::Cut; ++t) {
                v.tick();
                inView &= v.playerX() + v.player().halfWidth() <= v.cameraX() + screenLayout().worldW;
            }
            CHECK(v.batch2().seq == Batch2State::Seq::Rescue && v.batch2().thanks == "Thank you Mario!", "he walks to who waits there: thank you");
            CHECK(inView == classic, "Classic: the view goes with him; elsewhere the stop holds");
            LevelViewer::Event done = LevelViewer::Event::None;
            for (int i = 0; i < 3000 && done == LevelViewer::Event::None; ++i) { v.tick(); done = v.takeEvent(); }
            CHECK(done == LevelViewer::Event::Cleared, "then the stage clears");
            CHECK(v.playerX() + v.player().halfWidth() < 676.0f, "and he stopped beside who waits there, not inside");
        }

        // N-16: Demo 2.1's bridge box top is y - 15 (FUN_004da490 [C]), a pixel lower than its tile row: feet half a pixel
        // into the bridge's row still get onto it (CandyNights 1-1's stairs: a 79.5 px jump onto a bridge 80 px up). A plain
        // tile at the same height stays a wall.
        v.newLevel("b2bridgetop");
        put(v, "EventObject", {{"Type", 6005}, {"X", 216.0}, {"Y", 144.0}, {"Length", 2}, {"Chain", false}});  // x 208 .. 240, top 128
        v.startPlaytest(203, 128.5f);
        key(v, SDLK_RIGHT, true);
        play(v, 30);
        key(v, SDLK_RIGHT, false);
        std::printf("      bridge top: feet (%.2f, %.2f)\n", v.playerX(), v.playerY());
        CHECK(std::fabs(v.playerY() - 128) < 0.01f && v.playerX() > 208, "Bridge: feet 0.5 px below its top still get onto it (box top y - 15)");
        v.newLevel("b2tiletop");
        v.startPlaytest(203, 128.5f);
        v.setTileForTests(13, 8, 0x0E);  // after the start (it rebuilds the tiles)
        v.setTileForTests(14, 8, 0x0E);
        key(v, SDLK_RIGHT, true);
        play(v, 12);
        key(v, SDLK_RIGHT, false);
        CHECK(v.playerY() > 129, "...a solid tile at the same height is still a wall");

        // N-16, CandyNights 1-1's stairs: floor top y 208, a Boss Bridge foot 80 px up (top 128), as in the level. Full running
        // jumps from the floor, the jump pressed at every pixel of a 160 px run-up window: the highest feet reached and whether
        // any lands on the bridge. Apex above 128 (feet < 128) would land on the tile alone; the decomp box (top + 1) catches
        // an apex in 128..129.
        {
            float bestApex = 1e9f;
            int landed = 0, tries = 0;
            for (int jumpAt = 0; jumpAt < 160; jumpAt += 2) {
                v.newLevel("b2stairs");
                put(v, "EventObject", {{"Type", 6005}, {"X", 488.0}, {"Y", 144.0}, {"Length", 2}, {"Chain", false}});  // x 480 .. 512
                v.startPlaytest(40, 208);
                for (int c = 0; c < 40; ++c) v.setTileForTests(c, 13, 0x0E);  // the floor, row 13 (top 208), after the start
                key(v, SDLK_x, true);
                key(v, SDLK_RIGHT, true);
                bool jumped = false, onBridge = false;
                float apex = 1e9f;
                for (int t = 0; t < 400 && !onBridge; ++t) {
                    if (!jumped && v.playerX() >= 260 + jumpAt) { key(v, SDLK_z, true); jumped = true; }
                    play(v, 1);
                    if (jumped) apex = std::min(apex, v.playerY());
                    if (jumped && std::fabs(v.playerY() - 128) < 0.01f && v.playerX() > 480 && v.playerX() < 512) onBridge = true;
                    if (jumped && v.playerY() >= 208 && v.playerX() > 300 + jumpAt) break;  // back on the floor
                }
                key(v, SDLK_z, false);
                key(v, SDLK_RIGHT, false);
                key(v, SDLK_x, false);
                ++tries;
                if (onBridge) ++landed;
                bestApex = std::min(bestApex, apex);
            }
            std::printf("      stairs jump: best apex feet %.2f (floor 208 -> %.2f px up), %d of %d run-ups land on the 80 px bridge\n",
                        bestApex, 208 - bestApex, landed, tries);
            CHECK(landed > 0, "N-16: a full running jump lands on a Boss Bridge 80 px up (CandyNights 1-1 stairs)");
        }

        // N-25 Always run: holding only Right (a TV remote's d-pad), Mario reaches running speed; off, he stays at walking speed.
        {
            float top[2] = {0, 0};
            for (int on = 0; on < 2; ++on) {
                v.newLevel("b2alwaysrun");
                v.setAlwaysRun(on == 1);
                v.startPlaytest(40, 208);
                for (int c = 0; c < 60; ++c) v.setTileForTests(c, 13, 0x0E);  // a long floor (row 13, top 208), after the start
                key(v, SDLK_RIGHT, true);
                for (int t = 0; t < 150; ++t) { play(v, 1); top[on] = std::max(top[on], v.playerVx()); }
                key(v, SDLK_RIGHT, false);
            }
            v.setAlwaysRun(false);
            std::printf("      always run: top speed off %.2f, on %.2f px/tick\n", top[0], top[1]);
            CHECK(top[1] > top[0] + 0.5f, "N-25: Always run reaches running speed with only Right held");
        }

        // Goal Post: the bar scores by height, then the remaining time turns into points (50 a unit, a unit a tick, decomp
        // GameStateHitGoalPost::vfunction4), then the stage ends.
        v.newLevel("b2post");
        put(v, "EventObject", {{"Type", 6029}, {"X", 200.0}, {"Y", 208.0}});
        put(v, "Enemy", {{"Type", 3001}, {"X", 300.0}, {"Y", 208.0}});
        v.startPlaytest(200, 208);
        play(v, 3);
        CHECK(v.batch2().seq == Batch2State::Seq::PostHit && v.score() >= 100, "Goal Post: the bar scores on contact");
        CHECK(!v.enemies().empty() && v.enemies()[0].state() == Enemy::State::Gone && v.scoreFxCount() >= 1,
              "Goal Post: the Goomba in play pops away with its points (FUN_005ca270 [C]) instead of freezing in place (Beta 6 #15)");
        CHECK(v.batch2().goalPosts[0].hit() && v.batch2().walk, "Goal Post: the tape is taken (no longer drawn) and Mario walks on (2.1 @00639f10 [C])");
        CHECK(Audio::get().bgm() == "HitGoalPost", "Goal Post: the HitGoalPost jingle plays");
        {
            const float hitX = v.playerX();
            play(v, 60);
            CHECK(v.playerX() > hitX + 30, "Goal Post: Mario walks right after the tape instead of standing frozen (Beta 6 #15)");
            CHECK(Audio::get().bgm() == "HitGoalPost", "Goal Post: the stage music does not come back while the jingle runs (Beta 6 #15)");
        }
        ev = LevelViewer::Event::None;
        for (int i = 0; i < 1400 && ev == LevelViewer::Event::None; ++i) { v.tick(); ev = v.takeEvent(); }
        CHECK(ev == LevelViewer::Event::Cleared, "...and the stage clears");
        CHECK(v.score() > 10000, "...after the remaining time was counted into the score (the goal post time bonus)");

        // Princess: thanks, then the stage clears.
        v.newLevel("b2princess");
        put(v, "EventObject", {{"Type", 6007}, {"X", 200.0}, {"Y", 208.0}, {"IsReal", true}, {"ThankWord", "Thank you!"}});
        v.startPlaytest(196, 208);
        play(v, 3);
        CHECK(v.batch2().seq == Batch2State::Seq::Rescue && v.batch2().thanks == "Thank you!", "Princess: touching her starts the rescue");
        ev = LevelViewer::Event::None;
        for (int i = 0; i < 1400 && ev == LevelViewer::Event::None; ++i) { v.tick(); ev = v.takeEvent(); }
        CHECK(ev == LevelViewer::Event::Cleared, "...and the stage clears");
        CHECK(v.score() > 10000, "...after the remaining time was counted into the score (the princess rescue time bonus)");

        // No ThankWord: the original's own words, first the thanks, 128 ticks later the rest, and then the stage clears.
        for (const bool real : {false, true}) {
            v.newLevel("b2princess2");
            put(v, "EventObject", {{"Type", 6007}, {"X", 200.0}, {"Y", 208.0}, {"IsReal", real}});
            v.startPlaytest(196, 208);
            play(v, 3);
            CHECK(v.batch2().seq == Batch2State::Seq::Rescue && v.batch2().thanks.empty(), "Princess without words of her own");
            int first = -1, ticks = 3;  // the words may have begun in these three
            ev = LevelViewer::Event::None;
            if (v.batch2().wordTicks() >= 0) first = 3 - v.batch2().wordTicks();
            for (; ticks < 3000 && v.batch2().seq == Batch2State::Seq::Rescue; ++ticks) {
                v.tick();
                if (first < 0 && v.batch2().wordTicks() >= 0) first = ticks;
            }
            CHECK(first >= 0 && first <= 256, "the words begin once the view is there, 255 ticks at most");
            CHECK(ticks - first >= (real ? rescuewords::kRealEnd : rescuewords::kToadEnd), "they stay long enough to read");
            for (int i = 0; i < 1400 && ev == LevelViewer::Event::None; ++i) { v.tick(); ev = v.takeEvent(); }
            CHECK(ev == LevelViewer::Event::Cleared, "...and the stage clears");
        }

        // Trampoline and Spring: land on top, squash, launch.
        for (int jump = 0; jump < 2; ++jump) {
            v.newLevel("b2tramp");
            put(v, "EventObject", {{"Type", 6008}, {"X", 200.0}, {"Y", 208.0}});
            v.startPlaytest(200, 100);
            if (jump) key(v, SDLK_z, true);
            float minY = 1e9f;
            bool squashed = false;
            for (int i = 0; i < 200; ++i) {
                v.tick();
                squashed = squashed || v.batch2().springs[0].squashing();
                if (i > 40) minY = std::fmin(minY, v.playerY());
            }
            key(v, SDLK_z, false);
            if (!jump) {
                CHECK(squashed, "Trampoline: Mario landing on it squashes it");
                CHECK(minY < 176 - 60, "Trampoline: launched about 7.4 high");
            } else {
                CHECK(minY < 176 - 120, "Trampoline: holding jump launches him much higher (-10.7)");
            }
        }
        v.newLevel("b2spring");
        put(v, "EventObject", {{"Type", 6017}, {"X", 200.0}, {"Y", 208.0}, {"IsHorizontal", false}});
        v.startPlaytest(200, 140);
        float minY = 1e9f;
        for (int i = 0; i < 200; ++i) {
            v.tick();
            if (i > 40) minY = std::fmin(minY, v.playerY());
        }
        CHECK(minY < 192 - 60, "Spring: throws Mario up");

        // Bill Blaster: a stack of cannon tiles that fires a Bullet Bill toward Mario and is solid. Since Beta 5.2 (#54) it has
        // gravity: placed 2 tiles over the floor (floor top y 176) it falls and rests with its top at 160.
        v.newLevel("b2blaster");
        put(v, "MapObject", {{"Type", 1018}, {"X", 20}, {"Y", 8}});
        v.startPlaytest(100, 208);
        play(v, 30);
        int bills = 0;
        float vx = 0, by = 0;
        for (const Enemy& e : v.enemies())
            if (e.kind() == Enemy::Kind::BulletBill) { ++bills; vx = e.vx(); by = e.y(); }
        CHECK(bills == 1 && std::fabs(vx + 2.0f) < 0.001f && std::fabs(by - 174) < 0.5f, "Blaster: it falls onto the floor; a Bullet Bill flies left at 2.0 from 14 px under its top");
        v.startPlaytest(328, 100);
        play(v, 60);
        CHECK(std::fabs(v.playerY() - 160) < 0.5f, "Blaster: its top is solid (Mario stands on it at 160)");

        // Wall: 13 rows of castle brick, PASSABLE scenery (decomp: tiles 0x71 / 0x72 are not solid). Mario falls through it.
        v.newLevel("b2wall");
        put(v, "MapObject", {{"Type", 1020}, {"X", 10}, {"Y", 5}, {"Width", 3}});
        v.startPlaytest(176, 40);
        play(v, 60);
        CHECK(v.playerY() > 81.0f, "Wall: Mario falls through it (scenery, not a solid block)");

        // Water: a pool you swim in.
        v.newLevel("b2water");
        put(v, "MapObject", {{"Type", 1023}, {"X", 6}, {"Y", 6}});
        CHECK(v.batch2().water.size() == 1 && std::fabs(v.batch2().water[0].top - 104) < 0.01f, "Water: one pool, swim zone from y + 8");
        v.startPlaytest(130, 150);
        play(v, 3);
        CHECK(v.playerInWater(), "Water: Mario inside the pool swims");
        v.startPlaytest(30, 150);
        play(v, 3);
        CHECK(!v.playerInWater(), "Water: outside it he does not");

        // Chain Chomp: the chain keeps it from a far Mario; a near one is bitten.
        v.newLevel("b2chomp");
        put(v, "Enemy", {{"Type", 3021}, {"X", 200.0}, {"Y", 208.0}, {"ChainedToStake", true}});
        v.startPlaytest(330, 208);
        LevelViewer::Event e2 = LevelViewer::Event::None;
        for (int i = 0; i < 1500 && e2 == LevelViewer::Event::None; ++i) { v.tick(); e2 = v.takeEvent(); }
        CHECK(e2 == LevelViewer::Event::None, "Chain Chomp: a Mario 130 px away is out of reach");
        v.startPlaytest(235, 208);
        e2 = LevelViewer::Event::None;
        for (int i = 0; i < 1500 && e2 == LevelViewer::Event::None; ++i) { v.tick(); e2 = v.takeEvent(); }
        CHECK(e2 == LevelViewer::Event::Died, "Chain Chomp: a Mario within its reach is bitten");

        // Bowser breathes fire and burns Mario.
        v.newLevel("b2bowser");
        put(v, "Enemy", {{"Type", 3008}, {"X", 200.0}, {"Y", 208.0}, {"CanFire", true}, {"CanThrowHammer", false}, {"PowerUp", false}, {"RealType", 8}});
        v.startPlaytest(140, 208);
        size_t maxFlames = 0;
        e2 = LevelViewer::Event::None;
        for (int i = 0; i < 3000 && e2 == LevelViewer::Event::None; ++i) {
            v.tick();
            maxFlames = std::max(maxFlames, v.batch2().flames.size());
            e2 = v.takeEvent();
        }
        CHECK(maxFlames > 0, "Bowser: breathes a flame");
        CHECK(e2 == LevelViewer::Event::Died, "Bowser: the flame (or he) kills small Mario");

        // Pixel Art: the level's own picture on screen.
        v.newLevel("b2art");
        const uint8_t magenta[16] = {255, 0, 255, 255, 255, 0, 255, 255, 255, 0, 255, 255, 255, 0, 255, 255};
        v.levelData()["Texture"] = nlohmann::json::array({{{"ID", "Dot"}, {"Width", 2}, {"Height", 2}, {"DataType", "ZippedBase64"},
                                                          {"Data", codec::base64Encode(codec::zlibDeflate(std::vector<uint8_t>(magenta, magenta + 16)))}}});
        put(v, "EventObject", {{"Type", 6040}, {"X", 16.0}, {"Y", 16.0}, {"PixelArtID", "Dot"}, {"IsFront", true}, {"Opacity", 100}, {"Scale", 4}, {"Behavior", 4}});
        v.startPlaytest(60, 208);
        play(v, 3);
        CHECK(v.batch2().arts.size() == 1 && v.batch2().images.size() == 1, "Pixel Art: the picture and its placement are read");
        SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 416, 240);
        SDL_SetRenderTarget(r, target);
        v.render(1.0);
        Uint32 pixel[2] = {0, 0};
        SDL_Rect inside{16, 12, 1, 1}, outside{120, 20, 1, 1};
        SDL_RenderReadPixels(r, &inside, SDL_PIXELFORMAT_ARGB8888, &pixel[0], 4);
        SDL_RenderReadPixels(r, &outside, SDL_PIXELFORMAT_ARGB8888, &pixel[1], 4);
        SDL_SetRenderTarget(r, nullptr);
        SDL_DestroyTexture(target);
        std::printf("info: tex %p seq %d\n", static_cast<void*>(v.batch2().artTextures.empty() ? nullptr : v.batch2().artTextures[0]), static_cast<int>(v.batch2().seq));
        std::printf("info: pixels %06x %06x\n", pixel[0] & 0xFFFFFF, pixel[1] & 0xFFFFFF);
        CHECK((pixel[0] & 0xFFFFFF) == 0xFF00FF, "Pixel Art: drawn bottom-center at its place, 4 x the picture (magenta at 16, 12)");
        CHECK((pixel[1] & 0xFFFFFF) != 0xFF00FF, "...and nowhere else");
    }
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
}

// Every embedded picture of real online levels: decodes to Width x Height RGBA, is flipped to top-down rows, and survives a
// re-encode (zlib + base64) unchanged; and every picture ID the objects name is found or counted as missing.
static void realLevelPictures() {
    const char* dir = std::getenv("MVR_TEST_LEVELS");
    if (!dir || !*dir) { std::printf("skip: MVR_TEST_LEVELS not set (real level picture checks)\n"); return; }
    int files = 0, pictures = 0, bad = 0, roundTrips = 0, flipped = 0, refs = 0, found = 0;
    bool creeper = false;
    std::error_code ec;
    for (const auto& e : std::filesystem::directory_iterator(dir, ec)) {
        if (e.path().extension() != ".sfmb_map") continue;
        Level lv;
        try { lv = loadLevel(e.path().string()); } catch (...) { ++bad; continue; }
        ++files;
        const nlohmann::json& tex = lv.raw.contains("Texture") ? lv.raw["Texture"] : nlohmann::json::array();
        const auto images = loadPixelArtImages(tex);
        std::set<std::string> ids;
        for (const auto& im : images) ids.insert(im.id);
        for (const auto& t : tex) {
            if (!t.is_object() || !t.contains("Data")) continue;
            ++pictures;
            const int w = t.value("Width", 0), h = t.value("Height", 0);
            std::vector<uint8_t> raw;
            try { raw = codec::zlibInflate(codec::base64Decode(t["Data"].get<std::string>())); } catch (...) { ++bad; continue; }
            if (w <= 0 || h <= 0 || raw.size() != static_cast<size_t>(w) * h * 4) { ++bad; continue; }
            const std::vector<uint8_t> again = codec::zlibInflate(codec::base64Decode(codec::base64Encode(codec::zlibDeflate(raw))));
            roundTrips += again == raw;
            for (const auto& im : images)
                if (im.id == t.value("ID", std::string())) {
                    // the file's first row (bottom of the picture) is our last row
                    flipped += std::equal(raw.begin(), raw.begin() + w * 4, im.rgba.begin() + static_cast<size_t>(h - 1) * w * 4);
                    if (im.id == "Creeper1" && im.width == 24 && im.height == 32) creeper = true;
                    break;
                }
        }
        auto scan = [&](const nlohmann::json& stage) {
            for (const char* group : {"EventObject", "Enemy"}) {
                if (!stage.contains(group) || !stage[group].is_array()) continue;
                for (const auto& o : stage[group]) {
                    if (!o.is_object()) continue;
                    for (const char* key : {"PixelArtID", "PixelArtID-Talk", "PixelArtID-Walk", "PixelArtID-Jump", "PixelArtID-Throw"}) {
                        if (!o.contains(key) || !o[key].is_string()) continue;
                        for (const std::string& id : NonPlayerCharacter::splitIds(o[key].get<std::string>())) { ++refs; found += ids.count(id) > 0; }
                    }
                }
            }
        };
        scan(lv.raw);
        if (lv.raw.contains("SubStage") && lv.raw["SubStage"].is_array())
            for (const auto& s : lv.raw["SubStage"]) if (s.is_object()) scan(s);
    }
    std::printf("      %d levels, %d pictures, %d picture references (%d found)\n", files, pictures, refs, found);
    CHECK(files > 0 && bad == 0, "Real levels: every level loads and every embedded picture decodes to Width x Height RGBA");
    CHECK(roundTrips == pictures && flipped == pictures, "Real levels: every picture re-encodes unchanged and is flipped to top-down rows");
    CHECK(found * 10 >= refs * 9, "Real levels: at least 90% of the picture IDs objects name exist in the level");
    if (std::filesystem::exists(std::filesystem::path(dir) / "MINECRAFT [1519521522035851394].sfmb_map"))
        CHECK(creeper, "MINECRAFT: the Creeper1 picture is 24 x 32");
}

int main(int argc, char** argv) {
    bridgeAxe();
    bowser();
    blaster();
    chomp();
    goalPrincess();
    springs();
    pixelArt();
    realLevelPictures();
    mapTiles();
    if (argc > 1) inGame(std::vector<std::string>(argv + 1, argv + argc));
    std::printf("\n%s (%d failures)\n", failures ? "FAILED" : "all passed", failures);
    return failures ? 1 : 0;
}
