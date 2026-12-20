#include "game/editor/EditorLook.h"
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <string>
#include "engine/ui/Kit.h"

namespace mvr::edlook {

namespace {
// name, bg, panel, panelAlt, border, text, textDim, accent, accentText, selection, hover, danger, scrollbar, focus,
// marker, borderWidth, gameWindows. Every pair the editor draws text on is checked in tests/editor_test.cpp
// (text >= 4.5:1, dim / focus >= 3:1).
const EditorLook kLooks[Count] = {
    {"Dark", 0x0B0E19, 0x161A2C, 0x1E2338, 0x2E3556, 0xE1E6F5, 0x959DBA, 0xC8372B, 0xFFFFFF, 0x4C8DFF, 0x272D48,
     0xFF5A4F, 0x3A4268, 0xF6C945, 0xFFD800, 1, false},
    {"Light", 0xD9DEE8, 0xF7F8FB, 0xE4E8F0, 0xA9B1C2, 0x161B29, 0x535B70, 0x2563D9, 0xFFFFFF, 0x2563D9, 0xD3DBEB,
     0xC62828, 0xA7B0C4, 0x8A3A00, 0xFFD800, 1, false},
    // Classic = neoarc's MapEditor (Demo 2.1 MarioMapEditor.exe, an MFC ribbon program), colours measured from a
    // screenshot of it (Anthony, Dec 16: "classic should just be the editor"): F0F0F0 panels, ABABAB around the level,
    // A0A0A0 edges, black text, Windows blue selection. The ribbon's tab strip and group bars: EditorRibbon.cpp.
    {"Classic", 0xABABAB, 0xF0F0F0, 0xFBFBFB, 0xA0A0A0, 0x000000, 0x4A4A4A, 0x0063B1, 0xFFFFFF, 0x3399FF, 0xCCE8FF,
     0xB00000, 0x8A8A8A, 0x003C74, 0xFFD800, 1, false},
    {"High Contrast", 0x000000, 0x000000, 0x000000, 0xFFFFFF, 0xFFFFFF, 0xE0E0E0, 0xFFFF00, 0x000000, 0x00FFFF, 0x0000B0,
     0xFF4040, 0xFFFFFF, 0xFFFF00, 0xFFFF00, 2, false},
    // The game's own orange windows (UIElement panels) with warm chrome around them.
    {"Retro Orange", 0x1E1006, 0x4A250B, 0x6A3410, 0xE89A3C, 0xFFFFFF, 0xF1C99C, 0xF08A24, 0x1A0C00, 0xFFD800, 0x7C4316,
     0xFF6A55, 0xC06A20, 0xFFD800, 0xFFD800, 1, true},
    {"Midnight Blue", 0x040918, 0x0B1633, 0x12224A, 0x2A4783, 0xE6EEFF, 0x98AACF, 0x2F6BEB, 0xFFFFFF, 0x5AA0FF, 0x1B305F,
     0xFF6274, 0x2E4A88, 0x7FD4FF, 0xFFD800, 1, false},
    // UI themes for the whole game (Anthony, 2026-12-01: "navy, red, and a few other kinds"); menus follow too (UiTheme).
    {"Navy", 0x06101F, 0x0D1A31, 0x14233F, 0x2A3E66, 0xE6EEFF, 0x9AAACB, 0x2563EB, 0xFFFFFF, 0x60A5FA, 0x1B2B4B,
     0xFF6B6B, 0x2E4470, 0xFFD166, 0xFFD800, 1, false},
    {"Red", 0x180707, 0x290D0D, 0x361313, 0x5E2424, 0xFFEDED, 0xCDA3A3, 0xC62828, 0xFFFFFF, 0xFF8A80, 0x461B1B,
     0xFFB74D, 0x6A2A2A, 0xFFD54F, 0xFFD800, 1, false},
    {"Green", 0x061309, 0x0B2113, 0x112C1A, 0x245138, 0xE9FFEF, 0x9BC4A8, 0x1E7B34, 0xFFFFFF, 0x66D17A, 0x17381F,
     0xFF7A6B, 0x2B5A3A, 0xFFD54F, 0xFFD800, 1, false},
    {"Purple", 0x0E0819, 0x1A0F2E, 0x24163D, 0x463070, 0xF2EBFF, 0xB2A4D2, 0x7C3AED, 0xFFFFFF, 0xB794F6, 0x2E1D4D,
     0xFF6B8B, 0x4A3478, 0xFFD54F, 0xFFD800, 1, false},
};
int g_index = Dark;
bool g_original = false;

double lin(double c) {
    c /= 255.0;
    return c <= 0.03928 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
}
double lum(uint32_t rgb) {
    return 0.2126 * lin((rgb >> 16) & 0xFF) + 0.7152 * lin((rgb >> 8) & 0xFF) + 0.0722 * lin(rgb & 0xFF);
}
}  // namespace

const EditorLook& at(int id) { return kLooks[std::clamp(id, 0, Count - 1)]; }
const EditorLook& cur() { return kLooks[index()]; }
int baseIndex() { return g_index; }
int index() { return g_original ? Classic : g_index; }
void showOriginal(bool on) { g_original = on; }
void set(int id) { g_index = std::clamp(id, 0, Count - 1); }

void fill(SDL_Renderer* r, UiRect rc, uint32_t rgb, uint8_t a) {
    SDL_SetRenderDrawColor(r, (rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF, a);
    // Edges on whole pixels at the editor's 3.25 / 3.5 px per unit, so neighbouring bars and panels meet with no gap.
    kit::fillRectPx(r, {static_cast<float>(rc.x), static_cast<float>(rc.y), static_cast<float>(rc.w), static_cast<float>(rc.h)});
}

void frame(SDL_Renderer* r, UiRect rc, uint32_t rgb, uint8_t a) {
    SDL_SetRenderDrawColor(r, (rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF, a);
    for (int i = 0; i < (rgb == cur().border ? cur().borderWidth : 1); ++i) {
        const SDL_Rect s{rc.x + i, rc.y + i, rc.w - 2 * i, rc.h - 2 * i};
        SDL_RenderDrawRect(r, &s);
    }
}

void window(SDL_Renderer* r, const UiSkin& skin, UiRect rc, std::string_view title) {
    const EditorLook& L = cur();
    if (L.gameWindows) { drawWindow(r, skin, rc, title); return; }
    fill(r, {rc.x + 3, rc.y + 3, rc.w, rc.h}, kShadow, 0x50);  // drop shadow
    fill(r, rc, L.panel);
    frame(r, rc, L.border);
    if (title.empty()) return;
    const int w = skin.font().textWidth(title) + 16;
    const UiRect plate{rc.x + (rc.w - w) / 2, rc.y - 8, w, 16};
    fill(r, plate, L.accent);
    frame(r, plate, L.border);
    skin.text(r, title, plate.x + plate.w / 2, plate.y + 4, argb(L.accentText), BitmapFont::Align::Center,
              BitmapFont::Style::Plain);
}

void dim(SDL_Renderer* r, int w, int h) { fill(r, {0, 0, w, h}, cur().bg, 0xA0); }

void rowBack(SDL_Renderer* r, UiRect rc, bool on, bool hover, bool plain) {
    const EditorLook& L = cur();
    if (on) fill(r, rc, L.accent);
    else if (hover) fill(r, rc, L.hover);
    else if (!plain) fill(r, rc, L.panelAlt);
}

double contrast(uint32_t a, uint32_t b) {
    const double la = lum(a), lb = lum(b);
    return (std::max(la, lb) + 0.05) / (std::min(la, lb) + 0.05);
}

void applyToKit(int id) {
    // Classic reaches the kit only while the editor shows (menuThemeFor, AppFrame; review of 298cd63d): its pop-ups then
    // take the editor's MapEditor colours, and the game menus stay Modern.
    const EditorLook& t = at(id);
    kit::Shapes sh;
    sh.pills = sh.roundIcons = !(id == Classic || id == RetroOrange);
    sh.squareWindows = !sh.pills;  // Classic box style: square windows too, no rounded corners anywhere (Anthony)
    kit::setShapes(sh);
    if (id == Dark) { kit::setTheme(kit::baseLook()); return; }
    using kit::argb;
    using kit::mix;
    const bool light = lum(t.bg) > 0.4;
    kit::Look l = kit::baseLook();
    l.bg = argb(t.bg);
    l.panel = argb(t.panel);
    l.panelAlt = argb(t.panelAlt);
    l.window = argb(t.panelAlt);
    l.border = argb(t.border);
    l.rim = argb(light ? 0x000000 : 0xFFFFFF, light ? 28 : 20);
    l.button = mix(argb(t.panel), argb(t.text), 0.08f);
    l.hover = argb(t.hover);
    l.press = mix(argb(t.hover), argb(t.text), 0.12f);
    l.text = argb(t.text);
    l.textDim = argb(t.textDim);
    l.textSoft = mix(argb(t.text), argb(t.textDim), 0.5f);
    l.textBright = light ? argb(t.text) : argb(0xFFFFFF);
    l.icon = mix(argb(t.text), argb(t.textDim), 0.3f);
    // Review (contrast): on a light theme the half mix was too faint on the panels (Classic 3.8:1, Light 2.6:1); 0.3 gives
    // Classic 5.0:1 and Light 3.6:1. Dark themes keep the half mix.
    l.iconOff = mix(argb(t.textDim), argb(t.bg), light ? 0.3f : 0.5f);
    l.accent = argb(t.accent);
    l.accentText = argb(t.accentText);
    l.focus = argb(t.focus);
    l.danger = argb(t.danger);
    if (light) { l.ok = argb(0x1B7F37); l.warn = argb(0x9A5B00); }  // readable on a light panel
    l.buttonTop = mix(l.button, argb(t.text), 0.06f);
    l.hoverTop = mix(l.hover, argb(t.text), 0.06f);
    l.shadowAlpha = t.borderWidth > 1 ? 0 : light ? 110 : 255;  // High Contrast: flat
    kit::setTheme(l);
}

}  // namespace mvr::edlook
