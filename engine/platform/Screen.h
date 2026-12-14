#pragma once
#include <algorithm>
#include <cmath>

namespace mvr {

// How one frame is laid out on the window. The game world is drawn into its own target (worldW x worldH game pixels)
// and scaled up by a whole number (pixel-perfect); the UI (HUD, menus, editor) is drawn afterwards on a canvas with
// its own, usually smaller, whole-number scale, so it is sharp and takes less of the screen. Menus designed for
// 416x240 are drawn in a 416x240 "menu area" centred on the UI canvas.
//
// World view size ("View" in Options, saved as "AspectRatio"; v7.8 has an AspectRatio option, its values are not
// traced, these are ours):
//   Original  416x240, the original's screen (faithful default); letterboxed to keep a whole-number scale.
//   Fill      (the default) the original's WORLD HEIGHT, 240 pixels, scaled to fill the window at any size or fullscreen
//             (a fractional scale, e.g. 4.5x at 1080p); only the width follows the window's aspect ratio (416 at 1.73:1 and
//             narrower, 426 at 16:9, up to kMaxViewW). No extra rows: the old Fill added rows to reach a whole-number scale,
//             which showed more of the level than the original ("the original is more zoomed in", Anthony). Not on the
//             3DS (400x240 top screen: 1:1, 416 wide cropped 8 px a side) and not in the editor's edit view.
//             Evidence [C], Demo 2.1: the logical screen is 0x1a0 x 0xf0 = 416 x 240 (window init FUN_00543790 and the
//             Shift-resize handler in FUN_00698630 store them at scene+0x1c4 / +0x1c8); the camera's view rectangle is
//             that size over the stage's zoom (FUN_0059f5c0: x1 = x0 + w / zoom, zoom = stage+0x424 or 1.0 =
//             DAT_00c32638; mode flag +0x50 == 1 uses the constants 416.0 / 240.0 = DAT_00c32968 / DAT_00c32948); the
//             window is 416 x 240 times ZoomFactor (default 3, FUN_00543790: AdjustWindowRect(w * zoom, h * zoom)).
//             docs/CAMERA_VIEW.md has the table.
//   Large     more of the level: 270..360 tall at a whole-number scale (e.g. 624x360 in a 1248x720 window).
// Editor zoom (zoomPct 100/75/50/25) draws a bigger world target (view / zoom) down into the same screen rectangle.
//
// Free rendering (pixelPerfect false; Options > Pixel-perfect off is the game's default, ours): the same views, but
// the view is scaled by a float to fill the window (viewScale), the world target is the on-screen size in real
// pixels and the world is drawn into it at worldPx real pixels per world pixel (TextureCache.h free transform).
// pixelPerfect true is the integer path above, unchanged.
//
// Real pixels = UI units * uiScale. Defaults are the identity (world = UI = window = 416x240), which tests rely on.
struct ScreenLayout {
    static constexpr int kWorldW = 416, kWorldH = 240;  // the original's screen
    static constexpr int kMaxViewW = 960;               // Fill / Large never widen past this (ours)
    static constexpr int kLargeMinH = 270, kLargeMaxH = 360;  // Large view height range (ours: 16:9 tiers 480x270..640x360)

