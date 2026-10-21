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
//   clamp      X in [0, min(levelW, CameraStop X) - W]; Y in [0, levelH - 16 - H] (the lowest camera Y is
//              levelH - 256 at H = 240, like BgLayer FUN_006102d0)                                            [C]
//              A view taller than the level (Options > View, ours) sits on the level's bottom: Y < 0.        ours
//   target     the player's feet (+0x80 / +0x84) [I: feet, like our Player]; no look-ahead [C].
//   pixels     the camera stays a float; the renderer rounds it once per frame and every sprite the same way
//              (LevelViewer::cameraPixel). The original truncates (int)(x - camX) [C]; rounding is ours (it
//              also interpolates between 60 Hz ticks on faster screens).
struct StageCamera {
    // Stage settings
    int viewW = 416, viewH = 240;
    int levelW = 0, levelH = 0;  // pixels
    double stopX = -1;           // CameraStop (MapObject 1011): the camera's right edge, -1 = none [C]
    bool canGoBack = true;       // "CanGoBack" (default on [I]: the editor's property default 1)
    bool canGoDown = true;       // "CanGoDown" (default on [I])
    int autoScroll = 0;          // "AutoScroll" 0-15
    double customX = 0, customY = 0;  // "AutoScrollXSpeed" / "AutoScrollYSpeed" (AutoScroll 13)

    double x = 0, y = 0;

    static constexpr double kDeadZone = 0.0625, kEase = 0.125, kMaxDX = 1024, kMaxDY = 64, kNoBackOffset = 48;

    void autoSpeed(double& sx, double& sy) const {
        static constexpr double kX[] = {0.3, 0.5, 1, 2, 3, 4};
        static constexpr double kY[] = {-0.1, -0.15, -0.3, -0.5, -1, -2};
        sx = sy = 0;
        if (autoScroll >= 1 && autoScroll <= 6) sx = kX[autoScroll - 1];
        else if (autoScroll >= 7 && autoScroll <= 12) sy = kY[autoScroll - 7];
        else if (autoScroll == 13) { sx = customX; sy = customY; }
    }
    double maxX() const {
        const double right = stopX >= 0 ? std::min<double>(levelW, stopX) : levelW;
        return std::max(0.0, right - viewW);
    }
    double bottomY() const { return levelH - 16.0 - viewH; }  // lowest camera Y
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
        clamp();
    }
};

}  // namespace mvr
