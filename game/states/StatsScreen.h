#pragma once
#include <SDL_keycode.h>
#include <string>
#include <vector>
#include "engine/assets/Sprite.h"
#include "engine/ui/Anim.h"
#include "engine/ui/Kit.h"
#include "game/editor/PixelArtEditor.h"

struct SDL_Renderer;
struct SDL_Texture;

namespace mvr {

class UiSkin;

// Profile / stats screen (1.0 list D3, ours), built on the D1 kit. Spec: docs/ui_design_system.md and
// site/mockups/profile.html (sizes are the mockup's 720p pixels / 3, i.e. design units).
//   - header: circle avatar (the painted 16 x 16 icon on its colour, accent ring), name, country flag (WorldFlag sheet),
//     lifetime coins;
//   - ten stat cards, ALL the same size and shape (neoarc's tall portrait card, 338 x 450 art pixels: a 77 px number band
//     over 373 px of picture). The pictures are neoarc's own art in data/ours/Profile (stat_top_1..5 and stat_bottom_1..5);
//     our own numbers are drawn over the band. They pop in staggered and the numbers count up;
//   - a details view for the selected card (what is counted, and where the number is saved).
// The numbers are the real counters in game/profile/Stats.h (saved in the config); nothing here is sample data.
//
// Layout (D17 / D18), never scrolling vertically and never shrinking the cards:
//   grid   two rows of five equal cards, centred, when the cards fit at a readable size (PC, TV, Wii U off-TV, tablets);
//   row    otherwise (narrow window, 3DS bottom screen, phone upright): ONE horizontal row, swipe / scroll left to right
//          with snap per card, edge fades and page dots.
//   Top    New 3DS top screen / Wii U TV: the big avatar, name, flag, coins, and the selected card with its story.
//   Bottom New 3DS bottom screen / Wii U GamePad: only the cards (grid or row by fit) and Back.
// The 3DS calls drawTop() then (inside Window::beginBottom) drawBottom(); elsewhere draw() picks it.
//
// Keys: arrows move (the focus glides, the card lifts and shows its label), Enter / Space opens the details, Esc /
// Backspace goes back, F8 closes. Mouse and touch: tap a card to select, tap it again or long-press for the details,
// drag / wheel to scroll the row.
class StatsScreen {
public:
    enum class Layout { Auto, Single, Portrait, Top, Bottom };  // Portrait = force the one-row layout

    // The game's Sprite folder: WorldFlag (the flag) and Item (the fallback coin).
    void load(const std::string& spriteDir);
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

    int selected() const { return sel_; }
    bool detailsOpen() const { return details_; }
    bool rowMode() const { return rowMode_; }  // the last draw used the one-row layout (tests, screenshots)

private:
    struct Insets {
        float l = 0, t = 0, r = 0, b = 0;
    };
    void render(SDL_Renderer* r, const UiSkin& skin, Layout l);
    void drawCards(SDL_Renderer* r, const UiSkin& skin, kit::FRect area, float t, bool forceRow);
    void drawHeader(SDL_Renderer* r, const UiSkin& skin, kit::FRect area, bool big);
    void drawCard(SDL_Renderer* r, const UiSkin& skin, int i, kit::FRect base, float t, bool interactive);
    void drawDetailsBody(SDL_Renderer* r, kit::FRect inner, int counter, bool big);
    void loadArt(SDL_Renderer* r);
    void move(int dx, int dy);
    void openDetails();
    bool active_ = false, details_ = false, down_ = false, dragging_ = false, longFired_ = false, rowMode_ = false;
    int sel_ = 0, hover_ = -1, tapped_ = -1;
    float openedAt_ = 0, downAt_ = 0;
    float px_ = -1, py_ = -1, downX_ = 0, scrollAtDown_ = 0, lastPx_ = 0, velX_ = 0;
    float scroll_ = 0, maxScroll_ = 0, cardStep_ = 1, viewCards_ = 1;
    anim::SpringValue sx_;
    Insets safe_;
    Layout forced_ = Layout::Auto;
    kit::FocusRim rim_;
    kit::FRect cards_[10];
    kit::FRect back_{};
    SpriteSheet flags_, items_;
    pixelart::Bitmap fallback_;
    std::vector<std::string> artDirs_;
    SDL_Texture* art_[10] = {};
    uint32_t artCol_[10] = {};  // each picture's average colour (top rows for the cut cards, whole picture for the sketches)
    uint32_t bandCol_[10][8] = {};  // the blurred number bar of a cut card: its top rows in eight colours
    bool bandArt_[10] = {};
    bool artTried_ = false;
};

}  // namespace mvr
