// Mario movement against the original's rules (Demo 2.1 walk / skid / air / jump / fall / swim states, Mario's
// PhysicalProperties).
// Run: build/mvr_physics_tests   (no data needed). Prints the measured jump heights.
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <utility>
#include <vector>
#include "game/player/Player.h"
#include "game/player/PlayerAnim.h"
#include "game/states/StageCamera.h"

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

// Ramp fixture for the fuzz test (ours): ramp tiles from tile column 10, solid fill below them and under the flat top;
// 45 deg (n tiles) or gentle (n tiles, 2 per rise); floor top at y 320.
static TileCollision rampTile(bool steep, int n, int tx, int ty) {
    const int i = tx - 10;
    if (i >= 0 && i < n) {
        if (steep) {
            if (ty == 19 - i) return TileCollision::SlopeSteepUp;
            return ty > 19 - i ? TileCollision::Solid : TileCollision::None;
        }
        const int row = 19 - i / 2;
        if (ty == row) return (i % 2 == 0) ? TileCollision::SlopeGentleUpLow : TileCollision::SlopeGentleUpHigh;
        return ty > row ? TileCollision::Solid : TileCollision::None;
    }
    if (i >= n) return ty >= (steep ? 20 - n : 20 - n / 2) ? TileCollision::Solid : TileCollision::None;
    return ty >= 20 ? TileCollision::Solid : TileCollision::None;
}
static float rampLine(bool steep, int n, float x) {
    const float top = steep ? 320.0f - 16.0f * n : 320.0f - 8.0f * n;
    return std::max(top, std::min(320.0f, 320.0f - (x - 160.0f) * (steep ? 1.0f : 0.5f)));
}

