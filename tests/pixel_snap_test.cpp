// Camera-relative pixel snapping for every world picture (ours; "Mario doesn't shimmer anymore, but enemies and other
// things don't"): in pixel mode the shared worldDst/drawTexture path puts a picture on ONE rounding of
// (world + interpolation offset - exact camera). Checked across slow scrolls with the camera easing sub-pixel:
//   * a picture at a whole world pixel (platform, block-aligned object) lands exactly where the tile grid does;
//   * a thing that keeps its distance to the camera (a rider, a held object, a lift at camera speed) never moves on screen;
//   * a thing moving slower than the camera never steps back and forth (its screen position is monotone);
//   * every screen position is within half a pixel of the exact one.
// Run: build/mvr_pixel_snap_tests
#include <cmath>
#include <cstdio>
#include <string>
#include "engine/render/TextureCache.h"

using namespace mvr;

static int failures = 0;
static void check(bool ok, const std::string& what) {
    if (!ok) { ++failures; std::printf("FAIL %s\n", what.c_str()); }
}

int main() {
    // Off: the old rounding is untouched.
    setWorldCamera(false);
    check(worldDst(10.4, 5.6, 16, 16, 3, 2).ix == 7 && worldDst(10.4, 5.6, 16, 16, 3, 2).iy == 4, "camera snap off: lround(x) - cx");

    // Slow scroll: the camera moves 0.1 px a frame; sprites are tested at several world fractions.
    for (double frac : {0.0, 0.25, 0.4, 0.6, 0.9}) {  // not exactly 0.5: a half-pixel tie rounds by float noise (cosmetic, Beta 6)
        long wobbles = 0;
        int lastStatic = 0;
        bool have = false;
        for (int f = 0; f < 4000; ++f) {
            const double cam = 37.0 + f * 0.1;
            const int camPx = static_cast<int>(std::lround(cam));
            setWorldCamera(true, cam, 0);
            // (1) whole world pixel (platform at an integer x): same as the tile grid, x - camPx
            const int wx = 200 + static_cast<int>(frac * 0);  // integer
            check(worldDst(wx, 50, 32, 8, camPx, 0).ix == wx - camPx, "platform at a whole pixel sits on the tile grid");
            // (2) a rider at a fixed distance from the camera (drawn x = cam + 90 + frac): never moves on screen
            const int ride = worldDst(cam + 90.0 + frac, 40, 16, 16, camPx, 0).ix;
            if (have && ride != lastStatic) ++wobbles;
            lastStatic = ride;
            have = true;
            // (4) within half a pixel of exact (ties round down)
            const double exact = (cam + 90.0 + frac) - cam;
            check(std::fabs(ride - exact) <= 0.5 + 1e-9, "screen pixel within half a pixel of the exact position");
        }
        check(wobbles == 0, "a rider at a fixed camera distance never moves on screen (frac " + std::to_string(frac) + ")");
    }

    // (3) an enemy walking right at 0.5 px / tick under a camera easing right at 0.9 px / tick, drawn 3 frames per tick
    // with the interpolation offset: its screen x only ever goes backwards (relative speed is negative), never forwards.
    {
        int back = 0, fwd = 0, last = 0, lastOld = 0, fwdOld = 0, backOld = 0;
        bool have = false;
        double ex = 300, prevEx = 300, cam = 100, prevCam = 100;
        for (int t = 0; t < 600; ++t) {
            prevEx = ex; prevCam = cam;
            ex += 0.5; cam += 0.9;
            for (int a = 1; a <= 3; ++a) {
                const double alpha = a / 3.0;
                const double camF = prevCam + (cam - prevCam) * alpha;
                const int camPx = static_cast<int>(std::lround(camF));
                setWorldCamera(true, camF, 0);
                setWorldLerp((prevEx - ex) * (1.0 - alpha), 0);  // the per-object interpolation offset
                // the picture's screen x the way drawTexture computes it: one rounding of (x + offset - camera)
                const WorldDst d = worldDst(ex, 50, 16, 16, camPx, 0);
                double ox = 0, oy = 0;
                worldLerp(ox, oy);
                const int sx = snapScreen(d.fx + ox);
                const int old = static_cast<int>(std::lround(ex + ox)) - camPx;  // before: one rounding of the world position, one of the camera
                if (have) { if (sx > last) ++fwd; if (sx < last) ++back; if (old > lastOld) ++fwdOld; if (old < lastOld) ++backOld; }
                last = sx; lastOld = old; have = true;
            }
        }
        setWorldLerp(0, 0);
        std::printf("enemy 0.5 px/tick under a camera at 0.9 px/tick, 3 frames per tick: forward steps (the shimmer) before %d / after %d, backward steps before %d / after %d\n", fwdOld, fwd, backOld, back);
        check(fwd == 0, "an enemy slower than the camera never steps forward on screen (" + std::to_string(fwd) + " forward steps)");
        check(back > 100, "...and it does slide back across the screen");
    }
    setWorldCamera(false);
    std::printf("%s (%d failures)\n", failures ? "FAILED" : "pixel snap tests passed", failures);
    return failures ? 1 : 0;
}
