#pragma once
#include <algorithm>
#include <cmath>

namespace mvr {

// The in-stage camera, as in Demo 2.1 (Camera at scene+0xc4; per-frame update FUN_0059eaa0, start FUN_005c9430,
// clamp FUN_0059f400, auto-scroll FUN_00587a80; v5.22 FUN_0047c090 is the same with smaller vertical steps).
// [C] = read from the code / constants, [I] = inferred, ours = not in the original.
//
//   start      camX = px - W/2 (CanGoBack off: px - 48), camY = py - H/2, then clamp                      [C]
//   follow X   dead zone: centre +- W*0.0625 (26 px at 416); outside it dx = distance past the zone edge,
//              capped at 1024 (and at 0 to the left when CanGoBack is off); camX += dx * 0.125              [C]
//   follow Y   dead zone centre +- H*0.0625 (15 px); up only while py < (levelH - 16 - H) + 48, so jumps in the
//              bottom screen don't move it; down never when CanGoDown is off; a one-page-high level never
//              scrolls up; dy capped at +-64; camY += dy * 0.125 (at most 8 px a frame)                     [C]
//   auto-scroll AutoScroll 1-6: X 0.3 / 0.5 / 1 / 2 / 3 / 4 px a frame; 7-12: Y -0.1 / -0.15 / -0.3 / -0.5 /
//              -1 / -2; 13: AutoScrollXSpeed / AutoScrollYSpeed; added straight, no easing; a zero axis
//              follows as usual                                                                           [C]
//              14 ("Dynamic" in the editor's list) and 15: no speed in the original's table (no case), so
//              the view just follows as with 0 (ours: no separate behaviour)                              [C]
//   push       auto-scroll right carries Mario along at the view's left edge (pushX); a solid tile
//              blocking him there is a crush (Level Viewer)                                               [guess]
//   clamp      X in [0, min(levelW, CameraStop X) - W]; Y in [0, levelH - 16 - H] (the lowest camera Y is
//              levelH - 256 at H = 240, like BgLayer FUN_006102d0)                                            [C]
//              A view taller than the level (Options > View, ours) sits on the level's bottom: Y < 0.        ours
//   target     the player's feet (+0x80 / +0x84) [I: feet, like our Player]; no look-ahead [C].
//
// Options > Camera (ours, saved as "CameraMode"): Original = everything above (the default of Demo 2.1, kept as is);
// Revival = our own follow, used by default.
//
// DELIBERATE EXCEPTION TO 1:1 PARITY (approved by Anthony, 2026-12-07): HORIZONTALLY, both camera modes use OUR
// look-ahead (followLeadX), not the original's dead zone; the vertical follow of each mode is unchanged (the default
// "Original" mode keeps the original's followY). The original's view trails Mario, so he runs close to the edge he is
// running at with almost no view ahead; ours leads him (he sits behind the middle, kLead of the width ahead). Beta 6
// (03a53366, merged 455ede78) made Original the default for parity, which brought the trailing X back. Anthony: "that
// was something that we did better. The old horizontal camera system was better because it worked better." Do not
// put the dead-zone X back in a parity pass; tests/physics_test.cpp (cameraLookAhead) pins it.
//
// Revival details: Ours, after Super Mario Maker (described from play, not traced from
// any build): the view leads Mario's walk direction by 12% of its width, so he sits behind the middle with room
// ahead; the lead builds as he runs (not on a mere turn), holds when he stops. Each tick the camera moves 15% of the way there. Every
// style can scroll back (only CanGoBack off stops it, as in the original)
//   follow Y    both: the camera follows the height Mario last landed at; jumps that land at the same height do not
//               move it. It also follows when he leaves the middle band (top 20% / bottom 20% of the view: high
//               jumps, flying, vines, swimming, falls). Eases 1/12 a frame, at most 6 px up / 8 px down a frame
//               (twice that falling out of the band). A one-screen-tall level never scrolls vertically (the clamp)
//   auto-scroll, CameraStop, CanGoDown and the clamps are the original's
//
//   pixels     the camera stays a float; the renderer rounds it once per frame and every sprite the same way
//              (LevelViewer::cameraPixel). The original truncates (int)(x - camX) [C]; rounding is ours (it
//              also interpolates between 60 Hz ticks on faster screens).
struct StageCamera {
    enum Mode { Original = 0, Revival = 1 };
    // Stage settings
    int viewW = 416, viewH = 240;
    int levelW = 0, levelH = 0;  // pixels
    double stopX = -1;           // CameraStop (MapObject 1011): the camera's right edge, -1 = none [C]
    bool canGoBack = true;       // "CanGoBack" (default on [I]: the editor's property default 1)
    bool canGoDown = true;       // "CanGoDown" (default on [I])
    int autoScroll = 0;          // "AutoScroll" 0-15
    double customX = 0, customY = 0;  // "AutoScrollXSpeed" / "AutoScrollYSpeed" (AutoScroll 13)