// Horizontal camera look-ahead (ours; a deliberate exception to 1:1 parity approved by Anthony on 2026-12-07,
// game/states/StageCamera.h). Real Mario physics on a flat floor feed the camera the game uses by default
// (followLookAhead = the original's vertical + our horizontal lead). Running right puts Mario LEFT of the middle with
// kLead of the width ahead of him; running left mirrors it. The vertical follow must stay the original's, tick for tick.
// If a parity pass puts the original's trailing dead zone back (Beta 6, 03a53366), these fail.
static void cameraLookAhead() {
    for (const int viewW : {416, 426, 832, 208}) {  // Original / Fill 16:9 / Zoom 50 % / Zoom 200 %
        const int viewH = viewW == 832 ? 480 : viewW == 208 ? 120 : 240;
        auto make = [&] {
            StageCamera c;
            c.viewW = viewW;
            c.viewH = viewH;
            c.levelW = 400 * 16;
            c.levelH = 40 * 16;
            return c;
        };
        Player p;
        p.spawn(3000, 320);
        PlayerInput idle;
        for (int i = 0; i < 2; ++i) p.tick(idle, floorAt, 0.33f);
        StageCamera c = make(), orig = make();
        c.startLookAhead(p.x(), p.y(), 1);
        orig.start(p.x(), p.y());
        const double ahead = viewW * StageCamera::kLead;  // our old offset: 12 % of the width (~50 px at 416)
        char what[200];
        std::snprintf(what, sizeof what, "Camera %dx%d: starts with Mario %.0f px left of the middle (room ahead)", viewW, viewH, ahead);
        CHECK(std::fabs((p.x() - c.x) - (viewW / 2.0 - ahead)) < 0.01, what);
        bool sameY = true;
        auto run = [&](bool right, int ticks) {
            PlayerInput in;
            in.right = right;
            in.left = !right;
            in.run = true;
            for (int t = 0; t < ticks; ++t) {
                in.jump = t % 90 >= 30 && t % 90 < 50;  // a few jumps, so the vertical follow has work to do
                p.tick(in, floorAt, 0.33f);
                c.followLookAhead(p.x(), p.y(), p.vx());
                orig.follow(p.x(), p.y());
                sameY = sameY && c.y == orig.y;
            }
        };
        run(true, 240);
        double screenX = p.x() - c.x;
        std::snprintf(what, sizeof what, "Camera %dx%d: running right, Mario is LEFT of the middle by the full lead (%.1f, want %.1f)",
                      viewW, viewH, viewW / 2.0 - screenX, ahead);
        // Steady run: the view eases kFollowX a tick toward the lead point, so it trails that point by vx * (1 - k) / k.
        double lag = std::fabs(p.vx()) * (1 - StageCamera::kFollowX) / StageCamera::kFollowX;
        CHECK(std::fabs(c.lead - ahead) < 0.01 && std::fabs(screenX - (viewW / 2.0 - ahead + lag)) < 1.5 && screenX < viewW / 2.0 - 4, what);
        std::snprintf(what, sizeof what, "Camera %dx%d: (the original's dead zone alone would trail: Mario right of the middle)", viewW, viewH);
        CHECK(p.x() - orig.x > viewW / 2.0, what);
        run(false, 240);
        screenX = p.x() - c.x;
        std::snprintf(what, sizeof what, "Camera %dx%d: running left, Mario is RIGHT of the middle by the full lead (%.1f, want %.1f)",
                      viewW, viewH, screenX - viewW / 2.0, ahead);
        lag = std::fabs(p.vx()) * (1 - StageCamera::kFollowX) / StageCamera::kFollowX;
        CHECK(std::fabs(c.lead + ahead) < 0.01 && std::fabs(screenX - (viewW / 2.0 + ahead - lag)) < 1.5 && screenX > viewW / 2.0 + 4, what);
        std::snprintf(what, sizeof what, "Camera %dx%d: vertical follow unchanged (the original's, same Y every tick through runs and jumps)", viewW, viewH);
        CHECK(sameY, what);
        // Stopping holds the lead (no swing back to the middle on a mere stop).
        for (int t = 0; t < 120; ++t) { p.tick(idle, floorAt, 0.33f); c.followLookAhead(p.x(), p.y(), p.vx()); }
        std::snprintf(what, sizeof what, "Camera %dx%d: stopping keeps the room ahead (lead holds)", viewW, viewH);
        CHECK(std::fabs((p.x() - c.x) - (viewW / 2.0 + ahead)) < 1.0, what);
    }
    {  // The Revival mode keeps the same horizontal look-ahead.
        StageCamera r;
        r.levelW = 400 * 16;
        r.levelH = 40 * 16;
        r.startRevival(3000, 320, 1);
        double px = 3000;
        for (int t = 0; t < 240; ++t) { px += 2.5; r.followRevival(px, 320, 2.5, true); }
        const double lag = 2.5 * (1 - StageCamera::kFollowX) / StageCamera::kFollowX;
        CHECK(std::fabs((px - r.x) - (208 - 416 * StageCamera::kLead + lag)) < 1.0, "Camera Revival: running right, Mario the same lead left of the middle");
    }
    {  // Wall stop (ours, b6 #30): a column solid in every shown row (0..14) is a camera boundary, Mario Maker style.
        int wallCol = 50, gapRow = -1;
        auto solid = [&](int tx, int ty) { return tx == wallCol && ty != gapRow; };
        // Mario at x 640 (column 40), view 416 wide: the wall at 50 bounds the view at 816 - 416 = 400 (its column the last one).
        const double bound = 816 - 416;
        CHECK(StageCamera::wallStopX(0, 500, 416, 640, 0, 14, 400, 16, solid, true) == bound, "Wall stop: snapped (stage start / pipe exit) at the wall");
        CHECK(StageCamera::wallStopX(300, 300, 416, 640, 0, 14, 400, 16, solid) == 300, "Wall stop: a view short of the wall is untouched");
        {  // Eased: the follow wants 4 px a tick past the wall; the view eases in, never jumps, never backs up, ends at the wall.
            double x = 340, worst = 0;
            bool forward = true;
            for (int t = 0; t < 240; ++t) {
                const double nx = StageCamera::wallStopX(x, x + 4, 416, 640, 0, 14, 400, 16, solid);
                worst = std::max(worst, nx - x);
                forward = forward && nx >= x && nx <= bound + 1e-9;
                x = nx;
            }
            CHECK(forward && worst <= 4 + 1e-9, "Wall stop: eased, never past the follow's step, never backwards");
            CHECK(std::fabs(x - bound) < 0.01, "Wall stop: the eased stop ends at the wall");
        }
        {  // Braking (Beta 6): the installed build went 9, 9, 9, 12 px a tick, then 0. Now, with the follow wanting 9 px a tick
           // and the last step fed back (LevelViewer::camStepX_): every step <= the one before, <= the follow's 9, never
           // backwards, the slowdown spread over the last tile (several shrinking steps, not one), landing on the wall.
            double x = 300, last = 0;
            bool shrink = true, forward = true;
            int braking = 0;
            std::vector<double> steps;
            for (int t = 0; t < 240; ++t) {
                const double nx = StageCamera::wallStopX(x, x + 9, 416, 640, 0, 14, 400, 16, solid, false, last);
                const double step = nx - x;
                if (!steps.empty() && step > steps.back() + 1e-9) shrink = false;
                forward = forward && step >= 0 && step <= 9 + 1e-9 && nx <= bound + 1e-9;
                if (step > 0 && step < 9 - 1e-9) ++braking;
                steps.push_back(step);
                last = step;
                x = nx;
            }
            CHECK(shrink, "Wall stop: each step is no longer than the one before (monotonic slowdown, no big last step)");
            CHECK(forward, "Wall stop: no step longer than the follow's own, never backwards, never past the wall");
            CHECK(braking >= 4, "Wall stop: the slowdown takes several ticks over the last tile, not a hard stop");
            CHECK(std::fabs(x - bound) < 1e-6, "Wall stop: it lands exactly on the wall");
            double before = 0;  // the follow's own 9 px steps come first: the braking starts inside about the last two tiles
            for (double s : steps) { if (s < 9 - 1e-9) break; before += s; }
            CHECK(bound - (300 + before) <= 32 + 9 + 1e-9, "Wall stop: braking starts within about two tiles of the wall (b8: two-tile zone)");
            CHECK(bound - (300 + before) > 16, "Wall stop: ...and earlier than the old one-tile zone");
            // Stopped in the last tile, then running on: it moves again (never stuck short of the wall), no faster than the follow.
            const double y = bound - 10;
            const double first = StageCamera::wallStopX(y, y + 3, 416, 640, 0, 14, 400, 16, solid, false, 0) - y;
            CHECK(first > 0 && first <= 3, "Wall stop: from still inside the last tile it moves on, no faster than the follow");
            {  // Near still (the follow's ease left a tiny last step), then pushing on: it rejoins the curve and lands in a few ticks.
                double z = bound - 10, zl = 0.01;
                int ticks = 0;
                while (ticks < 12 && std::fabs(z - bound) >= 1e-6) {
                    const double nz = StageCamera::wallStopX(z, z + 3, 416, 640, 0, 14, 400, 16, solid, false, zl);
                    zl = nz - z;
                    z = nz;
                    ++ticks;
                }
                CHECK(std::fabs(z - bound) < 1e-6, "Wall stop: from a near-still view (last step 0.01) it still lands on the wall within a few ticks");
            }
            // The same toward a wall on the left (Mario past it, column 60).
            double lx = 900, ll = 0, prevStep = 1e9;
            bool lshrink = true;
            for (int t = 0; t < 240; ++t) {
                const double nx = StageCamera::wallStopX(lx, lx - 9, 416, 960, 0, 14, 400, 16, solid, false, ll);
                const double step = lx - nx;
                lshrink = lshrink && step <= prevStep + 1e-9 && step >= 0 && nx >= 800 - 1e-9;
                prevStep = step;
                ll = nx - lx;
                lx = nx;
            }
            CHECK(lshrink && std::fabs(lx - 800) < 1e-6, "Wall stop (left): the same smooth slowdown onto the wall");
        }
        {  // The installed-build case (E:/mvr_tmp/b8proof/wall_steps.txt, smw_wall.sfmb_map): Mario running, the view following at
           // 3 3 3 3 3 3 4 px a tick (22 px per 7 ticks), ended "... 3 3 4 1 1 1 0" at the wall. Replayed from several sub-pixel
           // starts, the drawn steps (lround of the view, as LevelViewer::cameraPixel draws it) inside the two-tile zone: never
           // larger than the one before, never dropping more than 1 px a tick, some 2s between the 3s and the 1s (an ease, not
           // 3 -> 1), and the view lands exactly on the wall.
            for (double x0 : {150.0, 150.37, 150.5, 150.86}) {
                double x = x0, last = 0;
                std::vector<long> zoneSteps;
                for (int t = 0; t < 200; ++t) {
                    const double want = x + 22.0 / 7.0;
                    const double nx = StageCamera::wallStopX(x, want, 416, 640, 0, 14, 400, 16, solid, false, last);
                    if (want > bound - 32) zoneSteps.push_back(std::lround(nx) - std::lround(x));
                    last = nx - x;
                    x = nx;
                }
                bool monotone = true, gentle = true;
                int twos = 0;
                for (size_t i = 1; i < zoneSteps.size(); ++i) {
                    monotone = monotone && zoneSteps[i] <= zoneSteps[i - 1];
                    gentle = gentle && zoneSteps[i - 1] - zoneSteps[i] <= 1;
                }
                for (long s : zoneSteps) twos += s == 2 ? 1 : 0;
                CHECK(monotone && gentle && twos >= 2 && !zoneSteps.empty() && zoneSteps.front() <= 3,
                      "Wall stop (installed case): 3 3 ... 2 2 ... 1 1 0 inside the zone, never a 4 or a 3 -> 1 drop");
                CHECK(x == bound, "Wall stop (installed case): lands exactly on the wall");
            }
        }
        gapRow = 7;
        CHECK(StageCamera::wallStopX(500, 500, 416, 640, 0, 14, 400, 16, solid) == 500, "Wall stop: a gap anywhere in the column releases it");
        gapRow = -1;
        // A column that turns solid where the view already shows past it (on/off, P-switch, frozen): no snap back, nothing moves.
        CHECK(StageCamera::wallStopX(500, 503, 416, 640, 0, 14, 400, 16, solid) == 503, "Wall stop: a column that turns solid behind the view's edge does not pull it back");
        CHECK(StageCamera::wallStopX(700, 696, 416, 960, 0, 14, 400, 16, solid) == 696, "...nor on the left side (no push forward either)");
        // Mario past the wall (a pipe took him to column 60): the wall now bounds the left side, its column the first one shown.
        CHECK(StageCamera::wallStopX(0, 700, 416, 960, 0, 14, 400, 16, solid, true) == 800, "Wall stop: from the other side it bounds the left edge");
        {  // Running back left toward it: eased, only ever leftwards, ends at the wall's column.
            double x = 860;
            bool back = true;
            for (int t = 0; t < 240; ++t) { const double nx = StageCamera::wallStopX(x, x - 4, 416, 960, 0, 14, 400, 16, solid); back = back && nx <= x && nx >= 800; x = nx; }
            CHECK(back && std::fabs(x - 800) < 0.01, "Wall stop: from the other side it eases to the left edge, never moving right");
        }
        // A wall that only spans part of a taller view (rows 0..14 of 0..29 shown) is not a wall.
        auto lowWall = [&](int tx, int ty) { return tx == wallCol && ty >= 15; };
        CHECK(StageCamera::wallStopX(500, 500, 416, 640, 0, 29, 400, 16, lowWall) == 500, "Wall stop: needs the whole shown height, ground to ceiling");
    }
}

