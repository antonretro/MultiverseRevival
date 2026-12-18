// Checks for the bitmap font metrics, UiMenu navigation and Hud number formatting.
// Run: build/mvr_ui_tests [path/to/Resources/Sprite]   (exit code 0 = all passed)
// Without a path it uses a synthetic font; with one it also checks the original FontPP.sprite.
#include <cmath>
#include <cstdio>
#define SDL_MAIN_HANDLED  // this test keeps its own main (mvr_ui_tests does not link SDL2main)
#include <SDL.h>
#include <algorithm>
#include <vector>
#include "engine/platform/Screen.h"
#include "engine/ui/BitmapFont.h"
#include "engine/ui/UiKit.h"
#include "engine/ui/Kit.h"
#include "engine/ui/IconFont.h"
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include "game/ui/Hud.h"
#include "game/states/LevelViewer.h"
#include "game/states/StageCamera.h"
#include "engine/render/TextureCache.h"

using namespace mvr;

static int failures = 0;
#define CHECK(cond, msg)                                                                         \
    do {                                                                                         \
        if (!(cond)) { std::printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } \
        else std::printf("ok:   %s\n", msg);                                                     \
    } while (0)

// 256 glyphs laid out like FontPP: 16x16 grid of 8x8 cells, widths trimmed per character.
static SpriteSheet syntheticFont() {
    SpriteSheet s;
    for (int i = 0; i < 256; ++i) {
        SpriteFrame f;
        f.x = (i % 16) * 8; f.y = (i / 16) * 8; f.h = 8;
        f.w = i == ' ' ? 6 : i == 'i' ? 4 : 7;
        s.frames.push_back(f);
    }
    return s;
}

