// Behaviour checks for the objects added around v7.8 (items, HP, enemies, events) against the decomp numbers.
// Run: build/mvr_v78_tests   (exit code 0 = all passed)
#include <cmath>
#include <cstdio>
#include "game/objects/BallNChain.h"
#include "game/objects/BgmArea.h"
#include "game/objects/Boomerang.h"
#include "game/objects/Bumper.h"
#include "game/objects/Grinder.h"
#include "game/objects/IceBrothers.h"
#include "game/objects/Item.h"
#include "game/objects/RotoDisc.h"
#include "game/objects/Snow.h"
#include "game/objects/SpeechPoint.h"
#include "game/objects/StageAreas.h"
#include "game/objects/WarpZone.h"
#include "game/player/HealthPoint.h"
#include "game/states/StyleRules.h"

using namespace mvr;

static int failures = 0;
#define CHECK(cond, msg)                                                                         \
    do {                                                                                         \
        if (!(cond)) { std::printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } \
        else std::printf("ok:   %s\n", msg);                                                     \
    } while (0)

static bool near(float a, float b, float eps = 0.01f) { return std::fabs(a - b) < eps; }

static void ballNChain() {
    // Default Length 3, Speed 1, InitialAngle 45 around (100, 100).
    BallNChain b(100, 100);
    CHECK(b.points().size() == 3, "Ball 'N' Chain: Length 3 gives 3 points (ball, 1 link, pivot)");
    CHECK(near(b.points().back().x, 100) && near(b.points().back().y, 100), "Last point is the pivot");
    const float r = std::hypot(b.ballX() - 100, b.ballY() - 100);
    CHECK(near(r, 32), "Ball sits 16 * (Length - 1) = 32 px from the pivot");
    CHECK(b.ballX() > 100 && b.ballY() > 100, "Angle 45: ball down-right of the pivot (screen y down)");
    for (int i = 0; i < 90; ++i) b.tick();
    CHECK(near(b.angle(), 135, 0.05f), "Spinning: angle += Speed (1 deg) per tick");
    for (int i = 0; i < 400; ++i) b.tick();
    CHECK(b.angle() >= -90 && b.angle() < 270, "Angle stays wrapped into [-90, 270)");
    float l, t, rr, bt;
    b.hitbox(l, t, rr, bt);
    CHECK(near(rr - l, 32) && near(bt - t, 32) && near(bt, b.ballY() + 8), "Ball hitbox 32x32, bottom at ball y + 8");

    BallNChain p(0, 0, 5, 2.0f, 45, BallNChain::MoveMode::PendulumWide);
    float lo = 1e9f, hi = -1e9f;
    for (int i = 0; i < 2000; ++i) { p.tick(); lo = std::fmin(lo, p.angle()); hi = std::fmax(hi, p.angle()); }
    CHECK(lo > -40 && hi < 220 && lo < 60 && hi > 120, "Pendulum (Wide) swings back and forth around 90 (down)");
    BallNChain n(0, 0, 5, 2.0f, 45, BallNChain::MoveMode::PendulumNarrow);
    float nlo = 1e9f, nhi = -1e9f;
    for (int i = 0; i < 2000; ++i) { n.tick(); nlo = std::fmin(nlo, n.angle()); nhi = std::fmax(nhi, n.angle()); }
    CHECK(nhi - nlo < hi - lo, "Pendulum (Narrow) swings less than Wide");
    CHECK(BallNChain(0, 0, 1).length() == 2, "Length below 2 is raised to 2");
}

static void rotoDisc() {
    RotoDisc d(100, 100);  // Length 3, Speed 2.25, angle 45
    CHECK(near(std::hypot(d.x() - 100, d.y() - 100), 48, 1.5f), "Roto Disc circles at 16 * Length = 48 px");
    CHECK(d.x() == std::trunc(d.x()), "Disc position is whole pixels (truncated)");
    d.tick();
    CHECK(near(d.angle(), 47.25f), "Angle += 2.25 per tick");
    for (int i = 0; i < 160; ++i) d.tick();
    CHECK(d.angle() >= 0 && d.angle() < 360, "Angle wraps below 360");
    CHECK(d.frame(0) == 183 && d.frame(4) == 184 && d.frame(8) == 185 && d.frame(12) == 183, "Frames 183-185, 4 ticks each");
}