int main() {
    cameraLookAhead();
    const Result tap = jump(false, false, 0, 3);
    const Result stand = jump(false, false, 0, 60);
    const Result walk = jump(true, false, 60, 60);
    const Result runJ = jump(true, true, 90, 60);
    std::printf("tap     peak %.1f px (%.2f tiles), %d ticks in the air\n", tap.peak, tap.peak / 16, tap.airTicks);
    std::printf("standing peak %.1f px (%.2f tiles), %d ticks\n", stand.peak, stand.peak / 16, stand.airTicks);
    std::printf("walking peak %.1f px (%.2f tiles), %d ticks, %.0f px forward\n", walk.peak, walk.peak / 16, walk.airTicks, walk.distance);
    std::printf("running peak %.1f px (%.2f tiles), %d ticks, %.0f px forward\n", runJ.peak, runJ.peak / 16, runJ.airTicks, runJ.distance);

    // Expected from the original's rules, worked by hand: start -4 (-4.25 / -4.5 for |vx| > 1 / > 1.5), gravity
    // 0.375*0.33 while in the jump state (at most 33 ticks), then 0.33. Demo 2.1 runs gravity BEFORE the move each frame
    // (state functions in FUN_005b12a0, then pos += vel in FUN_005b14b0) [C], so the first move is v0 + g: the apexes are
    // 62.66 / 70.87 / 79.54 px (tools/physics_parity_21.py predictions; Batch P1, 2026-12-14). Move-first gave +4 px.
    // Revival intentionally raises only the standard low-speed launch to clear 64 px.
    // Changed from the v5.22-based test ("walking peaks about 4.7 tiles"): in the Demo walk state full walking speed
    // hovers just above MaxWalkSpeed (accel overshoots, then eases down by accel x 0.2), so |vx| > 1.5 and a full-speed
    // walking jump gets the top tier like a running one. A slower walk (1 < |vx| <= 1.5) still peaks about 4.7 tiles.
    CHECK(stand.peak > 65.7f && stand.peak < 66.1f, "Standing full jump clears four blocks with about two pixels to spare");
    // Exercise the actual wall collision. Start at rest, hold Jump, then
    // steer only after takeoff. Test both directions and several gaps.
    for (int dir : {-1, 1}) {
        for (int height : {4, 5}) {
            int landed = 0;
            for (int gap = 0; gap <= 32; ++gap) {
                const auto wall = [=](int tx, int ty) {
                    const bool beyond = dir > 0 ? tx >= 16 : tx < 16;
                    return ty >= 20 || (beyond && ty >= 20 - height) ? TileCollision::Solid : TileCollision::None;
                };
                Player p;
                p.spawn(256.f - dir * (6.f + gap), 320.f);
                p.tick({}, wall, .33f);
                PlayerInput in;
                for (int t = 0; t < 90; ++t) {
                    in.jump = t < 50;
                    in.left = dir < 0 && t > 0;
                    in.right = dir > 0 && t > 0;
                    p.tick(in, wall, .33f);
                    if (t > 3 && p.onGround()) {
                        if (p.y() <= 320.f - 16 * height) ++landed;
                        break;
                    }
                }
            }
            CHECK(height == 4 ? landed == 33 : landed == 0, "Standing jump lands on four tiles but cannot climb five");
        }
    }
    CHECK(walk.peak > 79.4f && walk.peak < 79.7f, "Full-speed walking jump gets the top tier too (walk speed hovers just over 1.5)");
    const Result slowWalk = jump(true, false, 26, 60);
    std::printf("slow walk peak %.1f px\n", slowWalk.peak);
    CHECK(slowWalk.peak > 70.7f && slowWalk.peak < 71.0f, "Walking jump at 1 < |vx| <= 1.5 peaks at 70.87 px like Demo 2.1");
    CHECK(runJ.peak > 79.4f && runJ.peak < 79.7f, "Running jump peaks at 79.54 px like Demo 2.1");
    CHECK(tap.peak > 14 && tap.peak < 24, "A tap gives a small hop (about 1 tile): release halves the speed and full gravity takes over");
    CHECK(runJ.distance > walk.distance, "Running jumps go further than walking jumps");

    // Hitbox height follows form / costume / crouch (small 16, style big height, costume ours, crouch 10/7 from the Demo).
    {
        Player p;
        p.spawn(100, 320);
        PlayerInput in;
        p.tick(in, floorAt, 0.33f);
        CHECK(p.height() == 16.0f, "Small Mario's box is 16 tall (ControllableObjectSmallHeight)");
        p.setBigHeight(28);
        p.setBig(true);
        p.tick(in, floorAt, 0.33f);
        CHECK(p.height() == 28.0f, "Big Mario's box is the style's big height");
        in.down = true;
        p.tick(in, floorAt, 0.33f);
        CHECK(p.height() == Player::kCrouchHeight && p.crouching(), "Crouching shrinks the box to the Demo's 14 px duck box");
        // A solid row 18 leaves a 1-tile gap (row 19) above the floor: too low to stand at 32.
        auto lowCeiling = [](int tx, int ty) { return ty >= 20 || ty == 18 ? TileCollision::Solid : TileCollision::None; };
        Player q;
        q.spawn(100, 320);
        q.setBigHeight(32);
        q.setBig(true);
        PlayerInput d;
        d.down = true;
        q.tick(d, lowCeiling, 0.33f);
        d.down = false;
        for (int i = 0; i < 5; ++i) q.tick(d, lowCeiling, 0.33f);
        CHECK(q.crouching() && q.height() <= 16.0f, "Under a 1-tile gap big Mario stays crouched (no clipping)");
        CHECK(q.y() == 320.0f, "...and stays on the floor");
    }

    // Wall slide + wall jump (ours): a wall on the right (column 12 and right, rows up to 20), style flag on / off.
    {
        auto wallAt = [](int tx, int ty) { return (ty >= 20 || tx >= 12) ? TileCollision::Solid : TileCollision::None; };
        auto fall = [&](bool on, bool kick, float& vyOut, float& vxOut) {
            Player p;
            p.setWallJump(on);
            p.spawn(186, 100);  // right edge at 192 = the wall
            PlayerInput in;
            in.right = true;
            for (int i = 0; i < 40; ++i) p.tick(in, wallAt, 0.33f);
            vyOut = p.vy();
            if (kick) {
                in.jump = true;
                p.tick(in, wallAt, 0.33f);
                for (int i = 0; i < 4; ++i) p.tick(in, wallAt, 0.33f);  // right still held: locked out
                vxOut = p.vx();
            }
            return p.wallSliding();
        };
        float vyOn = 0, vyOff = 0, vxK = 0, d = 0;
        const bool slidOn = fall(true, false, vyOn, d);
        const bool slidOff = fall(false, false, vyOff, d);
        CHECK(slidOn && vyOn <= Player::kWallSlideSpeed + 0.01f, "Wall slide (flag on): falling against a wall is capped to the slide speed");
        CHECK(!slidOff && vyOff > vyOn + 1.0f, "Flag off (SMB1): no slide, falls at full speed");
        fall(true, true, d, vxK);
        CHECK(vxK < -1.0f, "Wall jump kicks away from the wall and blocks steering back for a moment");
    }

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
    // Changed from 30 / 42 ticks: Mario's DecelWalk is 0.075 in the Demo (Mario factory override of the base 0.05).
    const int coastC = coast(Player::PhysicsMode::Classic), coast3 = coast(Player::PhysicsMode::SMB3);
    std::printf("coast: classic %d ticks, SMB3 %d ticks\n", coastC, coast3);
    CHECK(std::abs(coastC - 20) <= 1, "Classic coasts to a stop from walk speed in about 20 ticks (1.5 / 0.075)");
    CHECK(std::abs(coast3 - 28) <= 1, "SMB3 coasts longer (DecelWalk x 0.725 -> about 28 ticks)");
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

    // ---- Demo 2.1 ground rules (walk 005d80a0) ----
    auto near = [](float a, float b) { return std::fabs(a - b) < 1e-4f; };
    auto settled = [](Player& p, bool classicPack = false, Player::PhysicsMode m = Player::PhysicsMode::Classic) {
        p.setPhysicsMode(m);
        p.setClassicPack(classicPack);
        p.spawn(100, 320);
        PlayerInput none;
        for (int i = 0; i < 2; ++i) p.tick(none, floorAt, 0.33f);
    };
    {
        Player p; settled(p);
        PlayerInput in; in.right = true;
        p.tick(in, floorAt, 0.33f);
        CHECK(near(p.vx(), 0.05f * (1.0f - 1.0f / 7.5f)), "Ground accel curve: first tick from rest = AccelWalk x (1 - 1/7.5)");
        float maxV = 0;
        for (int i = 0; i < 120; ++i) { p.tick(in, floorAt, 0.33f); if (i > 60) maxV = std::max(maxV, p.vx()); }
        CHECK(maxV > 1.5f && maxV < 1.56f, "Walk speed hovers just above MaxWalkSpeed 1.5 (overshoot, ease down accel x 0.2)");
    }
    {
        Player p; settled(p);
        PlayerInput in; in.left = true;
        for (int i = 0; i < 12; ++i) p.tick(in, floorAt, 0.33f);  // about -0.55, facing left
        in = {}; in.right = true;
        p.tick(in, floorAt, 0.33f);  // back pressed: slow down, turn round (no skid below 1.0)
        const float before = p.vx();
        p.tick(in, floorAt, 0.33f);  // forward now, still moving backwards: +0.2
        CHECK(p.facing() > 0 && near(p.vx() - before, 0.2f), "Forward held while moving backwards: +0.2 a tick");
    }
    {
        Player p; settled(p);
        PlayerInput in; in.right = true; in.run = true;
        float maxV = 0;
        for (int i = 0; i < 150; ++i) { p.tick(in, floorAt, 0.33f); if (i > 100) maxV = std::max(maxV, p.vx()); }
        CHECK(maxV > 3.125f && maxV < 3.2f, "Run max outside the Classic pack is MaxRunSpeedNonClassic 3.125");
        const float v = p.vx();
        in.run = false;
        p.tick(in, floorAt, 0.33f);
        CHECK(near(p.vx(), v - (v - 1.5f) * 0.5f), "Letting go of run above max: slow down by half the excess");
        Player c; settled(c, true);
        in.run = true; maxV = 0;
        for (int i = 0; i < 150; ++i) { c.tick(in, floorAt, 0.33f); if (i > 100) maxV = std::max(maxV, c.vx()); }
        CHECK(maxV > 3.0f && maxV < 3.08f, "Classic pack run max is MaxRunSpeedClassic 3.0");
    }

    // ---- Air control (005e42d0) ----
    auto airStep = [&](bool classicPack, bool run, int ticks) {
        Player p; settled(p, classicPack);
        PlayerInput in; in.jump = true;
        p.tick(in, floorAt, 0.33f);  // standing jump
        in.right = true; in.run = run;
        float first = -1;
        for (int i = 0; i < ticks && !p.onGround(); ++i) { p.tick(in, floorAt, 0.33f); if (first < 0) first = p.vx(); }
        return std::make_pair(first, p.vx());
    };
    {
        auto a = airStep(false, false, 1);
        CHECK(near(a.first, 0.08f), "Air accel = MaxAccelOnAir - |vx| / 100 (0.08 from rest)");
        auto c = airStep(true, false, 1);
        CHECK(near(c.first, 0.05f), "Classic pack air accel = AccelOnAirClassic 0.05");
        auto m = airStep(false, false, 50);
        CHECK(m.second > 1.25f && m.second < 1.33f, "Air max = MaxSpeedOnAirNormalJump 1.25");
        auto r = airStep(false, true, 50);
        CHECK(r.second > 2.1875f && r.second < 2.27f, "Run held in the air: max = (1.25 + 3.125) / 2");
    }
    {
        auto turnInAir = [&](Player::PhysicsMode m) {
            Player p; settled(p, false, m);
            PlayerInput in; in.jump = true; in.right = true;
            p.tick(in, floorAt, 0.33f);
            in.right = false; in.left = true;
            for (int i = 0; i < 3; ++i) p.tick(in, floorAt, 0.33f);
            return p.facing();
        };
        CHECK(turnInAir(Player::PhysicsMode::Classic) > 0 && turnInAir(Player::PhysicsMode::SMB3) < 0,
              "Classic keeps facing in the air; SMB3 turns to the held direction");
    }

    // ---- Jump release (005dbcb0) ----
    {
        auto tapPeak = [&](bool classicPack, int hold) {
            Player p; settled(p, classicPack);
            PlayerInput in;
            float top = p.y();
            for (int t = 0; t < 200; ++t) {
                in.jump = t < hold;
                p.tick(in, floorAt, 0.33f);
                top = std::min(top, p.y());
                if (t > 2 && p.onGround()) break;
            }
            return 320 - top;
        };
        CHECK(tapPeak(false, 1) < tapPeak(true, 1) - 2, "A 1-tick tap is shorter outside the Classic pack (no 2-tick release delay)");
        CHECK(tapPeak(false, 20) < tapPeak(false, 60) - 2, "Release after 20 ticks still cuts the jump (hold window 27)");
    }

    // ---- Water ----
    auto inWaterAll = [](float, float) { return true; };
    {
        auto waterWalk = [&](Player::PhysicsMode m) {
            Player p; p.setWater(inWaterAll); settled(p, false, m);
            for (int i = 0; i < 60; ++i) p.tick({}, floorAt, 0.33f);  // sink to the bottom
            PlayerInput in; in.right = true; in.run = true;
            float maxV = 0;
            for (int i = 0; i < 150; ++i) { p.tick(in, floorAt, 0.33f); if (i > 100) maxV = std::max(maxV, p.vx()); }
            return maxV;
        };
        const float c = waterWalk(Player::PhysicsMode::Classic), s3 = waterWalk(Player::PhysicsMode::SMB3),
                    sw = waterWalk(Player::PhysicsMode::SMW);
        std::printf("water walk max: classic %.3f, SMB3 %.3f, SMW %.3f\n", c, s3, sw);
        CHECK(c > 1.0f && c < 1.06f, "Water walk max: Classic 1.5 / 1.5 = 1.0 (run off in water)");
        CHECK(s3 > 0.75f && s3 < 0.81f, "Water walk max: SMB3 1.5 x 0.5 = 0.75");
        CHECK(sw > 0.6f && sw < 0.66f, "Water walk max: SMW 1.5 / 2.5 = 0.6");
    }
    auto onBottom = [&](Player& p, Player::PhysicsMode m) {
        p.setWater(inWaterAll); settled(p, false, m);
        for (int i = 0; i < 60; ++i) p.tick({}, floorAt, 0.33f);
    };
    {
        Player c; onBottom(c, Player::PhysicsMode::Classic);
        PlayerInput in; in.jump = true;
        c.tick(in, floorAt, 0.33f);
        CHECK(c.swimming() && near(c.vy(), -2.0f), "Classic swim stroke: vy -2.0");
        Player s; onBottom(s, Player::PhysicsMode::SMB3);
        s.tick(in, floorAt, 0.33f);
        CHECK(near(s.vy(), -1.43f), "SMB3 stroke from the bottom: -1.43");
        Player u; onBottom(u, Player::PhysicsMode::SMB3);
        in.up = true;
        u.tick(in, floorAt, 0.33f);
        CHECK(near(u.vy(), -2.5f), "SMB3 stroke from the bottom holding up: -2.5");
        // Mid-water strokes (vy <= 0.5): up -1.6, down -0.75, else -1.43.
        PlayerInput none;
        u.tick(none, floorAt, 0.33f);
        PlayerInput up; up.jump = true; up.up = true;
        u.tick(up, floorAt, 0.33f);
        CHECK(near(u.vy(), -1.6f), "SMB3 mid-water stroke holding up: -1.6");
        u.tick(none, floorAt, 0.33f);
        PlayerInput dn; dn.jump = true; dn.down = true;
        u.tick(dn, floorAt, 0.33f);
        CHECK(near(u.vy(), -0.75f), "SMB3 mid-water stroke holding down: -0.75");
    }
    {
        auto sinkStep = [&](Player::PhysicsMode m) {
            Player p; p.setWater(inWaterAll); p.setPhysicsMode(m);
            p.spawn(100, 200);
            p.tick({}, floorAt, 0.33f);
            const float a = p.vy();
            p.tick({}, floorAt, 0.33f);
            return p.vy() - a;
        };
        CHECK(near(sinkStep(Player::PhysicsMode::Classic), 0.75f * 0.25f * 0.33f), "Classic sink gravity 0.75 (x 0.25 in water)");
        CHECK(near(sinkStep(Player::PhysicsMode::SMB3), 0.4f * 0.25f * 0.33f), "SMB3 sink gravity 0.4 (x 0.25 in water)");
        CHECK(near(sinkStep(Player::PhysicsMode::SMW), 0.35f * 0.25f * 0.33f), "SMW sink gravity 0.35 (x 0.25 in water)");
        Player p; p.setWater(inWaterAll);
        auto deep = [](int, int ty) { return ty >= 200 ? TileCollision::Solid : TileCollision::None; };
        p.spawn(100, 32);
        float maxVy = 0;
        for (int i = 0; i < 300; ++i) { p.tick({}, deep, 0.33f); maxVy = std::max(maxVy, p.vy()); }
        CHECK(maxVy <= 2.0f + 1e-4f && maxVy > 1.9f, "Sinking tops out at 2.0 (gravity max 4 x 0.5 in water)");
    }
    {
        // Swim horizontally: max 1.0; the turn tick is asymmetric (right->left -0.01, left->right +0.1).
        Player p; p.setWater(inWaterAll);
        auto deep = [](int, int ty) { return ty >= 200 ? TileCollision::Solid : TileCollision::None; };
        p.spawn(100, 32);
        PlayerInput in; in.right = true;
        float maxV = 0;
        for (int i = 0; i < 60; ++i) { p.tick(in, deep, 0.33f); maxV = std::max(maxV, p.vx()); }
        CHECK(maxV > 0.99f && maxV < 1.06f, "Swim max speed 1.0");
        in = {}; in.left = true;
        const float v0 = p.vx();
        p.tick(in, deep, 0.33f);
        CHECK(p.facing() < 0 && near(p.vx() - v0, -0.01f), "Swim turn from right: accel x 0.2 that tick");
        for (int i = 0; i < 60; ++i) p.tick(in, deep, 0.33f);
        in = {}; in.right = true;
        const float v1 = p.vx();
        p.tick(in, deep, 0.33f);
        CHECK(p.facing() > 0 && near(p.vx() - v1, 0.1f), "Swim turn from left: accel x 2 that tick");
    }
    {
        // Leaving the water within 12 ticks of a stroke: vy -= 4.5 (no faster than -5.5).
        auto exitVy = [&](float feetY) {
            Player p; p.setWater([](float, float y) { return y >= 200; });
            p.spawn(100, feetY);
            p.tick({}, floorAt, 0.33f);
            PlayerInput in; in.jump = true;
            p.tick(in, floorAt, 0.33f);
            float minVy = 0;
            for (int i = 0; i < 40; ++i) { p.tick({}, floorAt, 0.33f); minVy = std::min(minVy, p.vy()); }
            return minVy;
        };
        const float nearSurface = exitVy(215), deepDown = exitVy(250);
        std::printf("water exit: near surface min vy %.2f, from deep %.2f\n", nearSurface, deepDown);
        CHECK(nearSurface < -5.1f && nearSurface > -5.2f, "Stroke out of the water: jump out boost (vy -= 4.5, capped -5.5, then +0.33 fall gravity)");
        CHECK(deepDown > -2.1f, "Reaching the surface long after the stroke: no boost");
    }
    // Slopes (our own, Inferred): 45 deg "/" steps (10,19) (11,18) (12,17), flat ground from column 13 at row 17.
    {
        auto steep = [](int tx, int ty) {
            if (tx == 10 && ty == 19) return TileCollision::SlopeSteepUp;
            if (tx == 11 && ty == 18) return TileCollision::SlopeSteepUp;
            if (tx == 12 && ty == 17) return TileCollision::SlopeSteepUp;
            if (tx >= 13) return ty >= 17 ? TileCollision::Solid : TileCollision::None;
            return ty >= 20 ? TileCollision::Solid : TileCollision::None;
        };
        Player p;
        p.spawn(100, 320);
        PlayerInput in; in.right = true;
        for (int i = 0; i < 2; ++i) p.tick(in, steep, 0.33f);
        bool airborne = false;
        float prevY = p.y();
        for (int i = 0; i < 400 && p.x() < 260; ++i) {
            p.tick(in, steep, 0.33f);
            if (!p.onGround()) airborne = true;
            if (std::fabs(p.y() - prevY) > 3.01f) airborne = true;  // 45 deg at walking speed: never more than the speed
            prevY = p.y();
        }
        std::printf("steep slope up: x %.1f y %.1f\n", p.x(), p.y());
        CHECK(p.x() >= 260 && std::fabs(p.y() - 272.0f) < 0.01f && p.onGround(), "Walking up a 45 deg slope onto the flat top ends on the top (y 272)");
        CHECK(!airborne, "Walking up a 45 deg slope stays on the ground and never jumps in y");
        PlayerInput back; back.left = true;
        airborne = false;
        for (int i = 0; i < 400 && p.x() > 120; ++i) {
            p.tick(back, steep, 0.33f);
            if (!p.onGround()) airborne = true;
        }
        std::printf("steep slope down: x %.1f y %.1f\n", p.x(), p.y());
        CHECK(std::fabs(p.y() - 320.0f) < 0.01f && p.onGround(), "Walking back down the slope ends on the low floor (y 320)");
        CHECK(!airborne, "Walking down a 45 deg slope sticks to it");
        Player q;
        q.spawn(11 * 16 + 8, 200);  // falls onto the middle of the slope: surface at local x 8 of tile (11,18) = 288+8
        for (int i = 0; i < 100; ++i) q.tick({}, steep, 0.33f);
        CHECK(q.onGround() && std::fabs(q.y() - 296.0f) < 0.01f, "Falling onto a 45 deg slope lands on its surface (y 296 at the tile middle)");
    }
    // Gentle 2:1 slope: low half (10,19), high half (11,19), flat ground from column 12 at row 19.
    {
        auto gentle = [](int tx, int ty) {
            if (tx == 10 && ty == 19) return TileCollision::SlopeGentleUpLow;
            if (tx == 11 && ty == 19) return TileCollision::SlopeGentleUpHigh;
            if (tx >= 12) return ty >= 19 ? TileCollision::Solid : TileCollision::None;
            return ty >= 20 ? TileCollision::Solid : TileCollision::None;
        };
        Player p;
        p.spawn(100, 320);
        PlayerInput in; in.right = true;
        for (int i = 0; i < 300 && p.x() < 240; ++i) p.tick(in, gentle, 0.33f);
        CHECK(p.onGround() && std::fabs(p.y() - 304.0f) < 0.01f, "Walking up a gentle slope (2 tiles wide, 1 high) ends on the top (y 304)");
        for (float fx : {168.0f, 176.0f, 184.0f}) {  // one straight line across both halves: 1 up per 2 across
            Player q;
            q.spawn(fx, 200);
            for (int i = 0; i < 100; ++i) q.tick({}, gentle, 0.33f);
            const float want = 304.0f + 16.0f - (fx - 160.0f) / 2.0f;  // tile row 19 top 304, rises 1 px per 2 px from x 160
            std::printf("gentle line x %.0f: y %.2f want %.2f\n", fx, q.y(), want);
            CHECK(q.onGround() && std::fabs(q.y() - want) < 0.6f, "Gentle slope is one straight line across both tiles");
        }
    }
    // Smoothness on long ramps (ours): up and down a 4-tile 45 deg ramp and a 4-pair (8 tile) gentle ramp, flat ground at
    // both ends. Every tick: on the ground, and y changes by no more than the x change times the slope (+ epsilon).
    for (int kind = 0; kind < 2; ++kind) {
        const bool steep = kind == 0;
        const int n = steep ? 4 : 8;  // ramp tiles; flat top at x = 10 + n
        const int topRow = steep ? 16 : 19;  // flat top row; floor row 20
        auto ramp = [&](int tx, int ty) {
            const int i = tx - 10;
            if (i >= 0 && i < n) {
                if (steep) {
                    if (ty == 19 - i) return TileCollision::SlopeSteepUp;
                    return ty > 19 - i ? TileCollision::Solid : TileCollision::None;
                }
                const int row = 19 - i / 2;
                if (ty == row) return (i % 2 == 0) ? TileCollision::SlopeGentleUpLow : TileCollision::SlopeGentleUpHigh;
                return ty > row ? TileCollision::Solid : TileCollision::None;
            }
            if (i >= n) return ty >= (steep ? 20 - n : 20 - n / 2) ? TileCollision::Solid : TileCollision::None;
            return ty >= 20 ? TileCollision::Solid : TileCollision::None;
        };
        (void)topRow;
        const float slope = steep ? 1.0f : 0.5f;
        for (int dir = 0; dir < 2; ++dir) {
            Player p;
            const float topY = steep ? 320.0f - 16.0f * n : 320.0f - 8.0f * n;
            if (dir == 0) p.spawn(100, 320); else p.spawn((10 + n) * 16 + 60, topY);
            PlayerInput in; in.right = dir == 0; in.left = dir == 1; in.run = true;
            for (int i = 0; i < 3; ++i) p.tick(in, ramp, 0.33f);
            float px = p.x(), py = p.y(), worst = 0;
            bool air = false;
            for (int i = 0; i < 600; ++i) {
                p.tick(in, ramp, 0.33f);
                if (!p.onGround()) air = true;
                worst = std::max(worst, std::fabs(p.y() - py) - std::fabs(p.x() - px) * slope);
                px = p.x(); py = p.y();
                if (dir == 0 && p.x() > (10 + n) * 16 + 40) break;
                if (dir == 1 && p.x() < 100) break;
            }
            std::printf("ramp %s %s: end y %.2f, worst jump over slope %.3f\n", steep ? "45" : "gentle", dir ? "down" : "up", p.y(), worst);
            CHECK(!air, "Walking a long ramp never leaves the ground");
            CHECK(worst < 0.05f, "Walking a long ramp: y follows the slope line every tick (no steps)");
            CHECK(std::fabs(p.y() - (dir == 0 ? topY : 320.0f)) < 0.01f, "Walking a long ramp ends flat on the far side");
        }
    }
    // Jumping off and onto ramps (ours): from the middle of a 4-tile 45 deg / 8-tile gentle ramp, going up and going down.
    // Same jump height as on flat ground, never stuck on take-off, lands on the line (no snap over 1 px).
    for (int kind = 0; kind < 2; ++kind) {
        const bool steep = kind == 0;
        const int n = steep ? 4 : 8;
        const float topY = steep ? 320.0f - 16.0f * n : 320.0f - 8.0f * n;
        auto ramp = [&](int tx, int ty) {
            const int i = tx - 10;
            if (i >= 0 && i < n) {
                if (steep) {
                    if (ty == 19 - i) return TileCollision::SlopeSteepUp;
                    return ty > 19 - i ? TileCollision::Solid : TileCollision::None;
                }
                const int row = 19 - i / 2;
                if (ty == row) return (i % 2 == 0) ? TileCollision::SlopeGentleUpLow : TileCollision::SlopeGentleUpHigh;
                return ty > row ? TileCollision::Solid : TileCollision::None;
            }
            if (i >= n) return ty >= (steep ? 20 - n : 20 - n / 2) ? TileCollision::Solid : TileCollision::None;
            return ty >= 20 ? TileCollision::Solid : TileCollision::None;
        };
        auto lineY = [&](float x) {
            const float y = 320.0f - (x - 160.0f) * (steep ? 1.0f : 0.5f);
            return std::max(topY, std::min(320.0f, y));
        };
        // Flat reference: same walk, same jump, no ramp.
        auto flatPeak = [&](bool right) {
            Player p;
            p.spawn(400, 320);
            PlayerInput in; in.right = right; in.left = !right;
            for (int i = 0; i < 40; ++i) p.tick(in, floorAt, 0.33f);
            const float y0 = p.y();
            float top = y0;
            for (int t = 0; t < 120; ++t) { in.jump = t < 60; p.tick(in, floorAt, 0.33f); top = std::min(top, p.y()); if (t > 2 && p.onGround()) break; }
            return y0 - top;
        };
        for (int dir = 0; dir < 2; ++dir) {  // 0: up the ramp (right), 1: down the ramp (left)
            Player p;
            if (dir == 0) p.spawn(150, 320); else p.spawn((10 + n) * 16 + 8, topY);
            PlayerInput in; in.right = dir == 0; in.left = dir == 1;
            for (int i = 0; i < 40; ++i) p.tick(in, ramp, 0.33f);
            const float y0 = p.y();
            const bool onRamp = p.onGround() && std::fabs(p.y() - lineY(p.x())) < 0.01f && p.y() < 320.0f && p.y() > topY;
            CHECK(onRamp, "Jump test starts in the middle of the ramp, on the line");
            float top = y0, prevY = y0;
            bool stuck = false, landed = false;
            float snap = 0;
            for (int t = 0; t < 160; ++t) {
                in.jump = t < 60;
                p.tick(in, ramp, 0.33f);
                if (t == 0 || t == 1) stuck = stuck || p.onGround();  // still grounded right after the press: eaten jump
                top = std::min(top, p.y());
                if (t > 2 && p.onGround()) {
                    snap = std::fabs(p.y() - lineY(p.x()));
                    landed = true;
                    (void)prevY;
                    break;
                }
                prevY = p.y();
            }
            const float peak = y0 - top, ref = flatPeak(dir == 0);
            std::printf("jump %s %s: peak %.2f (flat %.2f), landing snap %.3f\n", steep ? "45" : "gentle", dir ? "down" : "up", peak, ref, snap);
            CHECK(!stuck, "Jumping off a ramp is not eaten by the ground snap");
            CHECK(std::fabs(peak - ref) < 0.6f, "Jump height from a ramp equals the flat-ground jump");
            CHECK(landed && snap < 1.0f, "Landing on a ramp meets the line (no snap over 1 px)");
        }
    }
    // Fuzz (ours): random runs, jumps and falls over 45 deg and gentle ramps, both directions. The feet never end below the
    // slope line, and the body never ends inside solid blocks beyond the slope-end pass allowance.
    {
        unsigned rng = 12345;
        auto rnd = [&](int m) { rng = rng * 1664525u + 1013904223u; return static_cast<int>((rng >> 8) % static_cast<unsigned>(m)); };
        int belowLine = 0, inSolid = 0, ticks = 0;
        float worstBelow = 0, worstSolid = 0;
        for (int run = 0; run < 800; ++run) {
            const bool steep = run % 2 == 0;
            const int n = steep ? 4 + rnd(3) : 6 + 2 * rnd(3);
            auto coll = [&](int tx, int ty) { return rampTile(steep, n, tx, ty); };
            Player p;
            const float sx = 60.0f + rnd(300);
            p.spawn(sx, run % 4 < 2 ? std::min(40.0f + rnd(200), rampLine(steep, n, sx) - 20.0f) : rampLine(steep, n, sx));  // above the ramp (falls in) or on it / on the floor beside it
            PlayerInput in;
            int hold = 0, jumpHold = 0;
            for (int t = 0; t < 900; ++t) {
                if (hold-- <= 0) {
                    hold = 5 + rnd(40);
                    const int d = rnd(3);
                    in.left = d == 0; in.right = d == 1;
                    in.run = rnd(2) == 0;
                    in.down = rnd(6) == 0;
                }
                if (jumpHold-- <= 0) { in.jump = rnd(3) == 0; jumpHold = 3 + rnd(40); }
                p.tick(in, coll, 0.33f);
                ++ticks;
                const float line = rampLine(steep, n, p.x());
                if (p.y() > line + 0.05f) { ++belowLine; worstBelow = std::max(worstBelow, p.y() - line); if (belowLine < 4) std::printf("  below line: run %d t %d x %.2f y %.2f line %.2f vx %.2f vy %.2f\n", run, t, p.x(), p.y(), line, p.vx(), p.vy()); }
                // Body box vs solid tiles (allowance: the front edge may sit in the flat block beside the ramp's top, up to half the body width).
                const float x0 = p.x() - Player::kHalfWidth + 0.01f, x1 = p.x() + Player::kHalfWidth - 0.01f;
                const float y0 = p.y() - p.height() + 0.01f, y1 = p.y() - 0.01f;
                for (int ty = static_cast<int>(std::floor(y0 / 16)); ty <= static_cast<int>(std::floor(y1 / 16)); ++ty)
                    for (int tx = static_cast<int>(std::floor(x0 / 16)); tx <= static_cast<int>(std::floor(x1 / 16)); ++tx) {
                        if (tx < 0 || coll(tx, ty) != TileCollision::Solid) continue;
                        const float ox = std::min(x1, tx * 16.0f + 16) - std::max(x0, tx * 16.0f);
                        const float oy = std::min(y1, ty * 16.0f + 16) - std::max(y0, ty * 16.0f);
                        const float depth = oy;
                        if (ox > 6.2f && oy > 0.5f) { ++inSolid; worstSolid = std::max(worstSolid, depth); if (inSolid < 4) std::printf("  in solid: run %d t %d x %.2f y %.2f tile %d,%d depth %.2f\n", run, t, p.x(), p.y(), tx, ty, depth); }
                    }
            }
        }
        std::printf("fuzz: %d ticks, below line %d (worst %.2f), inside solid %d (worst %.2f)\n", ticks, belowLine, worstBelow, inSolid, worstSolid);
        CHECK(belowLine == 0, "Fuzz: the feet never end below the slope line");
        CHECK(inSolid == 0, "Fuzz: the body never ends inside solid blocks");
    }
    // Landing fuzz (ours): hard falls (vy up to 14) with sideways speed onto 45 deg and gentle ramps, including their ends
    // and joins. Landing puts the feet exactly on the line (or the flat top) and never below it.
    {
        unsigned rng = 777;
        auto rnd = [&](int m) { rng = rng * 1664525u + 1013904223u; return static_cast<int>((rng >> 8) % static_cast<unsigned>(m)); };
        int bad = 0, lands = 0;
        float worst = 0;
        for (int run = 0; run < 4000; ++run) {
            const bool steep = run % 2 == 0;
            const int n = steep ? 3 + rnd(4) : 4 + 2 * rnd(3);
            auto coll = [&](int tx, int ty) { return rampTile(steep, n, tx, ty); };
            Player p;
            const float sx = 140.0f + rnd(static_cast<int>(16 * n + 120));  // from before the ramp to past its top
            p.spawn(sx, rampLine(steep, n, sx) - 8.0f - rnd(90));
            p.push((rnd(7) - 3) * 1.0f, 2.0f + rnd(13));
            PlayerInput in;
            for (int t = 0; t < 60; ++t) {
                p.tick(in, coll, 0.33f);
                const float line = rampLine(steep, n, p.x());
                if (p.y() > line + 0.05f) { ++bad; worst = std::max(worst, p.y() - line); if (bad < 4) std::printf("  sunk: run %d t %d x %.2f y %.2f line %.2f vy %.2f\n", run, t, p.x(), p.y(), line, p.vy()); }
                if (p.onGround()) {
                    ++lands;
                    if (std::fabs(p.y() - line) > 0.05f) { ++bad; worst = std::max(worst, std::fabs(p.y() - line)); if (bad < 4) std::printf("  off line: run %d x %.2f y %.2f line %.2f\n", run, p.x(), p.y(), line); }
                    break;
                }
            }
        }
        std::printf("landing fuzz: %d landings, bad %d (worst %.2f)\n", lands, bad, worst);
        CHECK(bad == 0 && lands > 3500, "Landing fuzz: hard falls end exactly on the line, never below it");
    }
    // ---- Power-up movement (game/player/PowerUp.h; the rules are ours, the constants marked in Player.h) ----
    {
        Player p;
        p.spawn(100, 320);
        PlayerInput in;
        for (int i = 0; i < 2; ++i) p.tick(in, floorAt, 0.33f);   // settle (no jump yet)
        p.setFloat(true);
        in.jump = true;
        float worstFall = 0.0f;
        bool sawFall = false;
        for (int i = 0; i < 300 && !(i > 4 && p.onGround()); ++i) {
            p.tick(in, floorAt, 0.33f);
            if (p.vy() > 0) { sawFall = true; worstFall = std::max(worstFall, p.vy()); }
        }
        CHECK(sawFall && worstFall <= Player::kFloatFallSpeed + 0.001f,
              "Raccoon float: holding jump caps the fall speed");
    }
    {
        auto noTiles = [](int, int) { return TileCollision::None; };
        auto water = [](float, float) { return true; };
        Player plain;
        plain.setWater(water);
        plain.spawn(100, 320);
        Player frog;
        frog.setWater(water);
        frog.setFrog(true);
        frog.spawn(100, 320);
        PlayerInput in;
        in.right = true;
        for (int i = 0; i < 120; ++i) {
            plain.tick(in, noTiles, 0.33f);
            frog.tick(in, noTiles, 0.33f);
        }
        std::printf("swim max: normal %.2f, frog %.2f\n", plain.vx(), frog.vx());
        CHECK(frog.vx() > plain.vx() + 0.5f && frog.vx() > 1.7f,
              "Frog Suit swims faster (1.75 vs 1.0 px/tick)");
    }
    {
        Player p;
        p.spawn(100, 320);
        p.setExtraJumps(1);
        PlayerInput in;
        for (int i = 0; i < 2; ++i) p.tick(in, floorAt, 0.33f);
        in.jump = true;
        for (int i = 0; i < 12; ++i) p.tick(in, floorAt, 0.33f);
        in.jump = false;
        p.tick(in, floorAt, 0.33f);
        in.jump = true;
        p.tick(in, floorAt, 0.33f);
        CHECK(p.vy() < -1.0f, "Cloud / Bubble: a second jump in the air pushes Mario up again");
        CHECK(!p.onGround(), "The extra jump does not put Mario back on the floor");
    }
    {
        // Propeller (Demo 2.1 state 0x1f needs Up held + Jump pressed [C]): Up + Jump spins upward; a plain jump is the
        // normal jump, same rise and apex as without the suit.
        auto jumpWith = [&](bool propeller, bool up, int& rising, float& apex) {
            Player p;
            p.spawn(100, 320);
            p.setPropeller(propeller);
            PlayerInput in;
            for (int i = 0; i < 2; ++i) p.tick(in, floorAt, 0.33f);
            in.jump = true;
            in.up = up;
            rising = 0;
            apex = p.y();
            for (int i = 0; i < 120 && !(i > 4 && p.onGround()); ++i) {
                p.tick(in, floorAt, 0.33f);
                if (p.vy() < 0) ++rising;
                apex = std::min(apex, p.y());
            }
        };
        int rPlain = 0, rProp = 0, rSpin = 0;
        float aPlain = 0, aProp = 0, aSpin = 0;
        jumpWith(false, false, rPlain, aPlain);
        jumpWith(true, false, rProp, aProp);
        jumpWith(true, true, rSpin, aSpin);
        std::printf("propeller: plain %d ticks apex %.1f, propeller jump %d apex %.1f, up+jump %d apex %.1f\n", rPlain, aPlain,
                    rProp, aProp, rSpin, aSpin);
        CHECK(rProp == rPlain && std::fabs(aProp - aPlain) < 0.001f, "Propeller: a plain jump is the normal jump");
        CHECK(rSpin >= 25 && aSpin <= aPlain - 32.f, "Propeller: Up + Jump spins upward for a while");
        Player p;
        p.spawn(100, 320);
        p.setPropeller(true);
        PlayerInput press{};
        for (int i = 0; i < 2; ++i) p.tick(press, floorAt, 0.33f);
        press.up = press.jump = true;
        p.tick(press, floorAt, 0.33f);
        CHECK(p.spinning(), "Propeller: boost started");
        auto respawn = p;
        respawn.spawn(100, 160);
        CHECK(!respawn.spinning(), "Propeller: no boost after respawn");
        auto damaged = p;
        damaged.setPropeller(false);
        CHECK(!damaged.spinning(), "Propeller: losing suit ends boost");
        auto roof = [&](int x, int y) { return y == 16 ? TileCollision::Solid : floorAt(x, y); };
        for (int i = 0; i < 30 && p.spinning(); ++i) p.tick(press, roof, 0.33f);
        CHECK(!p.spinning() && p.vy() >= 0, "Propeller: ceiling stops thrust");
    }
    {
        // Air spin (Demo 2.1 state 0x11): vy -0.5, no gravity for 13 ticks, gravity x0.25 to tick 18, then the fall.
        // Holding a button changes nothing (FUN_005dc9b0 reads none).
        auto spinRun = [&](bool hold, float& vyAt12, int& spinTicks) {
            Player p;
            p.spawn(100, 320);
            PlayerInput in;
            for (int i = 0; i < 2; ++i) p.tick(in, floorAt, 0.33f);
            in.jump = true;
            for (int i = 0; i < 20; ++i) p.tick(in, floorAt, 0.33f);  // up in the air
            in.jump = hold;
            in.spin = hold;
            p.startAirSpin();
            spinTicks = 0;
            vyAt12 = 0;
            for (int i = 0; i < 40 && p.airSpinning(); ++i) {
                p.tick(in, floorAt, 0.33f);
                ++spinTicks;
                if (spinTicks == 12) vyAt12 = p.vy();
            }
        };
        float vHold = 0, vFree = 0;
        int tHold = 0, tFree = 0;
        spinRun(true, vHold, tHold);
        spinRun(false, vFree, tFree);
        std::printf("air spin: vy at tick 12 %.2f, %d ticks\n", vFree, tFree);
        CHECK(std::fabs(vFree - Player::kAirSpinVy) < 0.001f && tFree == Player::kAirSpinTicks,
              "Air spin: vy -0.5 held for 13 ticks, state lasts 18");
        CHECK(vHold == vFree && tHold == tFree, "Air spin: holding the button gives no extra height");
    }
    // Crouch state (Demo 2.1 FUN_005d7be0 [C]): Down + Left / Right does not move him; a crouch from a run slides to a stop.
    {
        for (int big = 0; big < 2; ++big)
            for (int dir = -1; dir <= 1; dir += 2) {
                Player p;
                p.setBig(big != 0);
                p.spawn(100, 320);
                PlayerInput none, duck;
                duck.down = true;
                duck.right = dir > 0;
                duck.left = dir < 0;
                for (int i = 0; i < 3; ++i) p.tick(none, floorAt, 0.33f);
                const int face0 = p.facing();
                for (int i = 0; i < 60; ++i) p.tick(duck, floorAt, 0.33f);
                CHECK(p.crouching() && p.x() == 100.0f && p.vx() == 0.0f && p.facing() == face0,
                      big ? "Crouch (big): Down + Left / Right does not walk or turn him" : "Crouch (small): Down + Left / Right does not walk or turn him");
            }
        Player p;
        p.setBig(true);
        p.spawn(100, 320);
        PlayerInput runR, duckR;
        runR.right = runR.run = true;
        duckR.down = duckR.right = duckR.run = true;
        for (int i = 0; i < 90; ++i) p.tick(runR, floorAt, 0.33f);
        const float v0 = p.vx();
        bool monotone = true, never = true;
        float prev = v0;
        int ticks = 0;
        for (; ticks < 200 && p.vx() > 0.0f; ++ticks) {
            p.tick(duckR, floorAt, 0.33f);
            monotone = monotone && p.vx() <= prev;
            never = never && p.vx() >= 0.0f;
            prev = p.vx();
        }
        std::printf("crouch slide from %.2f px/tick: stopped after %d ticks\n", v0, ticks);
        CHECK(v0 > 2.0f && p.vx() == 0.0f && monotone && never, "Crouch slide: from a run he only slows down (Right + Run held) and stops at 0");
        CHECK(std::abs(ticks - static_cast<int>(std::ceil(v0 / Player::kCrouchFriction))) <= 1, "Crouch slide: 0.05 a tick of friction (0x3d4ccccd)");
        PlayerInput none;
        for (int i = 0; i < 2; ++i) p.tick(none, floorAt, 0.33f);
        CHECK(!p.crouching(), "Crouch: letting go of Down stands him up");
        for (int i = 0; i < 30; ++i) p.tick(runR, floorAt, 0.33f);
        CHECK(p.vx() > 1.0f, "Crouch: after standing up he walks / runs again");
    }
    // Carrying (int51 playtest: "holding something and running ... really, really fast"). The original never slows or speeds
    // a carrier: Demo 2.1 walk state 005d80a0 / 7.8 ControllableObject::vfunction60 multiply the max by 0.33 only when the held
    // object's "heavy" query (Demo slot 0x3bc, 7.8 slot 0x2e0) says yes, and every game object answers no (all vtables point at
    // a "return 0" stub: Demo 0044e200, 7.8 00432950) [C]. So the run max while carrying is the plain run max. The Player has no
    // carry input at all, so a carrier runs exactly like a runner; what looked fast was the CarryRun legs, which turned one frame
    // a tick. The picker gives CarryRun the walk animations' counter and delay [C]: same timing as Run.
    {
        for (const bool same : {false, true}) {
            const playeranim::Timing run = playeranim::timing("Run", -1, same), carry = playeranim::timing("CarryRun", -1, same);
            CHECK(carry.delay == run.delay && carry.stepCounter == run.stepCounter && !carry.once,
                  same ? "Carry run: CarryRun is timed like Run (same-speed styles: delay 2, tick counter)"
                       : "Carry run: CarryRun is timed like Run (delay 1, walk step counter, not one frame a tick)");
        }
        CHECK(playeranim::framesPerSecond(playeranim::timing("CarryRun", -1, false), playeranim::walkPeriod(3.0f)) <= 30.0,
              "Carry run: at full run speed the CarryRun legs turn at most 30 frames a second (was 60)");
        Player a;
        a.spawn(100, 320);
        PlayerInput runR;
        runR.right = runR.run = true;
        float maxV = 0;
        for (int i = 0; i < 240; ++i) { a.tick(runR, floorAt, 0.33f); maxV = std::max(maxV, a.vx()); }
        CHECK(maxV <= a.properties().maxRunSpeedNonClassic + 0.25f, "Carry run: the run never passes the run max (+ the walk state's ease band)");
    }
    // Peach (8.3.2 PeachCharacterDefine 005c0dad and float state 005df3b0 [C]).
    {
        const PhysicalProperties pp = PhysicalProperties::forCharacter("Peach");
        CHECK(pp.accelWalk == 0.04f && pp.accelRun == 0.07f && pp.maxWalkSpeed == 1.4f && pp.jumpSpeed == -3.9f && pp.midAirFloat, "Peach: 8.3.2's own numbers");
        CHECK(!PhysicalProperties{}.midAirFloat && !PhysicalProperties::forCharacter("Luigi").midAirFloat, "Peach: nobody else floats");
        auto air = [&](bool peach, int hold, float& reach) {
            Player p;
            p.setProperties(peach ? pp : PhysicalProperties{});
            p.spawn(100, 320);
            PlayerInput none, in;
            for (int i = 0; i < 3; ++i) p.tick(none, floorAt, 0.33f);
            in.jump = in.right = true;
            int t = 0, floated = 0;
            do {
                in.jump = t < hold;
                p.tick(in, floorAt, 0.33f);
                floated += p.peachFloating();
                ++t;
            } while (!p.onGround() && t < 400);
            reach = p.x() - 100.0f;
            CHECK(!p.peachFloating(), "Peach: the float is over once she stands");
            return std::pair<int, int>(t, floated);
        };
        float rp = 0, rm = 0, rs = 0;
        const auto [tp, fp] = air(true, 400, rp);
        const auto [tm, fm] = air(false, 400, rm);
        const auto [ts, fs] = air(true, 6, rs);
        std::printf("Peach held jump: %d ticks (%d floating), %.1f px; Mario %d ticks, %.1f px; Peach short hop %d ticks (%d floating)\n", tp, fp, rp, tm, rm, ts, fs);
        CHECK(fp == Player::kPeachFloatTicks && fm == 0, "Peach: Jump held floats for 40 ticks, once; Mario never");
        CHECK(tp > tm + 25 && rp > rm + 20, "Peach: the float carries her longer and further than Mario");
        CHECK(fs == 0, "Peach: letting go of Jump is a plain hop");
    }
    std::printf(failures ? "%d check(s) FAILED\n" : "all checks passed\n", failures);
    return failures ? 1 : 0;
}