    double x = 0, y = 0;
    // Revival camera (ours): kept between frames by the caller (copy it back after start / followRevival).
    bool forwardOnly = false;  // unused by the Revival follow (kept for the caller); CanGoBack off stops scrolling back
    int lookDir = 1;           // walk direction (kept for the caller)
    double catchV = 0;         // the camera's fall speed while Mario dives (Revival, ours): ramps up so a fall scrolls steadily
    double anchorY = 0;        // feet height the view is following
    double velY = 0;           // the view's vertical speed in px per tick (N-18 smooth follow, critically damped)
    double lead = 0;           // current look-ahead in pixels (eases toward lookDir * viewW * kLead)
    bool smb3Vertical = false;  // SMB3-style vertical scroll (ours, SMB3 family): landing higher inside the band does not move the view
    static constexpr double kLead = 0.12, kLeadGain = 0.5;  // up to ~50 px ahead in a 416 view, built over ~100 px of running (ours)
    static constexpr double kMiddleZone = 0.04, kFollowX = 0.15;  // Revival: he stays within 4% of the middle at full run
    static constexpr double kFeetAt = 0.62, kBandTop = 0.25, kBandBottom = 0.80, kEaseY = 1.0 / 12, kUpMax = 6, kDownMax = 8;
    // Falling (ours): the view used to wait until Mario left the 20..80 % band, chase him at a quarter of the gap (up to 16 px a
    // tick), then fall back to the slow ease once he was inside the band again: a long fall scrolled in lumps ("step, step,
    // step", Anthony). Once he has dropped kDiveDepth below the height the view follows and is still falling, the view
    // follows his feet every tick, at most kDiveRamp faster each tick and at most kDiveSpeed times his fall speed.
    static constexpr double kDiveDepth = 40, kDiveRamp = 0.5, kDiveSpeed = 1.5, kDiveVy = 0.5;
    // N-18 smooth vertical (Anthony #67 band, every style but the SMB3 family): the view holds while his feet stay inside
    // kBandTop..kBandBottom of the screen, landings included (hops and 2-3 tile platforms never move it); past an edge it
    // follows just enough to keep him on that edge, through a critically damped ease (no snap, no overshoot) that reaches
    // its target in about kSmoothY seconds; kTickDt = one game tick (the game steps at a fixed 60 Hz, so the ease is the same
    // at any frame rate). kKeepTop / kKeepBottom: hard limits for his feet on screen, so a very fast move never loses him.
    static constexpr double kSmoothY = 0.30, kTickDt = 1.0 / 60, kKeepTop = 0.12, kKeepBottom = 0.94;
    // One critically damped step (the SmoothDamp form) of `pos` toward `target`; vel in px per tick. Never overshoots.
    static double smoothStep(double pos, double target, double& vel, double smoothTime = kSmoothY, double dt = kTickDt) {
        const double omega = 2.0 / smoothTime, k = omega * dt;
        const double e = 1.0 / (1.0 + k + 0.48 * k * k + 0.235 * k * k * k);
        const double change = pos - target, v = vel / dt;  // px/s
        const double temp = (v + omega * change) * dt;
        double nv = (v - omega * temp) * e;
        double out = target + (change + temp) * e;
        if ((target - pos > 0) == (out > target)) {  // no overshoot
            out = target;
            nv = 0;
        }
        vel = nv * dt;
        return out;
    }

