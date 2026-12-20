#pragma once
#include <cstdint>
#include <string_view>
#include "engine/ui/UiKit.h"

struct SDL_Renderer;

namespace mvr {

// Editor UI colour themes (ours): one token table that every editor draw call uses (menu bar, tool strip, dock,
// panels, dialogs, tool tips, right-click menu, the classic ribbon). View > Editor theme; saved in
// MyLevels/editor_ui.json. Colours are 0xRRGGBB. Markers drawn over the level (handles, camera box) keep `marker`
// and `danger` readable on any level art, whatever the theme.
struct EditorLook {
    const char* name;
    uint32_t bg;          // behind everything: status bar, dims, dark wells (search box, icon cells)
    uint32_t panel;       // menu bar, tool strip, dock, windows
    uint32_t panelAlt;    // title plates, chips, headers
    uint32_t border;      // panel edges and separators
    uint32_t text;        // normal text
    uint32_t textDim;     // labels, hints, disabled
    uint32_t accent;      // the chosen tab / tool / item
    uint32_t accentText;  // text on accent
    uint32_t selection;   // selected objects and regions, current theme card
    uint32_t hover;       // mouse-over rows and buttons
    uint32_t danger;      // erase cursor, unfinished objects, boundary
    uint32_t scrollbar;
    uint32_t focus;       // focused row's text, window titles
    uint32_t marker;      // handles and markers over the level
    int borderWidth;      // 2: High Contrast
    bool gameWindows;     // dialogs use the game's own window art (Retro Orange)
};

namespace edlook {
enum Id { Dark, Light, Classic, HighContrast, RetroOrange, MidnightBlue, Navy, Red, Green, Purple, Count };  // one list for the editor and the menus (UI theme)
const EditorLook& at(int id);
const EditorLook& cur();
int index();
// Original is an editor-only overlay. The saved UI theme stays in effect elsewhere.
int baseIndex();
void showOriginal(bool on);
void set(int id);

// Drop shadows stay black in every theme (they only darken what is behind).
constexpr uint32_t kShadow = 0x000000;
// Neutral marks over the level (grid, cursor box, the region's move ghost): white reads on any level art.
constexpr uint32_t kOverlay = 0xFFFFFF;

constexpr uint32_t argb(uint32_t rgb, uint8_t a = 0xFF) { return (static_cast<uint32_t>(a) << 24) | (rgb & 0xFFFFFF); }
// Text colours for UiSkin::text / Editor::uiText.
inline unsigned text() { return argb(cur().text); }
inline unsigned textDim() { return argb(cur().textDim); }
inline unsigned focus() { return argb(cur().focus); }
inline unsigned accentText() { return argb(cur().accentText); }

void fill(SDL_Renderer* r, UiRect rc, uint32_t rgb, uint8_t a = 0xFF);
void frame(SDL_Renderer* r, UiRect rc, uint32_t rgb, uint8_t a = 0xFF);
// A dialog window: same geometry as drawWindow (title plate centred on the top edge), in the theme's colours
// (Retro Orange: the game's own window art).
void window(SDL_Renderer* r, const UiSkin& skin, UiRect rc, std::string_view title);
// Pop-up dim over the whole UI canvas.
void dim(SDL_Renderer* r, int w, int h);
// A row / button background: accent when on, hover when hovered, else panelAlt (or nothing).
void rowBack(SDL_Renderer* r, UiRect rc, bool on, bool hover, bool plain = false);
// WCAG contrast ratio of two 0xRRGGBB colours (1 .. 21).
double contrast(uint32_t a, uint32_t b);
// The UI theme for the menus too (design pass, Anthony 2026-12-01): applies theme `id` to the menu kit, colours
// (kit::setTheme) and shapes (kit::setShapes: Classic and Retro Orange are square boxes, the rest pills). Dark keeps
// the kit's own Modern look unchanged.
void applyToKit(int id);
// The theme the menu kit gets (review of 298cd63d): Classic is the editor's look only (Anthony, Dec 16: "classic should
// just be the editor"), so outside the editor a Classic pick gives the Modern menus (Dark); every other theme is the same
// everywhere. inEditor = the editor is the screen showing (the title, Theme Packs and other screens are not).
inline int menuThemeFor(int theme, bool inEditor) { return theme == Classic && !inEditor ? Dark : theme; }
}  // namespace edlook

}  // namespace mvr