    enum ViewMode { ViewOriginal = 0, ViewFill = 1, ViewLarge = 2 };
    // Options > UI size as a percentage (GameConfig "UiScalePercent", 50..125, Anthony: "a slider for percentages"). The
    // whole-number UI scale (HUD, pixel menus) is the world scale x percent / 125, so 125 is the world's own scale (the old
    // Normal), at least 1 and never so big that the 416x240 menus stop fitting. The kit menus follow it too (kit::setUiPercent).
    static constexpr int kUiPercentMin = 50, kUiPercentMax = 125, kUiPercentStep = 5, kUiPercentDefault = 100;
    int uiPercent = 125;  // the struct default keeps the identity layouts tests rely on (UI scale = world scale)
    int viewMode = ViewFill;  // the game sets it from Options (default Fill, GameConfig.h); at 416x240 it is the identity
    int zoomPct = 100;  // editor zoom (100, 75, 50, 25); play and menus always use 100
    // Options > Display > Zoom (ours, "ZoomPercent" 50..200, 100 = "Original"): the in-level view as a percentage of the
    // original's. 200 shows half the world (closer), 50 twice as much. Applies to the game and the editor's play-test,
    // never to the editor's own view (zoomPct above is that).
    static constexpr int kPlayZoomMin = 50, kPlayZoomMax = 200;
    int playZoomPct = 100;
    bool playView = false;  // the editor sets it while it is play-testing (editorUi > 0 but the world is the game's)
    bool pixelPerfect = true;  // the struct default keeps the integer layout; the game sets it from Options
    // Editor UI (ours: the modern editor layout, game/editor/Editor.h): 0 = off (the UI size above), any other value = the
    // editor's own size, editorPercent below (GameConfig "EditorScalePercent", Options > Editor size and the editor's
    // View > Editor size buttons). 100% = the window's height over 400 UI units, smooth with the window (no whole-number
    // jump: F11 to 1080 looks like a windowed 900, Anthony Dec 10), in steps of 1/4 px; 1080p: 2.75 px per unit, the Beta 6
    // default (3.25) two steps smaller ("every size should be 1 or 2 steps smaller").
    int editorUi = 0;
    static constexpr int kEditorPercentMin = 50, kEditorPercentMax = 200, kEditorPercentStep = 5, kEditorPercentDefault = 100;
    int editorPercent = kEditorPercentDefault;
    // The editor's fixed 416x240 pop-up screens (Esc menu, Manage, Open, Music, Custom blocks...): the editor size, made
    // only as small as lets the 416x240 menu area fit (quarter steps), so a narrow canvas never clips them (1024x768 at
    // Large is 3 px per unit = 341 units wide: 2.25 there). When it fits, the editor size is used unchanged.
    bool editorFitMenu = false;

    // The game's own view (not the editor's edit view): play, menus, title, the editor's play-test.
    bool gameView() const { return editorUi == 0 || playView; }
    // View size over this: editor zoom in the editor, the Zoom option in the game.
    int zoomEff() const {
        const int z = editorUi == 0 || playView ? zoomPct * std::clamp(playZoomPct, kPlayZoomMin, kPlayZoomMax) / 100 : zoomPct;
        return z < 10 ? 10 : z;
    }

    int worldScale = 1;
    float uiScale = 1;  // real pixels per UI unit: whole numbers for the game's menus, steps of 1/4 for the editor
    float editorTextScale = 0;  // the editor's Small: text keeps Medium's size (px per unit), 0 = no floor
    int viewW = kWorldW, viewH = kWorldH;    // world view at zoom 100 (game pixels); on screen it is view * worldScale
    int worldW = kWorldW, worldH = kWorldH;  // the world target = what the camera shows (view / zoom)
    double worldPx = 1.0;                    // real pixels per world pixel (worldScale * zoom)
    double viewScale = 1.0;                  // real pixels per view pixel at zoom 100 (= worldScale when pixel-perfect)
    int screenW = kWorldW, screenH = kWorldH;  // the world view's size on the window (real pixels)
    int worldX = 0, worldY = 0;  // world view's top-left on the window (real pixels)
    int uiW = kWorldW, uiH = kWorldH;  // UI canvas size (UI units)
    int menuX = 0, menuY = 0;          // the 416x240 menu area inside the UI canvas (UI units)
    int outW = kWorldW, outH = kWorldH;  // window drawable size the layout was made for (real pixels)

