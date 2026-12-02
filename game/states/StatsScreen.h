#pragma once
#include <SDL_keycode.h>
#include <string>
#include <vector>
#include "engine/assets/Sprite.h"
#include "engine/ui/Anim.h"
#include "engine/ui/Kit.h"
#include "game/editor/PixelArtEditor.h"
#include "game/profile/Stats.h"

struct SDL_Renderer;
struct SDL_Texture;

namespace mvr {

class UiSkin;

// Profile / stats screen (1.0 list D3, ours), built on the D1 kit. A traditional stats list (Anthony, 2026-12-01: "why can't we just
// make it a more traditional stats bar? ... an icon on the side and it shows you the icon of the thing"):
//   - header: circle avatar (the painted 16 x 16 icon on its colour, accent ring), name, country flag (WorldFlag sheet), lifetime coins;
//   - left (about 60 %): one row per stat under group headers (Play / Enemies / Items / Editor / Online): icon, name, the number right-aligned
//     in plain text. It scrolls (pad / arrows, wheel, touch drag); every name and number is readable without hovering;
//   - right (about 40 %): the selected stat's picture big and crisp (neoarc's card art, drawn with nearest-neighbour scaling, no blur)
//     and a line about what is counted.
// Data driven: the table kDefs in StatsScreen.cpp has one line per stat (counter, group, name, icon, art file, description). A new stat is
// one line there plus its counter in game/profile/Stats.h and its art file: the rows and the scrolling grow by themselves.
// The numbers are the real counters in game/profile/Stats.h (saved in the config); nothing here is sample data.
//
// Layouts: Single (PC, TV, tablets: header, list + preview, footer), Portrait / narrow (list only; Enter or a second tap opens the details),
// Top (New 3DS top screen / TV: the big avatar, name, coins, and the selected stat's picture + story) and Bottom (the list and Back).
// The 3DS calls drawTop() then (inside Window::beginBottom) drawBottom(); elsewhere draw() picks it.
//
// Keys: Up / Down move (PageUp / PageDown, Home / End jump), Esc / Backspace goes back, F8 closes. Mouse / touch: tap a row to select it,
// drag or wheel to scroll, tap Back.
class StatsScreen {
public:
    enum class Layout { Auto, Single, Portrait, Top, Bottom };  // Portrait = force the list-only layout

    // The game's Sprite folder: WorldFlag (the flag) and Item (the fallback coin).
    void load(const std::string& spriteDir);
    // The played style's UI art is HD (StyleCatalog::isHdStyle): the big art preview scales smoothly instead of nearest (ours).
    void setHd(bool on) { hd_ = on; }
    // Folders that may hold Profile/stat_*.png (the first that has a file wins): the game's "ours" data folders.
    void setArtDirs(std::vector<std::string> dirs) { artDirs_ = std::move(dirs); }
    // Shown in the circle while the profile has no painted avatar (the character's face, like Options > Profile).
    void setFallbackAvatar(pixelart::Bitmap face) { fallback_ = std::move(face); }
    // Display cut-outs and rounded corners (notches, gesture bars), in design units. Android feeds this.
    void setSafeInsets(float left, float top, float right, float bottom) { safe_ = {left, top, right, bottom}; }
    void setLayout(Layout l) { forced_ = l; }  // --profile-layout for screenshots
    void open();
    void close();
    bool active() const { return active_; }
    // Returns true when the screen closed itself (so the caller can restore what was behind it).
    bool key(SDL_Keycode key);
    void pointer(int uiX, int uiY, bool down, bool up);
    void wheel(int dy);
    void draw(SDL_Renderer* r, const UiSkin& skin);        // one canvas: Auto / the forced layout
    void drawTop(SDL_Renderer* r, const UiSkin& skin);     // 3DS top screen / TV
    void drawBottom(SDL_Renderer* r, const UiSkin& skin);  // 3DS bottom screen / GamePad

    // Embedded in the Profile screen's Stats tab: no header, no Back, no overlay. open the tab, draw into `area`, forward the keys
    // (Up / Down / PageUp / PageDown / Home / End) and the pointer / wheel; the list and the preview stack when the area is narrow.
    void openEmbedded();
    void drawEmbedded(SDL_Renderer* r, const UiSkin& skin, kit::FRect area);
    bool atTop() const { return sel_ == 0; }

    int selected() const { return sel_; }  // an index into the stat table (list order)
    bool detailsOpen() const { return details_; }
    bool rowMode() const { return rowMode_; }  // the last draw was the list-only layout (tests, screenshots)

    // The stat table (tests): how many stats, the counter / group / name of one, in list order.
    static int statCount();
    static stats::Counter counterAt(int index);
    static const char* groupAt(int index);
    static const char* nameAt(int index);

private:
    bool hd_ = false;
    struct Insets {
        float l = 0, t = 0, r = 0, b = 0;
    };
    void render(SDL_Renderer* r, const UiSkin& skin, Layout l);
    void drawList(SDL_Renderer* r, kit::FRect area, float t);
    void drawPreview(SDL_Renderer* r, const UiSkin& skin, kit::FRect area, bool big);
    void drawHeader(SDL_Renderer* r, const UiSkin& skin, kit::FRect area, bool big);
    void drawDetailsBody(SDL_Renderer* r, kit::FRect inner, int index, bool big);
    void loadArt(SDL_Renderer* r);
    void move(int by);
    void select(int index);
    void openDetails();
    bool active_ = false, details_ = false, down_ = false, dragging_ = false, longFired_ = false, rowMode_ = false;
    int sel_ = 0, hover_ = -1, tapped_ = -1;
    float openedAt_ = 0, downAt_ = 0;
    float px_ = -1, py_ = -1, downY_ = 0, scrollAtDown_ = 0;
    float scroll_ = 0, viewH_ = 100;
    Insets safe_;
    Layout forced_ = Layout::Auto;
    std::vector<kit::FRect> rowRects_;  // the rows drawn last frame (clipped to the list), with the stat index
    std::vector<int> rowStat_;
    kit::FRect back_{};
    SpriteSheet flags_, items_;
    pixelart::Bitmap fallback_;
    std::vector<std::string> artDirs_;
    std::vector<SDL_Texture*> art_;  // one per stat, null when the file is missing
    bool artTried_ = false;
};

}  // namespace mvr