// Floor at row 10 (feet y = 160), walls at columns 0 and 30.
static TileCollision room(int tx, int ty) {
    if (tx <= 0 || tx >= 30) return TileCollision::Solid;
    if (ty == 10) return TileCollision::Solid;
    return TileCollision::None;
}

static void items() {
    const float g = 0.33f;
    Item h(Item::Kind::Heart, 5, 9);
    for (int i = 0; i < 40; ++i) h.tick(room, g);
    CHECK(h.state() == Item::State::Active && near(h.x(), 88), "Heart comes out and stays put (no walking)");
    CHECK(h.frame(0) == 67 && h.frame(40) == 68 && h.frame(48) == 69 && h.frame(56) == 68, "Heart frames 67 x5, 68, 69, 68 (8 ticks)");
    Item c(Item::Kind::HeartContainer, 5, 9);
    CHECK(c.frame(0) == 70 && c.frame(16) == 71 && c.frame(32) == 72 && c.frame(48) == 71, "Heart Container frames 70-72-71 (16 ticks)");
    Item b(Item::Kind::BoomerangFlower, 5, 9);
    for (int i = 0; i < 40; ++i) b.tick(room, g);
    CHECK(near(b.x(), 88) && b.frame(1) == 73, "Boomerang Flower stays put like the Fire Flower, frame 73");
    Item p(Item::Kind::PoisonMushroom, 5, 9);
    for (int i = 0; i < 33; ++i) p.tick(room, g);
    CHECK(p.harmful() && p.x() > 88 && p.frame(0) == 74, "Poison shroom walks like a Mushroom, hurts, frame 74");

    Item r(Item::Kind::RottenMushroom, 5, 9);
    for (int i = 0; i < 32; ++i) { r.setTarget(200, false); r.tick(room, g); }
    const float x0 = r.x();
    r.setTarget(200, false);
    r.tick(room, g);
    CHECK(near(r.x() - x0, 0.1f, 0.02f), "Rotten shroom accelerates 0.1 toward Mario");
    for (int i = 0; i < 60; ++i) { r.setTarget(400, false); r.tick(room, g); }
    const float x1 = r.x();
    r.setTarget(400, false);
    r.tick(room, g);
    CHECK(near(r.x() - x1, 1.0f, 0.05f), "Rotten shroom tops out at 1 px/tick");
    const float x2 = r.x();
    for (int i = 0; i < 3; ++i) { r.setTarget(0, false); r.tick(room, g); }
    CHECK(r.x() - x2 < 2.5f && r.x() - x2 > 1.0f, "Turning back brakes at 0.2 per tick");
    Item fl(Item::Kind::RottenMushroom, 5, 9);
    for (int i = 0; i < 40; ++i) { fl.setTarget(300, true); fl.tick(room, g); }
    CHECK(fl.x() < 88, "Rotten shroom runs away from a starred Mario");
    Item w(Item::Kind::RottenMushroom, 5, 5);
    w.setWinged(true);
    for (int i = 0; i < 33; ++i) w.tick(room, g);
    CHECK(w.wingFrame(0) == 0x53 || w.wingFrame(0) == 0x54, "Winged Rotten shroom shows wing frames 83/84");
    CHECK(Item(Item::Kind::RottenMushroom, 5, 5).wingFrame(0) == -1, "Plain Rotten shroom has no wings");

    StyleRules some = StyleRules::from(nlohmann::json{{"SupportedPowerUps", "Raccoon"}});
    CHECK(!some.supportsPowerUp("Boomerang") && StyleRules().supportsPowerUp("Boomerang"),
          "Boomerang Flower gate: a style without Boomerang in SupportedPowerUps gets the Fire Flower");
}