    // UI point -> world-target pixel (0..worldW-1, 0..worldH-1). False when outside the world view.
    bool uiToWorld(int ux, int uy, int& wx, int& wy) const {
        const int px = static_cast<int>(ux * uiScale) - worldX, py = static_cast<int>(uy * uiScale) - worldY;
        wx = px >= 0 ? static_cast<int>(px / worldPx) : -1;
        wy = py >= 0 ? static_cast<int>(py / worldPx) : -1;
        return wx >= 0 && wy >= 0 && wx < worldW && wy < worldH;
    }
    // World-target pixel -> UI units (top-left of that pixel).
    int worldToUiX(int wx) const { return static_cast<int>((worldX + wx * worldPx) / uiScale); }
    int worldToUiY(int wy) const { return static_cast<int>((worldY + wy * worldPx) / uiScale); }

    // The gameplay HUD's layout (MARIO x1, score, coins, time): the UI size % never touches it (Anthony, row 33: the
    // slider scales menus only; the HUD stays at the original's pixel size, locked to the game view), so it is this
    // layout at 125% = the world's own scale. The editor's play-test keeps its own sizes (editorUi).
    ScreenLayout forHud() const {
        ScreenLayout h = *this;
        if (editorUi == 0 && uiPercent != kUiPercentMax) {
            h.uiPercent = kUiPercentMax;
            h.update(outW, outH);
        }
        return h;
    }

    // Editor zoom: re-lays out for the same window.
    void setZoom(int pct) {
        zoomPct = pct < 10 ? 10 : pct > 200 ? 200 : pct;  // the editor zooms in up to 200%
        update(outW, outH);
    }

    // HUD safe area (ours): the HUD keeps this many UI units clear of each window edge, so a full-screen window, a TV
    // with overscan or a rounded display never cuts the coin count (top left) or the score and time (top right).
    // On a TV (Android TV box, Wii U) 5%: TVs often overscan that much (Beta 5, ours). Window::open sets tvSafe.
    bool tvSafe = false;
    int hudInsetX() const { return uiW * (tvSafe ? 5 : 2) / 100; }
    int hudInsetY() const { return uiH * (tvSafe ? 5 : 2) / 100; }

    // Bottom status bar (ours, bug #114: the SMB3 / SMA4 per-game HUD, StyleHud::bottomBarUnits): the HUD's black bar is
    // this many HUD units tall above the HUD's bottom safe inset and runs to the window's bottom edge. While it is set the
    // game view is lifted so its bottom row ends at the bar's top: pits and Mario are never behind it. Only the vertical
    // position moves (the camera and the view size are unchanged; the top rows go off the window instead). 0 = no bar.
    // Set once a frame before Window::beginWorld (AppFrame); never in the editor's own view.
    int bottomBarUnits = 0;
    // Real pixels per UI unit of the gameplay HUD (forHud: the 125% scale; the editor's play-test keeps its own).
    float hudUiScale() const {
        if (editorUi > 0) return uiScale;
        int u = worldScale;  // pickUiScale at 125%
        const int fit = std::min(outW / kWorldW, outH / kWorldH);
        if (u > fit) u = fit;
        return static_cast<float>(u < 1 ? 1 : u);
    }
    // The bar's top on the window (real pixels), from the HUD layout's canvas and safe inset (StyleHud::draw).
    int bottomBarTopPx() const {
        const float hs = hudUiScale();
        int hw = static_cast<int>(outW / hs), hh = static_cast<int>(outH / hs);
        if (hw * hs < outW) ++hw;  // finishUi rounds the canvas up
        if (hh * hs < outH) ++hh;
        const int ix = hw * (tvSafe ? 5 : 2) / 100, iy = ix ? hh * (tvSafe ? 5 : 2) / 100 : 0;
        return static_cast<int>((hh - iy - bottomBarUnits) * hs);
    }

