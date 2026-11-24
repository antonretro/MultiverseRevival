#include "game/editor/EditorLook.h"
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <string>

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
    // The original MapEditor is a Windows MFC program: grey 3D panels, navy title bars, black text.
    {"Classic", 0xABA8A0, 0xD4D0C8, 0xC8C4BC, 0x808080, 0x000000, 0x404040, 0x0A246A, 0xFFFFFF, 0x316AC5, 0xE8E4DC,
     0xB00000, 0xA0A0A0, 0x0A246A, 0xFFD800, 1, false},
    {"High Contrast", 0x000000, 0x000000, 0x000000, 0xFFFFFF, 0xFFFFFF, 0xE0E0E0, 0xFFFF00, 0x000000, 0x00FFFF, 0x0000B0,
     0xFF4040, 0xFFFFFF, 0xFFFF00, 0xFFFF00, 2, false},
    // The game's own orange windows (UIElement panels) with warm chrome around them.
    {"Retro Orange", 0x1E1006, 0x4A250B, 0x6A3410, 0xE89A3C, 0xFFFFFF, 0xF1C99C, 0xF08A24, 0x1A0C00, 0xFFD800, 0x7C4316,
     0xFF6A55, 0xC06A20, 0xFFD800, 0xFFD800, 1, true},
    {"Midnight Blue", 0x040918, 0x0B1633, 0x12224A, 0x2A4783, 0xE6EEFF, 0x98AACF, 0x2F6BEB, 0xFFFFFF, 0x5AA0FF, 0x1B305F,
     0xFF6274, 0x2E4A88, 0x7FD4FF, 0xFFD800, 1, false},
};
int g_index = Dark;

double lin(double c) {
    c /= 255.0;
    return c <= 0.03928 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
}
double lum(uint32_t rgb) {
    return 0.2126 * lin((rgb >> 16) & 0xFF) + 0.7152 * lin((rgb >> 8) & 0xFF) + 0.0722 * lin(rgb & 0xFF);
}
}  // namespace

const EditorLook& at(int id) { return kLooks[std::clamp(id, 0, Count - 1)]; }
const EditorLook& cur() { return kLooks[g_index]; }
int index() { return g_index; }
void set(int id) { g_index = std::clamp(id, 0, Count - 1); }

void fill(SDL_Renderer* r, UiRect rc, uint32_t rgb, uint8_t a) {
    SDL_SetRenderDrawColor(r, (rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF, a);
    const SDL_Rect s{rc.x, rc.y, rc.w, rc.h};
    SDL_RenderFillRect(r, &s);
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

}  // namespace mvr::edlook