static void healthPoint() {
    HealthPoint hp;
    hp.setup(0x1091, 3, 6);  // CandyNights 1-1: AbilityFlag 4241, MaxHP 6
    CHECK(hp.enabled && hp.hp == 3 && hp.max == 3 && hp.stageMax == 6, "HP mode from AbilityFlag bit 0x1000; starts 3/3 of 6 slots");
    HealthPoint off;
    off.setup(0x0091, 3, 6);
    CHECK(!off.enabled, "No bit 0x1000: no HP mode even with MaxHP set");
    CHECK(hp.hurt(2) == HealthPoint::Hit::DropToBig && hp.hp == 2, "3 -> 2 HP with a flower: drops to Big");
    CHECK(hp.hurt(1) == HealthPoint::Hit::ShrinkToSmall && hp.hp == 1, "2 -> 1 HP while Big: shrinks to small");
    CHECK(hp.hurt(0) == HealthPoint::Hit::Die && hp.hp == 0, "1 -> 0 HP: dies");
    HealthPoint big;
    big.setup(0x1000, 5, 5);
    CHECK(big.hurt(2) == HealthPoint::Hit::LoseHP && big.hurt(1) == HealthPoint::Hit::LoseHP && big.hp == 3,
          "3 HP or more left: just loses a heart, power kept");
    HealthPoint m;  // SM64 style power meter (ours): 8 wedges, every hit LoseHP whatever the power-up, 0 = die
    m.setup(0, 3, 3);
    m.setupMeter(8);
    CHECK(m.enabled && m.meter && m.hp == 8 && m.stageMax == 8, "Power meter: HP mode on with 8 full wedges");
    bool allLose = true;
    for (int i = 0; i < 7; ++i) allLose = allLose && m.hurt(i % 3) == HealthPoint::Hit::LoseHP;
    CHECK(allLose && m.hp == 1, "Power meter: 7 hits cost 7 wedges, never a shrink");
    CHECK(m.hurt(2) == HealthPoint::Hit::Die, "Power meter: the last wedge gone = die");
    m.setup(0, 3, 3);
    CHECK(!m.meter && !m.enabled, "A normal level after an SM64 one: no meter");
    HealthPoint s;
    s.setup(0x1000, 3, 6);
    s.hurt(0);
    CHECK(s.hurt(0) == HealthPoint::Hit::LoseHP && s.hp == 1, "Small Mario at 1 HP: LoseHP, not death");
    s.heart();
    s.heart();
    s.heart();
    CHECK(s.hp == 3, "Heart: +1 HP, capped at the player's max (3)");
    s.container();
    CHECK(s.max == 4 && s.hp == 4, "Heart Container: max +1 and HP +1");
    s.hurt(0);
    s.container();
    CHECK(s.max == 5 && s.hp == 4, "Heart Container does not refill");
    s.container();
    s.container();
    CHECK(s.max == 6, "Max capped at the stage MaxHP (6)");
}

static void boomerang() {
    Boomerang b(100, 100, 1, 0.0f);
    CHECK(near(b.vx(), 3) && near(b.vy(), -3), "Boomerang thrown at vx 3, vy -3");
    CHECK(near(Boomerang(100, 100, 1, 2.0f).vx(), 5), "Mario's forward speed is added");
    CHECK(near(Boomerang(100, 100, 1, -2.0f).vx(), 3), "Running backwards adds nothing");
    for (int i = 0; i < 28; ++i) b.tick();
    CHECK(near(b.vx(), -2.9f) && b.ticks() == 28, "Turns at tick 28: vx -2.9");
    CHECK(!Boomerang(0, 0, 1, 0).catchable() && b.catchable(), "Catchable only after tick 20");
    for (int i = 0; i < 60; ++i) b.tick();
    CHECK(b.x() < 100 && std::fabs(b.vx()) <= 3.0f + 1e-4f, "Comes back past the thrower, speed capped at 3");
    CHECK(b.frame() >= 21 && b.frame() <= 24, "Frames 21-24");
}