    // Recomputes the layout for a window whose drawable area is ow x oh real pixels.
    void update(int ow, int oh) {
        outW = ow > 0 ? ow : 1;
        outH = oh > 0 ? oh : 1;
        auto fitOriginal = [&] {
            const int sx = outW / kWorldW, sy = outH / kWorldH;
            return sx < sy ? sx : sy;
        };
#ifdef __3DS__
        pixelPerfect = true;  // 3DS: the 400x240 top screen shows the view 1:1 (a free scale would be 0.96: uneven pixels)
#endif
#ifdef __WII__
        pixelPerfect = false;  // Wii: 640 wide is 1.54x the 416 view: no whole scale fills the TV, so the free layout (Fill: 416x312)
#endif
        if (!pixelPerfect) {
            updateFree();
            return;
        }
        bool exactFill = false;
#ifndef __3DS__
        exactFill = viewMode == ViewFill && gameView();
#endif
        if (exactFill) {
            // The original's height at a fractional scale; the world target is still drawn at a whole number of real pixels
            // per game pixel and only the last step to the window is linear (Window::beginWorld, sharp-bilinear).
            const double sc = fillOriginalHeight();
            worldScale = std::max(1, static_cast<int>(sc + 1e-9));
        } else if (viewMode == ViewFill) {
            worldScale = fitOriginal();
            if (worldScale < 1) worldScale = 1;
            // Fill both ways: a few extra rows instead of bars above and below (the editor's view; ours).
            viewH = outH / worldScale;
            if (viewH < kWorldH) viewH = kWorldH;
            if (viewH > kLargeMaxH) viewH = kLargeMaxH;
            viewW = clampW(outW / worldScale);
        } else if (viewMode == ViewLarge) {
            // The scale that makes the view about kLargeMaxH tall; one less while that leaves it under kLargeMinH.
            int s = (outH + kLargeMaxH - 1) / kLargeMaxH;
            while (s > 1 && (outH / s < kLargeMinH || outW / s < kWorldW)) --s;
            worldScale = s < 1 ? 1 : s;
            viewH = outH / worldScale;
            if (viewH > kLargeMaxH) viewH = kLargeMaxH;
            if (viewH < 1) viewH = 1;
            viewW = clampW(outW / worldScale);
        } else {
            worldScale = fitOriginal();
            if (worldScale < 1) worldScale = 1;
            viewW = kWorldW;
            viewH = kWorldH;
        }
        worldW = viewW * 100 / zoomEff();
        worldH = viewH * 100 / zoomEff();
        if (exactFill) {
            worldPx = static_cast<double>(fillScreenW) / worldW;
            viewScale = fillScale;
            screenW = fillScreenW;
            screenH = fillScreenH;
        } else {
            worldPx = static_cast<double>(viewW * worldScale) / worldW;
            viewScale = worldScale;
            screenW = viewW * worldScale;
            screenH = viewH * worldScale;
        }
        uiScale = pickUiScale();
        worldX = (outW - screenW) / 2;
        worldY = (outH - screenH) / 2;
        finishUi();
        liftForBottomBar();
    }

private:
    // bottomBarUnits: the view's bottom row ends at the bar's top (a letterbox already under it needs no lift).
    void liftForBottomBar() {
        if (bottomBarUnits <= 0 || !gameView()) return;
        const int lift = worldY + screenH - bottomBarTopPx();
        if (lift > 0) worldY -= lift;
    }
    // The exact-height Fill view (see the top): sets viewW / viewH and the on-screen size, returns real pixels per game pixel.
    int fillScreenW = kWorldW, fillScreenH = kWorldH;
    double fillScale = 1;
    double fillOriginalHeight() {
        viewH = kWorldH;
        double sc;
        if (outW * kWorldH >= outH * kWorldW) {
            sc = outH / static_cast<double>(kWorldH);  // as wide as 416:240 or wider: the height fills the window
            viewW = clampW(static_cast<int>(std::ceil(outW / sc - 1e-6)));
            // The view is a whole (even) number of game pixels, a hair wider than the window: stretched into it (under 0.5%).
            fillScreenW = viewW < kMaxViewW ? outW : std::max(1, static_cast<int>(viewW * sc + 0.5));
            fillScreenH = outH;
        } else {
            sc = outW / static_cast<double>(kWorldW);  // narrower: 416 wide fills it, bars above and below
            viewW = kWorldW;
            fillScreenW = outW;
            fillScreenH = std::max(1, static_cast<int>(kWorldH * sc + 0.5));
        }
        fillScale = sc;
        return sc;
    }
    // UI scale from the world scale and the UI size percent: 125% = the world's own scale (HUD, message boxes and menus as
    // big as the game view), less below it, in whole pixels; at least 1, and only as big as lets the 416x240 menus fit.
    int pickUiScale() const {
        const int p = uiPercent < kUiPercentMin ? kUiPercentMin : uiPercent > kUiPercentMax ? kUiPercentMax : uiPercent;
        int u = (worldScale * p + 62) / 125;  // rounded
        const int fit = std::min(outW / kWorldW, outH / kWorldH);
        if (u > fit) u = fit;
        return u < 1 ? 1 : u;
    }
    void finishUi() {
        if (editorUi > 0) {
            // The editor's sizes (Anthony 2026-11-30: "Small is really small, medium's really big, and then large is
            // really big"; then of Small: "you can barely read text on it"): Large = the old Medium (about 270 lines),
            // Medium half a step smaller, Small a quarter step under that, and Small's text stays at Medium's size.
            // 1080p: 3.25 / 3.5 / 4 px per unit; 1440p: 4.25 / 4.5 / 5; 720p: 1.25 / 1.5 / 2.
            // (History: "Keep 3.25 / 3.5 / 4" on Nov 30; a fixed-pixel version (F11 = more canvas) was tried twice and
            // taken back. Dec 10: F11 fullscreen "gets all messed up" (1080 jumped a whole step), the windowed size
            // "looks pretty nice", then he asked for percentages in his own words.)
            // Beta 6.5 #1 (Dec 10, his own words: "why not just make it percentages for the whole thing? That way you can
            // adjust whatever"): the Small / Medium / Large steps above are replaced by editorPercent, smooth in the window
            // height, rounded to quarter pixels. 100% = outH / 480: 2.25 px per unit at 1080p, 1.5 at 720p, 3 at 1440p,
            // the old Small, so the default is "1-2 steps smaller" than Beta 6's Medium (3.5 at 1080p) as he asked.
            const int pct = std::clamp(editorPercent, kEditorPercentMin, kEditorPercentMax);
            uiScale = std::max(1.0f, std::round(outH * pct / (480.0f * 100.0f) * 4.0f) / 4.0f);
#if defined(__3DS__) || defined(__WII__)
            // Small screens: the editor canvas never gets smaller than its 416x240 design size, whatever the percent
            // (3DS at 190-200% was 1.25 px per unit = a 320x192 canvas; Wii 480i at 100% the same).
            {
                const float fitDesign = std::max(1.0f, std::floor(std::min(outW / static_cast<float>(kWorldW),
                                                                           outH / static_cast<float>(kWorldH)) * 4.0f) / 4.0f);
                if (uiScale > fitDesign) uiScale = fitDesign;
            }
#endif
            // Text never under 2 px per unit (12 px text: smaller, thin letters drop out, e.g. 720p's 1.75).
            editorTextScale = uiScale < 2 ? 2.0f : 0.0f;
            if (editorFitMenu) {
                const float fit = std::floor(std::min(outW / static_cast<float>(kWorldW), outH / static_cast<float>(kWorldH)) * 4.0f) / 4.0f;
                if (fit >= 1.0f && uiScale > fit) {
                    uiScale = fit;
                    editorTextScale = std::min(editorTextScale, fit);  // text that still fits the 416-unit rows
                }
            }
        } else {
            editorTextScale = 0;
        }
        uiW = static_cast<int>(outW / uiScale);
        uiH = static_cast<int>(outH / uiScale);
        // The game's UI canvas rounds up, so a fill over the whole canvas reaches the window's last pixel column and row
        // (Anthony: "I can see slivers of behind it at the bottom and the right side": 1366x768 at 3x is 455.3 units, and
        // floored it stopped 1 px short; 1777x999, 2 px). The editor too (Beta 6, Anthony: stray pixels down the right
        // edge by the sub-area tabs and along the bottom): 1920x1080 at 3.25 is 590.8 x 332.3 units, and floored its bars
        // and panels stopped 2.5 px / 1 px short, so the level showed through. Rounded up, the last part-unit hangs off the
        // edge (under 1 unit; the right-hand buttons keep at least 4 units of margin).
        if (uiW * uiScale < outW) ++uiW;
        if (uiH * uiScale < outH) ++uiH;
        menuX = uiW > kWorldW ? (uiW - kWorldW) / 2 : 0;
#ifdef __3DS__
        menuX = (uiW - kWorldW) / 2;  // 3DS top screen (400 wide): the 416-wide menus lose 8 px each side, like the world
#endif
        menuY = uiH > kWorldH ? (uiH - kWorldH) / 2 : 0;
    }
    // Free layout: same view sizes as above, any (float) scale; the view fills the window up to its aspect limits.
    void updateFree() {
        const double fit = std::min(outW / static_cast<double>(kWorldW), outH / static_cast<double>(kWorldH));
        double sc = fit;
        const bool exactFill = viewMode == ViewFill && gameView();
        if (exactFill) {
            sc = fillOriginalHeight();
        } else if (viewMode == ViewFill) {
            viewH = std::clamp(static_cast<int>(outH / sc + 1e-6), kWorldH, kLargeMaxH);
            viewW = clampW(static_cast<int>(outW / sc + 1e-6));
            // The view is a whole (even) number of pixels, so at `fit` it can fall short of the window: scale up to cover
            // it both ways, no side bars (Beta 3 rule; the cut rows are world only - the HUD is drawn inside its own safe
            // inset, see hudInsetX, so it is never cropped).
            if (viewW < kMaxViewW && viewH < kLargeMaxH)
                sc = std::max(outW / static_cast<double>(viewW), outH / static_cast<double>(viewH));
        } else if (viewMode == ViewLarge) {
            sc = outH / static_cast<double>(kLargeMaxH);  // 360 tall
            if (outW / sc < kWorldW) sc = outW / static_cast<double>(kWorldW);
            viewH = std::clamp(static_cast<int>(outH / sc + 1e-6), 1, kLargeMaxH);
            viewW = clampW(static_cast<int>(outW / sc + 1e-6));
        } else {
            viewW = kWorldW;
            viewH = kWorldH;
        }
        if (sc <= 0) sc = 1;
        viewScale = sc;
        screenW = std::max(1, static_cast<int>(viewW * sc + 0.5));
        screenH = std::max(1, static_cast<int>(viewH * sc + 0.5));
        if (exactFill) {
            screenW = fillScreenW;
            screenH = fillScreenH;
        }
        if (screenW > outW) screenW = outW;
        if (screenH > outH) screenH = outH;
        worldW = viewW * 100 / zoomEff();
        worldH = viewH * 100 / zoomEff();
        worldPx = static_cast<double>(screenW) / worldW;
        // UI and the old integer scale follow the whole part (the UI stays sharp at whole UI pixels).
        worldScale = std::max(1, static_cast<int>(viewMode == ViewLarge ? sc : fit));
        uiScale = pickUiScale();
        worldX = (outW - screenW) / 2;
        worldY = (outH - screenH) / 2;
        finishUi();
        liftForBottomBar();
    }
    static int clampW(int w) {
        if (w > kMaxViewW) w = kMaxViewW;
        if (w < kWorldW) w = kWorldW;
        return w & ~1;  // even, so the centre is a whole pixel
    }
};

// The layout of the frame being drawn (updated by Window::beginWorld).
inline ScreenLayout& screenLayout() {
    static ScreenLayout layout;
    return layout;
}

}  // namespace mvr
