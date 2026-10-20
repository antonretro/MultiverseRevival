#pragma once

namespace mvr {

// How one frame is laid out on the window. The game world is drawn at its own 416x240 and scaled up by a whole
// number (pixel-perfect); the UI (HUD, menus, editor) is drawn afterwards on a canvas with its own, usually smaller,
// whole-number scale, so it is sharp and takes less of the screen. Menus designed for 416x240 are drawn in a
// 416x240 "menu area" centred on the UI canvas.
//
// Real pixels = UI units * uiScale. Defaults are the identity (world = UI = window = 416x240), which tests rely on.
struct ScreenLayout {
    static constexpr int kWorldW = 416, kWorldH = 240;

    enum UiSize { Normal = 0, Large = 1, Small = 2 };  // UI scale = world scale - 1 / same / - 2 (at least 1)
    int uiSize = Normal;

    int worldScale = 1, uiScale = 1;
    int worldX = 0, worldY = 0;  // world view's top-left on the window (real pixels)
    int uiW = kWorldW, uiH = kWorldH;  // UI canvas size (UI units)
    int menuX = 0, menuY = 0;          // the 416x240 menu area inside the UI canvas (UI units)

    // UI point -> world-screen pixel (0..415, 0..239). False when outside the world view.
    bool uiToWorld(int ux, int uy, int& wx, int& wy) const {
        const int px = ux * uiScale - worldX, py = uy * uiScale - worldY;
        wx = px >= 0 ? px / worldScale : -1;
        wy = py >= 0 ? py / worldScale : -1;
        return wx >= 0 && wy >= 0 && wx < kWorldW && wy < kWorldH;
    }
    // World-screen pixel -> UI units (top-left of that pixel).
    int worldToUiX(int wx) const { return (worldX + wx * worldScale) / uiScale; }
    int worldToUiY(int wy) const { return (worldY + wy * worldScale) / uiScale; }

    // Recomputes the layout for a window whose drawable area is outW x outH real pixels.
    void update(int outW, int outH) {
        worldScale = outW / kWorldW < outH / kWorldH ? outW / kWorldW : outH / kWorldH;
        if (worldScale < 1) worldScale = 1;
        uiScale = uiSize == Large ? worldScale : worldScale - (uiSize == Small ? 2 : 1);
        if (uiScale < 1) uiScale = 1;
        worldX = (outW - kWorldW * worldScale) / 2;
        worldY = (outH - kWorldH * worldScale) / 2;
        uiW = outW / uiScale;
        uiH = outH / uiScale;
        menuX = uiW > kWorldW ? (uiW - kWorldW) / 2 : 0;
        menuY = uiH > kWorldH ? (uiH - kWorldH) / 2 : 0;
    }
};

// The layout of the frame being drawn (updated by Window::endWorld).
inline ScreenLayout& screenLayout() {
    static ScreenLayout layout;
    return layout;
}

}  // namespace mvr