static void iceBros() {
    IceBrothers b(160, 160, 7);
    int releases = 0;
    float minX = 1e9f, maxX = -1e9f;
    for (int i = 0; i < 6000; ++i) {
        if (b.tick(room, 300)) ++releases;
        minX = std::fmin(minX, b.x());
        maxX = std::fmax(maxX, b.x());
    }
    CHECK(near(b.y(), 160), "Ice Bro stands on the floor (gravity 0.5)");
    CHECK(minX >= 160 - 8.6f && maxX <= 160 + 8.6f, "Patrols home x +- 8");
    CHECK(b.facing() == 1, "Faces Mario");
    CHECK(releases > 20 && releases < 100, "Throws now and then (1 in 120 per idle tick, 48-tick throw loop)");
    IceBrothers t(160, 160, 1);
    int c = 0;
    while (t.throwCounter() == 0 && c < 100000) { t.tick(room, 0); ++c; }
    int held = 0;
    bool rel = false;
    while (!rel && held < 100) { rel = t.tick(room, 0); if (!rel) ++held; }
    CHECK(held == 14 && t.throwCounter() == 16, "Ball held for counter 1..15, released at 16");
    CHECK(near(t.handY(), t.y() - 24), "Hand 24 px up");

    IceBall ball(100, 120, 1);
    CHECK(near(ball.vx(), 3.5f) && near(ball.vy(), 2.0f), "Ice ball starts vx 3.5, vy 2");
    int ticks = 0;
    while (ball.alive() && ball.bounces() == 0 && ticks < 200) { ball.tick(room); ++ticks; }
    CHECK(ball.bounces() == 1 && near(ball.vy(), -4.0f) && near(ball.vx(), 3.5f * 0.75f), "First landing: bounce vy -4, vx x0.75");
    while (ball.alive() && ticks < 400) { ball.tick(room); ++ticks; }
    CHECK(!ball.alive() && ball.bounces() == 2, "Second landing: gone");
    IceBall wall(470, 150, 1);
    for (int i = 0; i < 5 && wall.alive(); ++i) wall.tick(room);
    CHECK(!wall.alive(), "A wall breaks it");
    CHECK(IceBall::kFrame == 36, "Ice ball frame Bullet.sprite 36");
}

static void grinder() {
    Grinder g(100, 160);
    for (int i = 0; i < 10; ++i) g.tick();
    CHECK(near(g.x(), 100) && near(g.y(), 160), "Grinder stays where it is placed");
    CHECK(near(g.angle(), 30), "Spins 3 degrees per tick");
    CHECK(g.touches(95, 130, 105, 145) && !g.touches(120, 120, 130, 160), "Round hitbox around (x, y - 18), radius 7");
}

static void bumper() {
    Bumper b(100, 160);
    float l, t, r, bt;
    b.hitbox(l, t, r, bt);
    CHECK(near(r - l, 47) && near(bt - t, 47) && near(bt, 160), "Bumper box 48 px, bottom-centred");
    Bumper::Push p;
    // Bumper centre (99.5, 136.5). Mario on the left walking right into it.
    CHECK(b.touch(76, 136.5f, 1.5f, 0, 1, p) && !p.fromAbove, "Side touch while moving in: pushed");
    CHECK(near(p.vx, (76 - 99.5f) / 12) && near(p.vy, 0), "Side push vx = dx / 12, vy = dy / 4");
    CHECK(b.squashTicks() == 30, "Squash for 30 ticks");
    CHECK(!b.touch(76, 136.5f, -1.5f, 0, 1, p), "Moving away: no push");
    CHECK(b.touch(99.5f, 100, 0, 2, 1, p) && p.fromAbove && near(p.vy, -4) && near(p.vx, 1), "From above: vy -4, vx +-1");
    CHECK(b.touch(99.5f, 160, 0, -1, 1, p) && near(p.vy, 3), "From below: vy capped at 3");
    CHECK(Bumper(0, 0, true).size() == 40, "BumperV1 (6034) is 40 px");
    Bumper idle(0, 0);
    bool blinked = false;
    for (unsigned i = 1; i < 400; ++i) { idle.tick(i == 200 ? 0 : i * 7 + 1); blinked = blinked || idle.frame() == 115; }
    CHECK(blinked && idle.frame() == 114, "Blinks (frame 115) for 20 ticks, else 114");
}

