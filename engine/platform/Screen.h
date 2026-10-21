#pragma once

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
// Real pixels = UI units * uiScale. Defaults are the identity (world = UI = window = 416x240), which tests rely on.
struct ScreenLayout {
    static constexpr int kWorldW = 416, kWorldH = 240;  // the original's screen
    static constexpr int kMaxViewW = 960;               // Fill / Large never widen past this (ours)
    static constexpr int kLargeMinH = 270, kLargeMaxH = 360;  // Large view height range (ours: 16:9 tiers 480x270..640x360)

    enum UiSize { Normal = 0, Large = 1, Small = 2 };  // UI scale = world scale - 1 / same / - 2 (at least 1)
    enum ViewMode { ViewOriginal = 0, ViewFill = 1, ViewLarge = 2 };
    int uiSize = Normal;
    int viewMode = ViewOriginal;
    int zoomPct = 100;  // editor zoom (100, 75, 50, 25); play and menus always use 100

    int worldScale = 1, uiScale = 1;
    int viewW = kWorldW, viewH = kWorldH;    // world view at zoom 100 (game pixels); on screen it is view * worldScale
    int worldW = kWorldW, worldH = kWorldH;  // the world target = what the camera shows (view / zoom)
    double worldPx = 1.0;                    // real pixels per world pixel (worldScale * zoom)
    int worldX = 0, worldY = 0;  // world view's top-left on the window (real pixels)
    int uiW = kWorldW, uiH = kWorldH;  // UI canvas size (UI units)
    int menuX = 0, menuY = 0;          // the 416x240 menu area inside the UI canvas (UI units)
    int outW = kWorldW, outH = kWorldH;  // window drawable size the layout was made for (real pixels)

    // UI point -> world-target pixel (0..worldW-1, 0..worldH-1). False when outside the world view.
    bool uiToWorld(int ux, int uy, int& wx, int& wy) const {
        const int px = ux * uiScale - worldX, py = uy * uiScale - worldY;
        wx = px >= 0 ? static_cast<int>(px / worldPx) : -1;
        wy = py >= 0 ? static_cast<int>(py / worldPx) : -1;
        return wx >= 0 && wy >= 0 && wx < worldW && wy < worldH;
    }
    // World-target pixel -> UI units (top-left of that pixel).
    int worldToUiX(int wx) const { return static_cast<int>((worldX + wx * worldPx) / uiScale); }
    int worldToUiY(int wy) const { return static_cast<int>((worldY + wy * worldPx) / uiScale); }

    // Editor zoom: re-lays out for the same window.
    void setZoom(int pct) {
        zoomPct = pct < 10 ? 10 : pct > 100 ? 100 : pct;
        update(outW, outH);
    }

    // Recomputes the layout for a window whose drawable area is ow x oh real pixels.
    void update(int ow, int oh) {
        outW = ow > 0 ? ow : 1;
        outH = oh > 0 ? oh : 1;
        auto fitOriginal = [&] {
            const int sx = outW / kWorldW, sy = outH / kWorldH;
            return sx < sy ? sx : sy;
        };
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
        uiScale = uiSize == Large ? worldScale : worldScale - (uiSize == Small ? 2 : 1);
        if (uiScale < 1) uiScale = 1;
        worldX = (outW - viewW * worldScale) / 2;
        worldY = (outH - viewH * worldScale) / 2;
        uiW = outW / uiScale;
        uiH = outH / uiScale;
        menuX = uiW > kWorldW ? (uiW - kWorldW) / 2 : 0;
        menuY = uiH > kWorldH ? (uiH - kWorldH) / 2 : 0;
    }

private:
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