int main(int argc, char** argv) {
    {
        BitmapFont font(syntheticFont(), true);
        CHECK(font.loaded(), "Synthetic font has frames");
        CHECK(font.glyph('A') && font.glyph('A')->x == 8 && font.glyph('A')->y == 32, "'A' (0x41) is cell 1 of row 4");
        CHECK(font.glyph(256) == nullptr, "Codes past 255 have no glyph");
        CHECK(font.glyph('$') == font.glyph(3), "'$' draws the coin glyph, code 3");
        CHECK(font.advance('A') == 8, "Advance = ink width 7 + 1 px (RenderManager::vfunction19)");
        CHECK(font.textWidth("") == 0, "Empty string has width 0");
        CHECK(font.textWidth("A") == 8, "Measured width keeps the trailing +1, like vfunction22");
        CHECK(font.textWidth("Ai A") == 8 + 5 + 7 + 8, "Proportional widths add up");
        CHECK(font.textWidth("AAA\nA") == 24, "Width is the widest line");
        CHECK(font.textHeight("A\nA") == 16, "Two lines of 8 px");
        BitmapFont fixed = BitmapFont::fixedGrid();
        CHECK(fixed.textWidth("Ai A") == 32 && fixed.glyph('A')->w == 8, "Fixed Font: 8 px cells and pitch");
        size_t i = 0;
        CHECK(BitmapFont::nextCode("\xC3\xA9", i) == 0xE9 && i == 2, "UTF-8 e-acute maps to Latin-1 0xE9");
        i = 0;
        CHECK(BitmapFont::nextCode("\xE2\x82\xAC", i) == '?' && i == 3, "Code points past U+00FF become '?'");
    }
    {
        ScreenLayout s;
        CHECK(s.uiScale == 1 && s.uiW == 416 && s.uiH == 240, "Default layout is the identity (416x240)");
        CHECK(s.viewMode == ScreenLayout::ViewFill, "Default view is Fill (no side bars)");
        s.viewMode = ScreenLayout::ViewOriginal;  // the letterbox checks below are for Original
        s.update(1248, 720);  // 3x window
        CHECK(s.worldScale == 3 && s.uiScale == 3 && s.uiW == 416 && s.uiH == 240, "3x window: world 3x, UI 3x (same as the world)");
        CHECK(s.menuX == 0 && s.menuY == 0, "416x240 menu area fills the 416x240 canvas");
        int wx, wy;
        CHECK(s.uiToWorld(208, 120, wx, wy) && wx == 208 && wy == 120, "UI centre is the world centre");
        CHECK(s.worldToUiX(208) == 208 && s.worldToUiY(120) == 120, "World centre back to UI units");
        s.update(1920, 1080);  // letterboxed: 4x world = 1664x960
        CHECK(s.worldScale == 4 && s.worldX == 128 && s.worldY == 60, "1080p: 4x world, letterboxed");
        CHECK(!s.uiToWorld(10, 10, wx, wy), "Letterbox bars are outside the world");
        s.uiPercent = 125;
        s.update(1248, 720);
        CHECK(s.uiScale == 3, "UI size 125% = world scale");
        s.uiPercent = 50;
        s.update(832, 480);
        CHECK(s.uiScale == 1, "UI size 50% never goes below 1x");
    }
    {
        // Row 33: the UI size % scales menus only. The gameplay HUD's layout (scale, canvas, safe inset, so every HUD
        // rect: MARIO x1, score, coins, time) is the same at 50%, 100% and 125%, at the world's own scale.
        const int sizes[][2] = {{1920, 1080}, {1280, 720}, {2560, 1440}, {1366, 768}, {1664, 960}, {1777, 999}};
        bool same = true, worldLocked = true;
        for (const auto& sz : sizes)
            for (int pp = 0; pp < 2; ++pp) {
                ScreenLayout base;
                base.pixelPerfect = pp == 1;
                base.uiPercent = 125;
                base.update(sz[0], sz[1]);
                const ScreenLayout ref = base.forHud();
                for (int pct : {50, 75, 100, 125}) {
                    ScreenLayout s;
                    s.pixelPerfect = pp == 1;
                    s.uiPercent = pct;
                    s.update(sz[0], sz[1]);
                    const ScreenLayout h = s.forHud();
                    if (h.uiScale != ref.uiScale || h.uiW != ref.uiW || h.uiH != ref.uiH || h.hudInsetX() != ref.hudInsetX() ||
                        h.hudInsetY() != ref.hudInsetY())
                        same = false;
                    if (s.uiPercent == 50 && h.uiScale < s.uiScale) worldLocked = false;
                }
                if (ref.uiScale != std::min(base.worldScale, std::min(sz[0] / ScreenLayout::kWorldW, sz[1] / ScreenLayout::kWorldH)))
                    worldLocked = false;
            }
        CHECK(same, "HUD layout (and so its rects) is identical at UI size 50% / 75% / 100% / 125% (6 window sizes, both layouts)");
        CHECK(worldLocked, "HUD layout stays at the world's own scale, whatever the UI size");
    }
    {
        // Options > View (saved as "AspectRatio"): Original stays 416x240; Fill widens to the window; Large shows more.
        ScreenLayout s;
        s.viewMode = ScreenLayout::ViewOriginal;
        s.update(1920, 1080);
        CHECK(s.worldW == 416 && s.worldH == 240 && s.worldScale == 4, "Original view: 416x240 at 4x in 1080p");
        s.viewMode = ScreenLayout::ViewFill;
        s.update(1920, 1080);
        CHECK(s.worldW == 426 && s.worldH == 240 && s.worldX == 0 && s.worldY == 0 && s.screenW == 1920 && s.screenH == 1080,
              "Fill view: the original's 240 rows (426 wide) scaled 4.5x to fill 1080p, no bars");
        s.update(1248, 720);
        CHECK(s.worldW == 416 && s.worldH == 240 && s.worldScale == 3, "Fill in a 16:10-ish 3x window keeps 416 wide");
        {
            // The original's world height at every size (Demo 2.1: 240 rows, camera view = 416x240 / zoom), both layouts.
            bool h240 = true, wideOk = true, noBars = true;
            for (int pp = 0; pp < 2; ++pp)
                for (const auto& [w, h] : {std::pair{1920, 1080}, std::pair{1280, 720}, std::pair{2560, 1440}, std::pair{1600, 900},
                                           std::pair{1366, 768}, std::pair{3440, 1440}, std::pair{400, 240}, std::pair{1024, 768}}) {
                    ScreenLayout f;
                    f.pixelPerfect = pp == 1;
                    f.viewMode = ScreenLayout::ViewFill;
                    f.update(w, h);
                    if (f.worldH != 240 || f.viewH != 240) h240 = false;
                    if (f.worldW < 416 || f.worldW > ScreenLayout::kMaxViewW) wideOk = false;
                    if (w * 240 >= h * 416 && (f.screenW < w - 1 || f.screenH != h || f.worldX != 0 || f.worldY != 0)) noBars = false;
                }
            CHECK(h240, "Fill: the world is exactly 240 rows tall at every window size (no extra zoom-out)");
            CHECK(wideOk, "Fill: only the width varies (416 up to the cap)");
            CHECK(noBars, "Fill: the window is filled when it is as wide as 416:240 or wider");
            // Options > Zoom: 100 = Original; 200 = half the world, 50 = twice; the editor's own view ignores it.
            ScreenLayout z;
            z.viewMode = ScreenLayout::ViewFill;
            z.update(1920, 1080);
            const int w100 = z.worldW;
            z.playZoomPct = 200;
            z.update(1920, 1080);
            CHECK(z.worldH == 120 && z.worldW == w100 / 2 && z.screenW == 1920 && z.screenH == 1080, "Zoom 200%: half the original's view, same screen");
            z.playZoomPct = 50;
            z.update(1920, 1080);
            CHECK(z.worldH == 480 && z.worldW == w100 * 2, "Zoom 50%: twice the original's view");
            z.editorUi = 2;
            z.update(1920, 1080);
            CHECK(z.worldH != 480 && z.worldH != 120, "The editor's edit view ignores the play Zoom");
            z.playView = true;
            z.update(1920, 1080);
            CHECK(z.worldH == 480, "The editor's play-test uses the play Zoom");
        }
        s.viewMode = ScreenLayout::ViewLarge;
        s.update(1920, 1080);
        CHECK(s.worldW == 640 && s.worldH == 360 && s.worldScale == 3, "Large view: 640x360 at 3x in 1080p");
        s.update(1248, 720);
        CHECK(s.worldW == 624 && s.worldH == 360 && s.worldScale == 2, "Large view: 624x360 at 2x in a 3x window");
        int wx, wy;
        CHECK(s.uiToWorld(s.uiW - 1, s.uiH - 1, wx, wy) && wx == 623 && wy == 359, "Large: the bottom-right UI point is the last world pixel");
        // Editor zoom: a bigger world target drawn into the same rectangle.
        s.viewMode = ScreenLayout::ViewOriginal;
        s.update(1248, 720);
        s.setZoom(50);
        CHECK(s.worldW == 832 && s.worldH == 480 && s.worldPx == 1.5, "Zoom 50%: 832x480 world drawn at 1.5 px per pixel");
        CHECK(s.uiToWorld(208, 120, wx, wy) && wx == 416 && wy == 240, "Zoom 50%: the UI centre is the world centre");
        s.setZoom(25);
        CHECK(s.worldW == 1664 && s.worldH == 960, "Zoom 25%: four times the view");
        s.setZoom(100);
        CHECK(s.worldW == 416 && s.worldPx == 3.0, "Zoom back to 100%");
    }
    {
        // The default (Fill, free rendering): no side bars at 720p, 1080p, 1440p or in a 4:3 window (1.0 Beta 3).
        for (const auto& [w, h] : {std::pair{1280, 720}, std::pair{1920, 1080}, std::pair{2560, 1440}, std::pair{1024, 768}}) {
            ScreenLayout s;
            s.pixelPerfect = false;
            s.update(w, h);
            CHECK(s.worldX <= 1 && s.screenW >= w - 2, "Fill: the world reaches both sides of the window");
        }
    }
    {
        // Free rendering (Options > Pixel-perfect off, the game's default): float scale, same views.
        ScreenLayout s;
        s.pixelPerfect = false;
        s.viewMode = ScreenLayout::ViewOriginal;
        s.update(1000, 613);  // an odd window size
        CHECK(s.worldW == 416 && s.worldH == 240 && std::fabs(s.viewScale - 1000.0 / 416) < 1e-9,
              "Free, Original: 416x240 scaled by a float to fill 1000x613");
        CHECK(s.screenW == 1000 && s.screenH == 577 && s.worldX == 0 && s.worldY == 18,
              "Free, Original: full width, thin bars only for the aspect");
        CHECK(s.worldScale == 2 && s.uiScale == 2, "Free: the UI keeps a whole-number scale (the world's)");
        s.viewMode = ScreenLayout::ViewFill;
        s.update(1000, 613);
        CHECK(s.worldW == 416 && s.worldH == 240 && s.screenW == 1000 && s.screenH == 577,
              "Free, Fill: the original's 240 rows, bars only for the aspect");
        s.viewMode = ScreenLayout::ViewLarge;
        s.update(1920, 1080);
        CHECK(s.worldW == 640 && s.worldH == 360 && s.screenW == 1920 && s.screenH == 1080 && s.worldPx == 3.0,
              "Free, Large: 640x360 filling 1080p");
        s.update(1000, 613);
        CHECK(s.worldH == 360 && s.worldW == 586 && s.screenW <= 1000, "Free, Large: 360 tall at any size");
        s.viewMode = ScreenLayout::ViewOriginal;
        s.update(1000, 613);
        s.setZoom(50);
        CHECK(s.worldW == 832 && s.screenW == 1000 && std::fabs(s.worldPx - 1000.0 / 832) < 1e-9,
              "Free, editor zoom 50%: twice the world in the same rectangle");
        // One transform: neighbouring tiles share their edge pixel at an odd scale and any sub-pixel shift.
        bool seamless = true;
        const float k = 1000.0f / 416;
        for (double sub = 0; sub > -1; sub -= 0.137)
            for (int t = 0; t < 30; ++t) {
                float ax, ay, aw, ah, bx, by, bw, bh;
                snapWorldRect(t * 16.f, 0, 16, 16, k, k, sub, 0, ax, ay, aw, ah);
                snapWorldRect((t + 1) * 16.f, 0, 16, 16, k, k, sub, 0, bx, by, bw, bh);
                if (std::lround((ax + aw) * k) != std::lround(bx * k) || aw <= 0) seamless = false;
            }
        CHECK(seamless, "Free: tile edges land on whole pixels with no seam or overlap at 1000x613");
        float mx, my, mw, mh, tx, ty, tw, th;
        snapWorldRect(100.4f, 50, 16, 16, k, k, -0.4, 0, mx, my, mw, mh);
        snapWorldRect(100.f, 50, 16, 16, k, k, 0, 0, tx, ty, tw, th);
        CHECK(std::fabs(mx - tx) < 1e-4, "Free: a sprite and the camera fraction go through the same transform");
    }
    {
        // Revival camera (ours, after SMB1 / SMW behaviour): run right, turn, jump, land higher.
        // A tiny "Mario": walks at up to 2 px a frame, accelerating 0.1 a frame (smooth input like the real one).
        auto run = [](StageCamera& c, double& px, double& py, double& vx, double want, int ticks, double jumpTo = -1,
                      std::vector<double>* xs = nullptr, std::vector<double>* ys = nullptr) {
            const double y0 = py;
            for (int i = 0; i < ticks; ++i) {
                vx += std::clamp(want - vx, -0.1, 0.1);
                px += vx;
                bool ground = true;
                if (jumpTo >= 0) {  // an arc of 40 frames, 48 px high, landing at jumpTo
                    const double t = std::min(1.0, i / 39.0);
                    ground = i >= 39;
                    py = y0 + (jumpTo - y0) * t - 192 * t * (1 - t);
                }
                c.followRevival(px, py, vx, ground);
                if (xs) xs->push_back(c.x);
                if (ys) ys->push_back(c.y);
            }
        };
        auto smooth = [](const std::vector<double>& v) {  // no jitter: the per-frame step never jumps or flips back and forth
            int flips = 0;
            for (size_t i = 2; i < v.size(); ++i) {
                const double d0 = v[i - 1] - v[i - 2], d1 = v[i] - v[i - 1];
                if (std::fabs(d1 - d0) > 0.5) return false;
                if ((d0 > 1e-6 && d1 < -1e-6) || (d0 < -1e-6 && d1 > 1e-6)) ++flips;
            }
            return flips <= 1;
        };
        {
            // Falling (ours, Anthony: "step, step, step"): Mario walks off a ledge and falls 4 px a tick at most. The view
            // used to wait, lurch about 11 px, crawl and lurch again; now it ramps up and follows steadily.
            StageCamera c;
            c.levelW = 256 * 16;
            c.levelH = 1600;
            double px = 1000, py = 400, vx = 0, vy = 0;
            c.startRevival(px, py, 1);
            std::vector<double> ys;
            for (int i = 0; i < 160; ++i) {
                const bool ground = i < 10;
                if (!ground) { vy = std::min(vy + 0.375, 4.0); py += vy; }
                c.followRevival(px, py, vx, ground, vy);
                ys.push_back(c.y);
            }
            double maxStep = 0, maxJerk = 0, prevStep = 0;
            for (size_t i = 12; i < ys.size(); ++i) {
                const double step = ys[i] - ys[i - 1];
                maxStep = std::max(maxStep, step);
                if (i > 14) maxJerk = std::max(maxJerk, std::fabs(step - prevStep));
                prevStep = step;
            }
            const double lastStep = ys.back() - ys[ys.size() - 2];
            std::printf("      fall camera: max step %.2f, max jerk %.2f, last step %.2f\n", maxStep, maxJerk, lastStep);
            CHECK(maxStep <= 6.5 && maxJerk <= 1.0, "Revival: a long fall scrolls steadily (no lumps)");
            CHECK(std::fabs(lastStep - 4.0) < 0.2, "Revival: after the ramp the view falls as fast as Mario");
            // A jump on flat ground never moves the view (the descent is not a dive).
            StageCamera j;
            j.levelW = 256 * 16;
            j.levelH = 1600;
            double jpx = 1000, jpy = 400, jvx = 0;
            j.startRevival(jpx, jpy, 1);
            const double y0 = j.y;
            double lo = y0, hi = y0;
            for (int i = 0; i < 50; ++i) {
                const bool jground = i < 5 || i >= 45;
                double jvy = 0;
                if (!jground) {
                    const double u = (i - 5) / 39.0;
                    jpy = 400 - 192 * u * (1 - u);
                    jvy = 192 * (2 * u - 1) / 39.0;
                } else jpy = 400;
                j.followRevival(jpx, jpy, jvx, jground, jvy);
                lo = std::min(lo, j.y); hi = std::max(hi, j.y);
            }
            CHECK(hi - lo < 1.0, "Revival: a jump on flat ground does not bob the view");
            // SMB3 family (smb3Vertical): standing on a step 3 tiles higher keeps the view; climbing above the band's top
            // scrolls up; coming back down to the ground brings it back.
            {
                StageCamera s;
                s.levelW = 256 * 16;
                s.levelH = 1600;
                s.smb3Vertical = true;
                s.startRevival(1000, 800, 1);
                const double base = s.y;
                for (int i = 0; i < 120; ++i) s.followRevival(1000, 800 - 48, 0, true, 0);  // a step 3 tiles up
                CHECK(std::fabs(s.y - base) < 0.5, "SMB3 camera: landing on a step inside the band does not move the view");
                // N-18 (Anthony #67 band): the other styles hold the view too while his feet stay inside the band.
                StageCamera r = s;
                r.smb3Vertical = false;
                for (int i = 0; i < 120; ++i) r.followRevival(1000, 800 - 48, 0, true, 0);
                CHECK(std::fabs(r.y - base) < 0.5, "N-18: landing on a platform 3 tiles up does not move the view");
                for (int i = 0; i < 120; ++i) r.followRevival(1000, 800 - 32, 0, true, 0);
                CHECK(std::fabs(r.y - base) < 0.5, "N-18: landing on a platform 2 tiles up does not move the view");
                for (int i = 0; i < 120; ++i) s.followRevival(1000, 800 - 160, 0, true, 0);  // 10 tiles up: above the band's top
                const double high = s.y;
                CHECK(high < base - 100, "SMB3 camera: climbing above the threshold scrolls up");
                double maxStep = 0;
                double prev = s.y;
                for (int i = 0; i < 200; ++i) {
                    s.followRevival(1000, 800, 0, true, 0);  // back on the ground
                    maxStep = std::max(maxStep, std::fabs(s.y - prev));
                    prev = s.y;
                }
                CHECK(std::fabs(s.y - base) < 1.0, "SMB3 camera: landing back on the ground returns the view");
                CHECK(maxStep <= 2 * StageCamera::kDownMax + 0.01, "SMB3 camera: it eases back (no snap)");
            }
            // N-18: climbing a staircase (a 1-tile step every 24 ticks, 16 steps up) past the band's top: the view starts to
            // follow only once his feet pass the band, then follows smoothly (no jumps, no back-and-forth) and keeps him in view.
            {
                StageCamera st;
                st.levelW = 256 * 16;
                st.levelH = 1600;
                st.startRevival(1000, 1200, 1);
                const double base = st.y;
                double py = 1200;
                std::vector<double> ys;
                double firstMove = -1, worstTop = 1;
                for (int i = 0; i < 16 * 24 + 120; ++i) {
                    if (i < 16 * 24 && i % 24 == 0) py -= 16;
                    st.followRevival(1000, py, 0, true, 0);
                    ys.push_back(st.y);
                    if (firstMove < 0 && std::fabs(st.y - base) > 0.5) firstMove = (py - base) / st.viewH;
                    worstTop = std::min(worstTop, (py - st.y) / st.viewH);
                }
                double maxStep = 0;
                for (size_t i = 1; i < ys.size(); ++i) maxStep = std::max(maxStep, std::fabs(ys[i] - ys[i - 1]));
                std::printf("      staircase camera: starts at feet %.2f of the view, max step %.2f px, feet never above %.2f\n",
                            firstMove, maxStep, worstTop);
                CHECK(firstMove > 0 && firstMove <= StageCamera::kBandTop + 0.01, "N-18: the view starts to follow only past the band's top");
                CHECK(ys.back() < base - 150, "N-18: climbing 16 tiles up (256 px; ~89 px of it inside the band), the view follows him up");
                CHECK(maxStep < 4.0 && worstTop >= StageCamera::kKeepTop - 0.01, "N-18: the follow is smooth (no step over 4 px) and keeps him in view");
            }
            // Review (batch 2): "CanGoDown": false locks the view against moving down, the keep-in-view limit included. A fall
            // into a pit (feet far past the view's bottom) must leave the view where it was; climbing above it still follows.
            {
                StageCamera st;
                st.levelW = 256 * 16;
                st.levelH = 1600;
                st.canGoDown = false;
                st.startRevival(1000, 800, 1);
                const double base = st.y;
                double py = 800, vy = 0, lowest = base;
                for (int i = 0; i < 180; ++i) {  // falling from the ground into a pit, 4 px per tick at most
                    vy = std::min(vy + 0.3, 4.0);
                    py += vy;
                    st.followRevival(1000, py, 0, false, vy);
                    lowest = std::max(lowest, st.y);
                }
                CHECK(lowest <= base + 1e-9, "CanGoDown off: a fall into a pit never moves the view down (keep-in-view limit too)");
                for (int i = 0; i < 240; ++i) st.followRevival(1000, base + st.viewH * 0.05, 0, true, 0);  // standing high up
                CHECK(st.y < base, "CanGoDown off: the view still follows him up");
            }
        }
        {
            StageCamera c;  // look-ahead: Mario behind the middle in his walk direction
            c.levelW = 256 * 16;
            c.levelH = 512;
            double px = 1000, py = 400, vx = 0;
            c.startRevival(px, py, 1);
            CHECK(std::fabs((px - c.x) - (208 - 416 * StageCamera::kLead)) < 0.01, "Revival: starts with Mario behind the middle, room ahead");
            std::vector<double> xs, ys;
            run(c, px, py, vx, 2, 200, -1, &xs, &ys);
            CHECK(px - c.x < 208 - 20 && px - c.x > 100, "Revival: running right he sits left of the middle (more view ahead)");
            run(c, px, py, vx, -2, 300, -1, &xs, &ys);  // turnaround
            CHECK(px - c.x > 208 + 20 && px - c.x < 316, "Revival: after turning left he sits right of the middle");
            CHECK(smooth(xs), "Revival: run right and turn with no jitter or overshoot");
            const double y0 = c.y;
            std::vector<double> jy;
            run(c, px, py, vx, -2, 40, 400, nullptr, &jy);
            CHECK(std::fabs(c.y - y0) < 1e-9, "Jumps that land at the same height do not move the camera");
            run(c, px, py, vx, -2, 40, 352, nullptr, &jy);  // land 3 tiles higher
            std::vector<double> settle;
            run(c, px, py, vx, -2, 120, -1, nullptr, &settle);
            // N-18 (Anthony #67 band): a landing 3 tiles higher stays inside the band, so the view holds (it used to re-centre).
            CHECK(std::fabs(c.y - y0) < 0.5 && smooth(settle), "N-18: landing 3 tiles higher keeps the view (feet still inside the band)");
        }
        {
            StageCamera c;  // CanGoBack off
            c.levelW = 256 * 16;
            c.levelH = 256;  // one screen tall
            c.canGoBack = false;
            double px = 500, py = 200, vx = 0;
            c.startRevival(px, py, 1);
            std::vector<double> xs, ys;
            run(c, px, py, vx, 2, 200, -1, &xs, &ys);
            run(c, px, py, vx, -2, 150, -1, &xs, &ys);
            bool back = false;
            for (size_t i = 1; i < xs.size(); ++i) back = back || xs[i] < xs[i - 1];
            CHECK(!back && smooth(xs), "CanGoBack off: turning never scrolls back, no jitter");
            run(c, px, py, vx, 2, 40, 152, nullptr, &ys);
            bool still = true;
            for (double v : ys) still = still && v == ys.front();
            CHECK(still, "A one-screen level never scrolls vertically, even landing higher");
        }
    }
    {
        // The original's stage camera (game/states/StageCamera.h, Demo FUN_0059eaa0).
        StageCamera c;
        c.levelW = 256 * 16;
        c.levelH = 256;
        c.start(100, 208);
        CHECK(c.x == 0 && c.y == 0, "Start near the left edge: camera at 0,0 (clamped)");
        c.x = 1000;
        c.follow(1000 + 208 + 20, 208);  // inside the +-26 px dead zone
        CHECK(c.x == 1000, "Inside the dead zone the camera stays still");
        c.follow(1000 + 208 + 26 + 80, 208);  // 80 px past the zone edge
        CHECK(c.x == 1010, "Past the dead zone it moves 1/8 of the distance (80 -> 10 px)");
        double last = c.x;
        bool steady = true;
        for (int i = 0; i < 300; ++i) {  // Mario standing still: the camera settles and never oscillates
            c.follow(1500, 208);
            if (c.x < last) steady = false;
            last = c.x;
        }
        CHECK(steady && std::fabs(c.x + 208 + 26 - 1500) < 0.01, "Standing still: it eases in from one side and stops at the zone edge");
        const int p0 = LevelViewer::cameraPixel(c.x, c.x, 0.5), p1 = LevelViewer::cameraPixel(c.x, c.x, 1.0);
        CHECK(p0 == p1, "A settled camera draws at the same whole pixel every frame");
        {   // A8: Mario locked to an easing camera (constant fractional offset) must keep one screen pixel
            const double off = 207.5;  // world - camera, exact
            bool constant = true, oldFlickers = false;
            int first = -1000, oldFirst = -1000;
            for (int i = 0; i < 400; ++i) {
                const double wx = 100 + i * 1.3, cam = wx - off;
                const int camPx = LevelViewer::cameraPixel(cam, cam, 1.0);
                const int sp = static_cast<int>(std::lround(LevelViewer::followPixel(wx, cam, camPx))) - camPx;
                const int oldSp = static_cast<int>(std::lround(wx)) - camPx;
                if (first == -1000) { first = sp; oldFirst = oldSp; }
                if (sp != first) constant = false;
                if (oldSp != oldFirst) oldFlickers = true;
            }
            CHECK(constant, "Pixel mode: Mario locked to the camera keeps the same screen pixel every frame");
            CHECK(oldFlickers, "(the old separate rounding did flicker between two pixels)");
        }
        c.canGoBack = false;
        const double before = c.x;
        c.follow(before + 10, 208);
        CHECK(c.x == before, "CanGoBack off: never scrolls left");
        c.canGoBack = true;
        c.levelH = 512;  // two pages high
        c.y = 256;
        c.follow(c.x + 208, 320);  // a jump in the bottom screen: py < levelH - 16 - 240 + 48 is false
        CHECK(c.y == 256, "A jump in the bottom screen does not move the camera up");
        c.y = 0;
        c.follow(c.x + 208, 120 + 15 + 600);
        CHECK(c.y == 8, "Falling: at most 8 px a frame (dy capped at 64, then 1/8)");
        c.autoScroll = 4;  // Horz Normal: 2 px a frame
        const double ax = c.x;
        c.follow(0, 0);
        CHECK(c.x == ax + 2, "AutoScroll 4 adds 2 px a frame");
        c.autoScroll = 0;
        c.stopX = 50 * 16;
        c.follow(4000, 300);
        CHECK(c.x <= 50 * 16 - 416, "A CameraStop is the camera's right edge");
    }
    if (argc > 1) {
        BitmapFont font = BitmapFont::load(argv[1]);
        CHECK(font.glyph(' ') && font.glyph(' ')->w == 6, "Original font: space is 6 px");
        CHECK(font.glyph('i') && font.glyph('i')->w == 4, "Original font: 'i' is 4 px");
        CHECK(font.glyph('M') && font.glyph('M')->w == 7, "Original font: 'M' is 7 px");
        CHECK(font.textWidth("WORLD") == 34 + 5, "Original font: \"WORLD\" measures 39 px (L is 6 wide)");
        const SpriteFrame* O = font.glyph('O');
        const SpriteFrame* o = font.glyph('o');
        const SpriteFrame* i = font.glyph('i');
        CHECK(O && O->x == 120 && O->y == 32 && O->w == 7 && O->h == 8, "Original font: 'O' is Rect 120 32 127 40 (7 wide)");
        CHECK(o && o->x == 120 && o->y == 48 && o->w == 6, "Original font: 'o' is Rect 120 48 126 56 (6 wide)");
        CHECK(i && i->x == 73 && i->y == 48 && i->w == 4, "Original font: 'i' is Rect 73 48 77 56");
        CHECK(font.image() == (std::filesystem::path(argv[1]) / "Font").string(),
              "Original font: FontPP's glyphs come from the Font.png in its own folder, not a style's");
    }
    {
        // FontPP's Rects belong to the Font.png next to it: load() names that file, so a style's own Font.png (Demo 2.1
        // GameThemes/SMB: capitals in the lower-case cells) can never stand in under 2.1's rects ('o' cut the 'O' square,
        // 'i' at x 73, 4 wide, drew half an 'I' as a 'J'). Without a Font.png there, the searched "Font" is kept.
        namespace fs = std::filesystem;
        const fs::path dir = fs::temp_directory_path() / "mvr_ui_test_fontpp";
        std::error_code ec;
        fs::remove_all(dir, ec);
        fs::create_directories(dir, ec);
        {
            std::ofstream sp(dir / "FontPP.sprite", std::ios::binary);
            sp << "{\n\"Frames\" :\n[\n";
            for (int c = 0; c < 256; ++c) {
                int x = (c % 16) * 8, y = (c / 16) * 8, w = 8;
                if (c == 'O') w = 7;
                if (c == 'o') w = 6;
                if (c == 'i') { x = 73; w = 4; }
                sp << "{ \"Offset\" : \"0.0 0.0\", \"Rect\" : \"" << x << ' ' << y << ' ' << x + w << ' ' << y + 8 << "\" }"
                   << (c < 255 ? ",\n" : "\n");
            }
            sp << "],\n\"NamedAnimations\" : null,\n\"SubPositions\" : \"\",\n\"Version\" : \"Neoarc's Sprite v2.0\"\n}\n";
        }
        BitmapFont noPng = BitmapFont::load(dir.string());
        CHECK(noPng.image() == "Font", "FontPP without a Font.png beside it keeps the searched \"Font\"");
        { std::ofstream png(dir / "Font.png", std::ios::binary); png << "x"; }
        BitmapFont font = BitmapFont::load(dir.string());
        CHECK(font.image() == (dir / "Font").string(), "FontPP with a Font.png beside it draws from that file");
        const SpriteFrame* O = font.glyph('O');
        const SpriteFrame* i = font.glyph('i');
        CHECK(O && O->x == 120 && O->y == 32 && O->w == 7 && O->h == 8, "FontPP Rect \"120 32 127 40\" -> 'O' at 120,32, 7x8");
        CHECK(i && i->x == 73 && i->y == 48 && i->w == 4 && i->h == 8, "FontPP Rect \"73 48 77 56\" -> 'i' at 73,48, 4x8");
        fs::remove_all(dir, ec);
    }
    {
        UiMenu m;
        m.add("Play");
        m.add("Editor", -1, false);
        m.add("Options");
        m.add("Quit");
        UiInput down; down.down = true;
        UiInput up; up.up = true;
        UiInput ok; ok.confirm = true;
        UiInput back; back.cancel = true;
        CHECK(m.focus() == 0, "Menu starts on the first item");
        CHECK(m.update(down) == UiMenu::Event::Moved && m.focus() == 2, "Down skips the disabled item");
        CHECK(m.update(up) == UiMenu::Event::Moved && m.focus() == 0, "Up skips it too");
        CHECK(m.update(up) == UiMenu::Event::Moved && m.focus() == 3, "Up from the top wraps to the bottom");
        CHECK(m.update(ok) == UiMenu::Event::Activated, "Confirm activates the focused item");
        CHECK(m.update(back) == UiMenu::Event::Cancelled, "Cancel reports Cancelled");
        m.wrap = false;
        m.setFocus(3);
        CHECK(m.update(down) == UiMenu::Event::None && m.focus() == 3, "No wrap: down at the bottom stays");
        m.layout(10, 20, 80, 16, 2);
        CHECK(m.items[2].rect.y == 20 + 2 * 18, "Vertical layout: 16 px buttons, 2 px gap");
        CHECK(m.hit(15, 20 + 18 + 4) == -1, "Pointer over a disabled button hits nothing");
        CHECK(m.hit(15, 20 + 36 + 4) == 2, "Pointer hit finds the button");
    }
    {
        UiMenu g;
        g.columns = 3;
        for (int k = 0; k < 6; ++k) g.add("", UiIcon::Play);
        UiInput right; right.right = true;
        UiInput down; down.down = true;
        g.update(right);
        g.update(down);
        CHECK(g.focus() == 4, "Grid: right then down moves one column and one row");
    }
    {
        CHECK(Hud::digits(42, 3) == "042", "Hud pads numbers with zeros");
        CHECK(Hud::digits(123456, 3) == "999", "Hud clamps to the field width");
        CHECK(Hud::digits(-5, 2) == "00", "Hud shows negatives as zero");
        CHECK(Hud::frameFor('7', 0) == 7 && Hud::frameFor('*', 0) == 26 && Hud::frameFor('\x0F', 0) == 11,
              "HUD string chars map to Hud frames (digits, x, clock)");
        CHECK(Hud::frameFor('$', 0) == 12 && Hud::frameFor('$', 15) == 13 && Hud::frameFor('$', 30) == 14 &&
                  Hud::frameFor('$', 55) == 13 && Hud::frameFor('$', 60) == 12,
              "Coin spins 12/13/14/13 over 60 frames");
        CHECK(Hud::frameFor('A', 0) == -1, "Letters fall back to the fixed Font");
    }
    {
        // Fullscreen / any window: the picture fits the window (aspect kept, nothing cropped) and the HUD, drawn inside
        // the safe inset, stays on screen. HUD extents (Hud.cpp): left 16 .. right edge w - 16, top 14 .. about 50.
        const int sizes[][2] = {{1920, 1080}, {1280, 720}, {1000, 613}, {2560, 1080}, {1440, 1080}, {1024, 768}, {800, 600}, {3840, 2160}};
        bool fits = true, hudIn = true, aspect = true;
        for (const auto& sz : sizes)
            for (int pp = 0; pp < 2; ++pp)
                for (int vm = 0; vm < 3; ++vm)
                    for (int us : {50, 100, 125}) {  // Options > UI size (%)
                        ScreenLayout s;
                        s.pixelPerfect = pp == 1;
                        s.viewMode = vm;
                        s.uiPercent = us;
                        s.update(sz[0], sz[1]);
                        if (s.screenW > s.outW || s.screenH > s.outH || s.worldX < 0 || s.worldY < 0) fits = false;
                        const double ax = s.screenW / static_cast<double>(s.viewW), ay = s.screenH / static_cast<double>(s.viewH);
                        if (!(s.pixelPerfect == false && s.viewMode == ScreenLayout::ViewFill) && std::fabs(ax - ay) > 0.02 * ax) aspect = false;  // free Fill covers the window on purpose
                        const int ix = s.hudInsetX(), iy = s.hudInsetY();
                        const int left = (ix + 16) * s.uiScale, right = (s.uiW - ix - 16) * s.uiScale;
                        const int top = (iy + 14) * s.uiScale, bottom = (iy + 50) * s.uiScale;
                        if (left < 0 || right > s.outW || top < 0 || bottom > s.outH || ix * s.uiScale < s.outW / 100) hudIn = false;
                    }
        CHECK(fits, "World view never exceeds the window (1920x1080, 1280x720, 1000x613, 2560x1080, 4:3, 4K; both render modes)");
        CHECK(aspect, "World view keeps its aspect ratio (no stretch) at every size (free Fill covers the window on purpose)");
        CHECK(hudIn, "HUD (coins / lives top left, score / time top right) stays inside the safe area at every size");
    }
    // B6 quit crash: a kit::Layer's texture can be freed before the renderer goes (kit::shutdown does this for the tooltip
    // layer), so its destructor never calls SDL_DestroyTexture on a dead renderer.
    SDL_SetMainReady();
    if (SDL_InitSubSystem(SDL_INIT_VIDEO) == 0) {
        SDL_Window* win = SDL_CreateWindow("ui test", 0, 0, 64, 64, SDL_WINDOW_HIDDEN);
        SDL_Renderer* r = win ? SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE) : nullptr;
        if (r) {
            // An empty button still responds to clicks. Check the pixels as well as navigation.
            for (const auto icon : {kit::Icon::Left, kit::Icon::Right}) {
                SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
                SDL_RenderClear(r);
                kit::beginScaled(r, 1);
                kit::icon(r, icon, 32, 32, 24, kit::argb(0xFFFFFF));
                kit::end(r);
                Uint32 pixels[64 * 64]{};
                const bool read = SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, pixels, 64 * 4) == 0;
                int lit = 0;
                for (auto pixel : pixels) if (pixel & 0xFFFFFF) ++lit;
                CHECK(read && lit > 4, icon == kit::Icon::Left ? "Previous arrow draws visible pixels" : "Next arrow draws visible pixels");
            }
            kit::Layer layer;
            const bool began = layer.begin(r);
            if (began) layer.end(r, 1.0f, 1.0f, 0.0f);
            CHECK(!began || layer.holdsTexture(), "B6 kit::Layer: begin() makes its texture");
            layer.release();
            CHECK(!layer.holdsTexture(), "B6 kit::Layer: release() frees it before the renderer goes (no SDL_DestroyTexture after SDL_Quit)");
            kit::shutdown();
            SDL_DestroyRenderer(r);
        }
        if (win) SDL_DestroyWindow(win);
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
    }
    CHECK(kit::headlineColoursOnPage(kit::argb(0xD9DEE8)) == kit::HeadlineColours::Ink &&
              kit::headlineColoursOnPage(kit::argb(0x14161E)) == kit::HeadlineColours::Classic,
          "Boot LOADING: dark letters on a light page, white on a dark one (b6-polish3)");
    {   // b6-polish3: every kit::Icon has a codepoint in all three shipped Phosphor fonts (the editor ribbon's New / Open /
        // Save... drew nothing when an icon had no glyph and no vector stand-in), and the fonts are found through the data
        // folders too (setFontSearchDirs), not only next to the exe.
        kit::setFontSearchDirs({"data/ours", "../data/ours"});
        const std::string dir = kit::fontFile("Phosphor.ttf");
        CHECK(!dir.empty(), "Phosphor.ttf is found");
        {   // the data-folder path itself: a font only a search folder holds (as Ours passed on the command line, the exe elsewhere)
            namespace fs = std::filesystem;
            std::error_code ec;
            const fs::path probe = fs::temp_directory_path(ec) / "mvr_font_search_probe";
            fs::create_directories(probe / "Resources" / "Font", ec);
            fs::copy_file(dir, probe / "Resources" / "Font" / "MvrSearchProbe.ttf", fs::copy_options::overwrite_existing, ec);
            CHECK(kit::fontFile("MvrSearchProbe.ttf").empty(), "The probe font is not next to the exe");
            kit::setFontSearchDirs({probe.string()});
            const std::string found = kit::fontFile("MvrSearchProbe.ttf");
            CHECK(!found.empty() && found.find("mvr_font_search_probe") != std::string::npos,
                  "A font in a data folder is found through setFontSearchDirs (b6-polish3: icons were blank outside the install)");
            kit::setFontSearchDirs({"data/ours", "../data/ours"});
            fs::remove_all(probe, ec);
        }
        for (const char* file : {"Phosphor.ttf", "Phosphor-Bold.ttf", "Phosphor-Fill.ttf"}) {
            const std::string path = kit::fontFile(file);
            std::ifstream in(path, std::ios::binary);
            std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            auto font = IconFont::load(std::move(bytes));
            CHECK(font != nullptr, (std::string(file) + " loads").c_str());
            if (!font) continue;
            std::string missing;
            for (int i = 1; i < static_cast<int>(kit::Icon::kCount); ++i) {
                const uint32_t cp = kit::iconCodepoint(static_cast<kit::Icon>(i));
                if (!cp || !font->has(cp)) missing += " #" + std::to_string(i);
            }
            if (!missing.empty()) std::printf("  %s lacks icons:%s\n", file, missing.c_str());
            CHECK(missing.empty(), (std::string("Every kit::Icon has a glyph in ") + file).c_str());
        }
    }
    std::printf(failures ? "\n%d check(s) FAILED\n" : "\nall checks passed\n", failures);
    return failures ? 1 : 0;
}