static void snow() {
    Snow s(200, 160, 10, 16);
    CHECK(s.contains(200, 100) && s.contains(121, 1) && !s.contains(300, 100), "Snow area x +- W*8, H*16 up");
    for (int i = 0; i < 300; ++i) s.tick(true, static_cast<uint64_t>(i), 0, 0, 416, 240);
    CHECK(s.flakes().size() > 50, "Flakes keep coming while Mario is inside");
    bool ok = true;
    for (const auto& f : s.flakes()) ok = ok && f.scale >= 0.05f && f.scale < 0.2f && f.x >= -128 && f.x <= 416 + 128;
    CHECK(ok, "Flake scale 0.05..0.19, across the camera width");
    Snow o(200, 160);
    o.tick(false, 0, 0, 0, 416, 240);
    o.tick(false, 1, 0, 0, 416, 240);
    CHECK(o.flakes().empty() && o.counter() == -2, "Outside: counter goes down, nothing spawns");
}

static void bgmArea() {
    BgmArea a(208, 224, 24, 13, "100MarioMap");
    CHECK(a.contains(208, 200) && a.contains(208 - 192, 224 - 207) && !a.contains(208 + 193, 200), "BGM Area x +- W*8, y - H*16 + 1 .. y");
    CHECK(a.style().empty() && a.track() == "100MarioMap", "Plain name = the stage style's track");
    BgmArea b(0, 0, 1, 1, "SMB:Castle:0");
    CHECK(b.style() == "SMB" && b.track() == "Castle", "Style:Name:flag splits into style and track");
    CHECK(a.overlaps(BgmArea(300, 224, 4, 4, "x")) && !a.overlaps(BgmArea(1000, 224, 4, 4, "x")), "Overlap test");
    CHECK(BgmArea(0, 0, 1, 1, "x", true).contains(5000, 3000), "WholeStage: the whole stage");
}

static void speech() {
    SpeechPoint s(100, 160, 1, 1, "Hi, you!\\nOk.", 0, true, false, 2, true);
    CHECK(s.text() == "Hi, you!\nOk.", "Message: backslash-n becomes a new line");
    CHECK(!s.tick(false) && !s.active(), "Nothing until touched");
    CHECK(s.tick(true) && s.active() && s.pausing(), "Touch starts it; PauseGame pauses");
    int t = 1;
    while (s.visibleText().empty()) { s.tick(true); ++t; }
    CHECK(t == 2, "First character after Delay (2) ticks");
    const int before = t;
    while (s.visibleText().size() < 4) { s.tick(true); ++t; }  // "Hi, ": the comma adds 8
    CHECK(t - before == 2 + 2 + 2 + 8, "A comma adds 8 ticks");
    while (!s.done()) s.tick(true);
    int hold = 0;
    while (s.pausing() && hold < 200) { s.tick(true); ++hold; }
    CHECK(hold >= 88 && hold <= 90, "The pause ends 90 ticks after the text is done");
    s.tick(false);
    CHECK(s.gone(), "Leaving after it is done: gone (no Repeat)");
    SpeechPoint r(0, 16, 1, 1, "a", 0, true, true, 1, true);
    r.tick(true);
    CHECK(!r.pausing(), "Repeat never pauses");
    r.tick(true);
    r.tick(false);
    CHECK(!r.gone() && !r.active(), "Repeat stays after leaving");
    CHECK(r.contains(0, 10) && !r.contains(9, 10), "Area x +- Width*8, Height*16 up");
}

