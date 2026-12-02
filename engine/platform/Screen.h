#pragma once
#include <algorithm>

namespace mvr {

// How one frame is laid out on the window. The game world is drawn into its own target (worldW x worldH game pixels)
// and scaled up by a whole number (pixel-perfect); the UI (HUD, menus, editor) is drawn afterwards on a canvas with
// its own, usually smaller, whole-number scale, so it is sharp and takes less of the screen. Menus designed for
// 416x240 are drawn in a 416x240 "menu area" centred on the UI canvas.
//
// World view size ("View" in Options, saved as "AspectRatio"; v7.8 has an AspectRatio option, its values are not
// traced, these are ours):
//   Original  416x240, the original's screen (faithful default); letterboxed to keep a whole-number scale.
//   Fill      fills the window at the Original scale: wider and a few rows taller (240..360), no bars.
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
    // Options > UI size as a percentage (GameConfig "UiScalePercent", 50..125, Anthony: "a slider for percentages"). One
    // rule (rows 33 / 33b): the percent is a fixed number of screen pixels per UI unit, whatever the window size, zoom or
    // full screen ("when I press F11 and hit Zoom, it goes ... to really, really large UI"): the whole-number UI (pixel
    // menus) is 4 x percent / 125 px per unit (100% = 3, 125% = 4), at least 1 and never so big that the 416x240 menus stop
    // fitting; the kit menus follow kit::setUiPercent. Only the world (and the HUD, locked to it: forHud) grows with zoom.
    static constexpr int kUiPercentMin = 50, kUiPercentMax = 125, kUiPercentStep = 5, kUiPercentDefault = 100;
    int uiPercent = 0;  // 0 = no UI size: the UI at the world's own scale (the struct default tests rely on; forHud)
    int viewMode = ViewFill;  // the game sets it from Options (default Fill, GameConfig.h); at 416x240 it is the identity
    int zoomPct = 100;  // editor zoom (100, 75, 50, 25); play and menus always use 100
    bool pixelPerfect = true;  // the struct default keeps the integer layout; the game sets it from Options
    // Editor UI scale (ours: the modern editor layout, game/editor/Editor.h): 0 = off (the UI size above), 1 / 2 / 3 =
    // Small / Medium / Large. Medium follows the window height: about one UI unit per 360th of it, whole pixels so the
    // font stays sharp (720 lines: 2, 1080: 3, 1440: 4); Small is one less (at least 1), Large one more.
    int editorUi = 0;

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
    // layout with no UI size (uiPercent 0) = the world's own scale. The editor's play-test keeps its own sizes (editorUi).
    ScreenLayout forHud() const {
        ScreenLayout h = *this;
        if (editorUi == 0 && uiPercent != 0) {
            h.uiPercent = 0;  // the world's own scale, as the original's HUD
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
        if (viewMode == ViewFill) {
            worldScale = fitOriginal();
            if (worldScale < 1) worldScale = 1;
            // Fill both ways: a few extra rows instead of bars above and below (ours).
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
        worldW = viewW * 100 / zoomPct;
        worldH = viewH * 100 / zoomPct;
        worldPx = static_cast<double>(viewW * worldScale) / worldW;
        uiScale = pickUiScale();
        viewScale = worldScale;
        screenW = viewW * worldScale;
        screenH = viewH * worldScale;
        worldX = (outW - viewW * worldScale) / 2;
        worldY = (outH - viewH * worldScale) / 2;
        finishUi();
    }

private:
    // UI scale from the world scale and the UI size percent: 125% = the world's own scale (HUD, message boxes and menus as
    // big as the game view), less below it, in whole pixels; at least 1, and only as big as lets the 416x240 menus fit.
    int pickUiScale() const {
        int u = worldScale;  // uiPercent 0: the world's own scale (the HUD, tests)
        if (uiPercent > 0) {
            const int p = uiPercent < kUiPercentMin ? kUiPercentMin : uiPercent > kUiPercentMax ? kUiPercentMax : uiPercent;
            u = (4 * p + 62) / 125;  // fixed px per unit, rounded: the window's size or zoom never changes it
        }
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
            const int large = std::max(1, (outH + 60) / 270);
            const float medium = std::max(1.0f, large - 0.5f);
            uiScale = editorUi == 1 ? std::max(1.0f, large - 0.75f) : editorUi == 2 ? medium : static_cast<float>(large);
            // Text never under Medium's size in Small, and never under 2 px per unit (12 px text: smaller, thin
            // letters drop out, e.g. 720p's 1.5).
            editorTextScale = std::max(editorUi == 1 ? medium : 0.0f, uiScale < 2 ? 2.0f : 0.0f);
        } else {
            editorTextScale = 0;
        }
        uiW = static_cast<int>(outW / uiScale);
        uiH = static_cast<int>(outH / uiScale);
        // The game's UI canvas rounds up, so a fill over the whole canvas reaches the window's last pixel column and row
        // (Anthony: "I can see slivers of behind it at the bottom and the right side": 1366x768 at 3x is 455.3 units, and
        // floored it stopped 1 px short; 1777x999, 2 px). The editor keeps its exact units (its docked panels).
        if (editorUi == 0) {
            if (uiW * uiScale < outW) ++uiW;
            if (uiH * uiScale < outH) ++uiH;
        }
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
        if (viewMode == ViewFill) {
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
        if (screenW > outW) screenW = outW;
        if (screenH > outH) screenH = outH;
        worldW = viewW * 100 / zoomPct;
        worldH = viewH * 100 / zoomPct;
        worldPx = static_cast<double>(screenW) / worldW;
        // UI and the old integer scale follow the whole part (the UI stays sharp at whole UI pixels).
        worldScale = std::max(1, static_cast<int>(viewMode == ViewLarge ? sc : fit));
        uiScale = pickUiScale();
        worldX = (outW - screenW) / 2;
        worldY = (outH - screenH) / 2;
        finishUi();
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