    static constexpr double kDeadZone = 0.0625, kEase = 0.125, kMaxDX = 1024, kMaxDY = 64, kNoBackOffset = 48;

    void autoSpeed(double& sx, double& sy) const {
        static constexpr double kX[] = {0.3, 0.5, 1, 2, 3, 4};
        static constexpr double kY[] = {-0.1, -0.15, -0.3, -0.5, -1, -2};
        sx = sy = 0;
        if (autoScroll >= 1 && autoScroll <= 6) sx = kX[autoScroll - 1];
        else if (autoScroll >= 7 && autoScroll <= 12) sy = kY[autoScroll - 7];
        else if (autoScroll == 13) { sx = customX; sy = customY; }
    }
    bool scrollsRight() const {
        double sx, sy;
        autoSpeed(sx, sy);
        return sx > 0;
    }
    // Auto-scroll push (ours, [guess]): Mario's left edge cannot stay behind the view's left edge while it scrolls right.
    static double pushX(double feetX, double halfW, double camX) { return feetX - halfW < camX ? camX + halfW : feetX; }
    double maxX() const {
        const double right = stopX >= 0 ? std::min<double>(levelW, stopX) : levelW;
        return std::max(0.0, right - viewW);
    }
    double bottomY() const { return levelH - 16.0 - viewH; }  // lowest camera Y
    // Wall stop (ours, Anthony b6 #30, after Super Mario Maker; not in any original build): a tile column that is solid in
    // every row the view shows (rowTop..rowBottom, ground to ceiling, no gap) is a camera boundary. The view stops with that
    // column as its last (or first) one, so nothing past it shows; the nearest such column on each side of Mario counts.
    // As soon as a row of it opens (a broken brick, a gap) it is no wall; a pipe or door that takes Mario past it puts him on
    // its other side, where it bounds the view the other way. Mario's own side wins when two walls are closer than a screen.
    // `solid(tx, ty)`: the tile blocks from every side. Horizontal only; the vertical follow is untouched.
    // A wall only STOPS the view, it never pushes it: `prevX` is the view before this tick's follow, `camX` where the follow
    // wants it, `lastStep` the view's own move on the tick before (signed; 0 = unknown / still). Within two tiles of a wall's
    // bound (kWallZoneTiles), moving toward it, the view eases in (wallStep), so while it brakes each step is no longer than
    // the one before; it lands exactly on the bound and never moves the other way (CanGoBack off stays true). History:
    // installed Beta 6 build 9, 9, 9, 12 px a tick, then 0 (a hard stop); b8 (one-tile zone) "... 3 3 4 1 1 1 0" (late,
    // still a jolt). A column whose bound the view had already passed (it turned solid behind the edge: on/off, P-switch,
    // frozen blocks; or it became a full column as the view moved up or down) is not a wall until the view is back on its
    // side. `snap` (stage start, respawn, pipe / door exit): no easing, the bound is applied at once.
    // One tick of the braking, in "toward the wall" coordinates (the left side passes negated values): `p` the view now,
    // `t` where the follow wants it (> p), `v` the last step (>= 0), `b` the bound (> p), `zone` the braking distance.
    // On whole pixels (the view is drawn at lround(x)): from the pixel it is shown at, it moves k whole pixels, where k
    // follows a constant-deceleration curve onto the bound, sqrt(2 a d) with a = s^2 / (2 zone) (s = the follow's step: at
    // the zone's edge the curve is the follow's own speed), rounded; k is at least 1 and never more than the last step
    // (rounded; 1 when the view was still) or the distance. Whole steps from a whole pixel stay whole, and the bound is a
    // whole pixel, so it lands exactly. The view never leads the follow by half a pixel or more; when the follow itself
    // moves less than a pixel the view takes the follow's own step. The last pixel lands.
    // Example (Mario running ~3.14 px a tick into the zone): 3 3 3 3 2 2 2 2 2 2 2 1 1 1 1 1 0; follow 9 px a tick:
    // 9 8 7 6 4 3 0; from still 10 px short: 1 a tick.
    static constexpr double kWallZoneTiles = 2.0;
    static double wallStep(double p, double t, double v, double b, double zone) {
        const double s = t - p, d = b - p;
        if (s <= 0 || d <= 0) return p;
        if (d <= 1.0 + 1e-9) return s >= d ? b : p + s;  // the last pixel lands (exactly on the bound)
        const double shown = std::round(p);
        const double ds = b - shown;  // whole pixels left from where it is drawn (the bound is whole)
        const double cap = std::max(1.0, std::round(v));
        const double a = std::max(1.0, s) * std::max(1.0, s) / (2 * std::max(1.0, zone));
        const double k = std::clamp(std::round(std::sqrt(2 * a * std::max(0.0, ds))), 1.0, std::max(1.0, std::min(cap, ds)));
        double n = shown + k;
        if (n >= t + 0.5) n = std::floor(t + 0.5 - 1e-9);  // never half a pixel past the follow
        if (n <= p) return s >= d ? b : p + s;              // the follow moves under a pixel: its own step
        return std::min(n, b);
    }
    template <class Solid>
    static double wallStopX(double prevX, double camX, int viewW, double playerX, int rowTop, int rowBottom, int levelWTiles, int tile,
                            Solid solid, bool snap = false, double lastStep = 0) {
        if (rowTop > rowBottom || levelWTiles <= 0 || tile <= 0) return camX;
        auto wall = [&](int tx) {
            for (int ty = rowTop; ty <= rowBottom; ++ty)
                if (!solid(tx, ty)) return false;
            return true;
        };
        constexpr double kSlack = 0.5;  // px: a view eased up to a bound counts as on its side
        const int pt = static_cast<int>(std::floor(playerX / tile));
        const double zone = kWallZoneTiles * tile;  // the braking distance: the last two tiles before the bound
        const int rightEnd = std::min(levelWTiles - 1, static_cast<int>(std::floor((camX + viewW + zone) / tile)));
        for (int tx = std::max(0, pt + 1); tx <= rightEnd; ++tx) {
            if (!wall(tx)) continue;
            const double bound = (tx + 1) * tile - viewW;
            if (snap) {
                if (camX > bound) camX = bound;
            } else if (camX > prevX && camX > bound - zone && prevX <= bound + kSlack) {
                camX = bound <= prevX ? prevX : wallStep(prevX, camX, std::max(0.0, lastStep), bound, zone);
            }
            break;
        }
        const int leftEnd = std::max(0, static_cast<int>(std::floor((camX - zone) / tile)));
        for (int tx = std::min(levelWTiles - 1, pt - 1); tx >= leftEnd; --tx) {
            if (!wall(tx)) continue;
            const double bound = static_cast<double>(tx * tile);
            if (snap) {
                if (camX < bound) camX = bound;
            } else if (camX < prevX && camX < bound + zone && prevX >= bound - kSlack) {
                camX = bound >= prevX ? prevX : -wallStep(-prevX, -camX, std::max(0.0, -lastStep), -bound, zone);
            }
            break;
        }
        return camX;
    }
    void clamp() {
        x = std::clamp(x, 0.0, maxX());
        const double b = bottomY();
        y = b < 0 ? b : std::clamp(y, 0.0, b);  // a level shorter than the view sits on its bottom (ours)
    }
    void start(double px, double py) {
        x = canGoBack ? px - viewW / 2.0 : px - kNoBackOffset;
        y = py - viewH / 2.0;
        clamp();
    }
    // Revival camera, start of a stage / respawn: no easing, Mario in the middle.
    void startRevival(double px, double py, int facing) {
        lookDir = facing < 0 ? -1 : 1;
        catchV = 0;
        velY = 0;
        anchorY = py;
        lead = lookDir * viewW * kLead;
        x = px + lead - viewW / 2.0;
        y = py - viewH * kFeetAt;
        clamp();
    }
    // Revival camera, one 60 Hz tick. vx: Mario's speed, onGround: standing on something.
    void followRevival(double px, double py, double vx, bool onGround, double vy = 0) {
        double sx, sy;
        autoSpeed(sx, sy);
        if (sx != 0) x += sx;
        else followLeadX(px, vx);
        if (sy != 0) {
            y += sy;
            velY = 0;
        } else if (!smb3Vertical) {
            followBandY(py, onGround, vy);
        } else {
            const double minAnchor = viewH * kFeetAt;
            const double maxAnchor = std::max(minAnchor, bottomY() + viewH * kFeetAt);
            anchorY = std::clamp(anchorY, minAnchor, maxAnchor);
            const double top = y + viewH * kBandTop, bottom = y + viewH * kBandBottom;
            // A real drop, not a jump's descent: deeper than kDiveDepth below the height the view follows; once started (catchV > 0)
            // it carries on until he lands or stops falling.
            const bool diving = !onGround && vy > kDiveVy && (catchV > 0 || py > anchorY + kDiveDepth);
            // Smooth verticality (Anthony):
            // 1. Landing within a 24 px deadzone of anchorY doesn't bob the camera on tiny hills/steps.
            // 2. Jumping above the top band only nudges the camera enough to keep Mario in view (never yanks him down to 62%).
            // 3. Falling below the bottom band or diving tracks Mario smoothly down.
            const bool landMoved = onGround && (py < top || (std::fabs(py - anchorY) > 24.0 && (!smb3Vertical || py > anchorY)));
            if (landMoved || diving) {
                anchorY = py;
            } else if (py < top) {
                const double edgeAnchor = py + viewH * (kFeetAt - kBandTop);
                if (edgeAnchor < anchorY) anchorY = edgeAnchor;
            } else if (py > bottom) {
                const double edgeAnchor = py - viewH * (kBandBottom - kFeetAt);
                if (edgeAnchor > anchorY) anchorY = edgeAnchor;
            }
            anchorY = std::clamp(anchorY, minAnchor, maxAnchor);
            double dy = (anchorY - viewH * kFeetAt) - y;
            if (!canGoDown && dy > 0) dy = 0;
            const bool falling = (py > bottom || diving) && dy > 0;
            double step = dy * (falling ? 0.25 : kEaseY);
            step = std::clamp(step, -kUpMax, falling ? 2 * kDownMax : kDownMax);
            if (diving && step > 0) {
                step = std::min(step, std::min(vy * kDiveSpeed, catchV + kDiveRamp));  // ramps up, never far ahead of his fall
                catchV = step;
            } else if (!diving) {
                catchV = 0;
            }
            y += step;
        }
        clamp();
    }
    // N-18 vertical follow (every style but the SMB3 family; see kSmoothY). One tick, no auto-scroll.
    void followBandY(double py, bool onGround, double vy) {
        const double top = y + viewH * kBandTop, bottom = y + viewH * kBandBottom;
        // A real drop (the dive, kept from before): deeper than kDiveDepth below the height the view follows and still falling.
        const bool diving = !onGround && vy > kDiveVy && (catchV > 0 || py > anchorY + kDiveDepth);
        const double lo = 0, hi = std::max(0.0, bottomY());
        if (diving) {
            // Lead the fall: ease toward his feet at kFeetAt, ramping up from the view's own speed (no jerk at the start), at
            // most kDiveSpeed times his fall speed; it keeps going until he lands or stops falling.
            double target = std::clamp(py - viewH * kFeetAt, lo, hi);
            if (!canGoDown && target > y) target = y;
            double step = std::clamp((target - y) * 0.25, -kUpMax, 2 * kDownMax);
            if (step > 0) step = std::min(step, std::min(vy * kDiveSpeed, std::max(catchV, velY) + kDiveRamp));
            catchV = std::max(0.0, step);
            y += step;
            velY = step;
            anchorY = py;
        } else {
            catchV = 0;
            double target = y;  // inside the band: the view holds (hops and landings on 2-3 tile platforms never move it)
            if (py < top) target = py - viewH * kBandTop;            // above the band: just enough to keep him at its top
            else if (py > bottom) target = py - viewH * kBandBottom;  // below it: just enough to keep him at its bottom
            target = std::clamp(target, lo, hi);
            if (!canGoDown && target > y) target = y;
            if (target != y) {
                y = smoothStep(y, target, velY);
            } else if (velY != 0) {  // still moving (after a climb or a dive): settle gently, no stop dead
                velY *= 0.85;
                if (std::fabs(velY) < 0.05 || (!canGoDown && velY > 0)) velY = 0;
                y += velY;
            }
            anchorY = y + viewH * kFeetAt;  // the height the dive test measures from
        }
        // Never lose him: feet stay within kKeepTop..kKeepBottom of the view whatever the speed.
        const double keepLo = py - viewH * kKeepBottom, keepHi = py - viewH * kKeepTop;
        // Moving the view down (y up) is the only direction CanGoDown locks: a fall into a pit must not drag it past the lock.
        if (y < keepLo && canGoDown) { y = keepLo; if (velY < 0) velY = 0; }
        else if (y > keepHi) { y = keepHi; if (velY > 0) velY = 0; }
    }
    // Horizontal look-ahead (ours; the parity exception above), one tick, no auto-scroll. Shared by the Revival camera and
    // the default (Original-vertical) camera, so both keep the same room ahead.
    void followLeadX(double px, double vx) {
        if (vx > 0.3) lookDir = 1;
        else if (vx < -0.3) lookDir = -1;
        // Look-ahead (ours, Anthony's call): the view leads Mario's walk direction, so he sits behind the middle
        // with more room ahead; the lead slides over on a turn instead of snapping.
        // The lead builds only as he runs (half of each pixel moved), holds when he stops, unwinds as he runs back.
        lead = std::clamp(lead + vx * kLeadGain, -viewW * kLead, viewW * kLead);
        double dx = (px + lead - viewW / 2.0 - x) * kFollowX;  // eases to the lead point (smooth input -> smooth view)
        if (!canGoBack && dx < 0) dx = 0;
        x += dx;
    }
    // The default camera (Options > Camera "Original"): the original's vertical follow (followY, [C]) with our horizontal
    // look-ahead instead of the original's trailing dead zone (parity exception, Anthony 2026-12-07).
    void startLookAhead(double px, double py, int facing) {
        start(px, py);  // the original's Y
        lookDir = facing < 0 ? -1 : 1;
        lead = lookDir * viewW * kLead;
        x = px + lead - viewW / 2.0;
        clamp();
    }
    void followLookAhead(double px, double py, double vx) {
        double sx, sy;
        autoSpeed(sx, sy);
        if (sx != 0) x += sx;
        else followLeadX(px, vx);
        followY(py, sy);
        clamp();
    }
    // The original's follow in both axes (FUN_0059eaa0) - kept for reference / tests; the game uses followLookAhead.
    void follow(double px, double py) {
        double sx, sy;
        autoSpeed(sx, sy);
        if (sx == 0) {
            const double c = x + viewW * 0.5, lo = c - viewW * kDeadZone, hi = c + viewW * kDeadZone;
            double dx = px < lo ? px - lo : px > hi ? px - hi : 0;
            if (dx > kMaxDX) dx = kMaxDX;
            else if (!canGoBack && dx < 0) dx = 0;
            else if (dx < -kMaxDX) dx = -kMaxDX;
            x += dx * kEase;
        } else {
            x += sx;
        }
        followY(py, sy);
        clamp();
    }
    // The original's vertical follow (FUN_0059eaa0, [C]); sy = auto-scroll Y speed.
    void followY(double py, double sy) {
        if (sy == 0) {
            const double c = y + viewH * 0.5, lo = c - viewH * kDeadZone, hi = c + viewH * kDeadZone;
            const bool upOk = py < static_cast<int>(levelH - 16 - viewH) + 48;
            double dy = 0;
            if (py < lo && upOk) dy = py - lo;
            else if (py > hi) dy = py - hi;
            if (!canGoDown && dy > 0) dy = 0;
            else if (levelH <= 256 && dy < 0) dy = 0;
            else dy = std::clamp(dy, -kMaxDY, kMaxDY);
            y += dy * kEase;
        } else {
            y += sy;
        }
    }
};

}  // namespace mvr