static void warpZone() {
    // 6009: the text appears when the camera reaches its 256 px page (page 3 is x 768..1023, text at 1000).
    WarpZoneText t(1000, 80, "WARP", false, false, 0, 0xFF00FF, 1.0f);
    t.tick(0, 416);
    CHECK(!t.visible(), "Warp Zone text hidden until its page reaches the camera");
    t.tick(600, 416);
    CHECK(t.shown && t.visible(), "Warp Zone text shown when the page reaches the camera");

    // Action 1: hidden for the first 24 of every 48 ticks.
    WarpZoneText blink(0, 80, "BLINK", false, false, 1, 0xFFFFFF, 1.0f);
    blink.tick(0, 416);
    CHECK(!blink.visible(), "Blink text starts hidden");
    for (int i = 0; i < 23; ++i) blink.tick(0, 416);
    CHECK(blink.visible(), "Blink text shows at tick 24");
    for (int i = 0; i < 24; ++i) blink.tick(0, 416);
    CHECK(!blink.visible(), "Blink text hides again at tick 48");

    // Action 2: falls 0.5 px per tick once shown.
    WarpZoneText fall(0, 80, "FALL", false, false, 2, 0xFFFFFF, 1.0f);
    fall.tick(0, 416);
    const float before = fall.y;
    fall.tick(0, 416);
    CHECK(std::fabs((before - fall.y) - 0.5f) < 0.001f, "Falling text drops 0.5 px per tick");

    // 6056 defaults follow the editor (Width 16, Height 1) and Direction only accepts 0/1.
    BoundaryWarp b;
    CHECK(b.widthTiles == 16 && b.heightTiles == 1 && b.direction == 0 && !b.used,
          "Boundary Warp defaults: 16 x 1 tiles, direction 0");

    // 6055 Environment Switcher: only inside, or kept until the next one.
    EnvironmentSwitch cave, storm;
    cave.x = 80; cave.y = 160; cave.widthTiles = 4; cave.heightTiles = 10; cave.environment = 1;
    storm = cave; storm.x = 400; storm.environment = 3; storm.keep = true;
    EnvironmentNow now;
    const std::vector<EnvironmentSwitch> switches{cave, storm};
    now.tick(switches, 10, 100);
    CHECK(now.value(2) == 2, "outside a switcher the stage's own lighting counts");
    now.tick(switches, 80, 100);
    CHECK(now.value(0) == 1, "inside a switcher its lighting counts");
    now.tick(switches, 200, 100);
    CHECK(now.value(0) == 0, "leaving it brings the stage's lighting back");
    now.tick(switches, 400, 100);
    now.tick(switches, 600, 100);
    CHECK(now.value(0) == 3, "a switcher that keeps its lighting still counts after leaving");
    now.tick(switches, 80, 100);
    CHECK(now.value(0) == 1, "another switcher wins inside its area");
    now.reset();
    CHECK(now.value(0) == 0, "a new try starts with the stage's lighting");

    // 6058 Teleporter: one trip per touch.
    Teleporter p1, p2;
    p1.x = 100; p1.y = 160; p1.index = 0; p1.targetIndex = 1;
    p2.x = 500; p2.y = 96; p2.index = 1; p2.targetIndex = 0;
    const std::vector<Teleporter> ports{p1, p2};
    TeleportRule rule;
    CHECK(!rule.tick(ports, 40, 130, 54, 160), "beside a teleporter nothing happens");
    const Teleporter* to = rule.tick(ports, 80, 130, 94, 160);
    CHECK(to && to->index == 1, "touching a teleporter leads to the one with its target number");
    CHECK(!rule.tick(ports, 493, 66, 507, 96), "arriving in one does not send Mario straight back");
    CHECK(!rule.tick(ports, 600, 66, 614, 96), "stepping out");
    to = rule.tick(ports, 493, 66, 507, 96);
    CHECK(to && to->index == 0, "and in again: the way back works");
    p1.targetIndex = 9;
    TeleportRule lost;
    CHECK(!lost.tick({p1, p2}, 80, 130, 94, 160), "a target number nobody has leads nowhere");
}

int main() {
    ballNChain();
    rotoDisc();
    items();
    healthPoint();
    boomerang();
    iceBros();
    grinder();
    bumper();
    snow();
    bgmArea();
    speech();
    warpZone();
    std::printf(failures ? "\n%d FAILED\n" : "\nall passed\n", failures);
    return failures ? 1 : 0;
}
