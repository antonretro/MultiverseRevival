// Options > Menu look: Classic (Anthony: "a more classic look ... it has the colors and stuff"). The Beta 4 orange-box
// pixel drawing of the Classic Adventure save files and Select World, kept as it was; the kit look (AdventureScreens.cpp)
// is the default. Same state and input as the kit screens: only the drawing and the pointer's hit boxes differ. Drawn
// inside the 416x240 menu area; pointer coordinates are menu-area units.
#include <SDL.h>
#include <algorithm>
#include <string>
#include "engine/platform/Screen.h"
#include "engine/ui/Kit.h"
#include "game/levels/LevelLibrary.h"
#include "game/profile/Profile.h"
#include "game/states/AdventureScreens.h"
#include "game/ui/Hud.h"
#include "game/ui/LevelText.h"

namespace mvr {

namespace {
constexpr int kW = Hud::kScreenW;
constexpr unsigned kHint = UiColor::TextSecondary;  // as MenuScreens.cpp
constexpr unsigned kGold = 0xFFFFD800;
constexpr unsigned kDim = 0xFF707070;
constexpr unsigned kDate = 0xFFA8A8A8;  // last played: a little dimmer than the play time (kHint), still AA on the dark panel
constexpr int kPitch = 11;  // ListView row pitch
// Clips drawing to a box for as long as it lives (text never runs out of its box), then puts the old clip back.
struct ClipUi {
    SDL_Renderer* r;
    SDL_Rect old{0, 0, 0, 0};
    ClipUi(SDL_Renderer* rr, UiRect b) : r(rr) {
        SDL_RenderGetClipRect(r, &old);
        const SDL_Rect c{b.x, b.y, b.w, b.h};
        SDL_RenderSetClipRect(r, &c);
    }
    ~ClipUi() { SDL_RenderSetClipRect(r, old.w > 0 ? &old : nullptr); }
};
// Save files: three cards; the selected one shows its actions in a row at its bottom right.
constexpr int kCardX = 26, kCardY = 30, kCardW = kW - 52, kCardH = 54, kCardGap = 5;
constexpr int kActW = 62, kActH = 11, kActGap = 6;
UiRect cardRect(int s) { return {kCardX, kCardY + s * (kCardH + kCardGap), kCardW, kCardH}; }
UiRect actRect(int s, int k, int columns) {
    const UiRect c = cardRect(s);
    return {c.x + c.w - 8 - (columns - k) * (kActW + kActGap) + kActGap, c.y + c.h - kActH - 6, kActW, kActH};
}
UiRect backRect() { return {kW / 2 - 36, cardRect(adventure::kSlots - 1).y + kCardH + 6, 72, kActH}; }
void solid(SDL_Renderer* r, unsigned argb, int x, int y, int w, int h) {
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, (argb >> 16) & 0xFF, (argb >> 8) & 0xFF, argb & 0xFF, argb >> 24);
    const SDL_Rect rc{x, y, w, h};
    SDL_RenderFillRect(r, &rc);
}
// A card: fill, 1 px rim, corners cut by a pixel.
void card(SDL_Renderer* r, UiRect c, unsigned fill, unsigned rim) {
    solid(r, fill, c.x + 1, c.y + 1, c.w - 2, c.h - 2);
    solid(r, rim, c.x + 1, c.y, c.w - 2, 1);
    solid(r, rim, c.x + 1, c.y + c.h - 1, c.w - 2, 1);
    solid(r, rim, c.x, c.y + 1, 1, c.h - 2);
    solid(r, rim, c.x + c.w - 1, c.y + 1, 1, c.h - 2);
}
// Select World: the world list and the Edit button.
UiRect worldListArea(int visible) { return {60, 40, 140, visible * kPitch}; }
UiRect worldEditRect() { return {kW - 40 - 12 - 64, 16 + 208 - 19, 64, 15}; }
}  // namespace

// --- save files ---

void AdventureSlotScreen::pointerClassic(int x, int y, bool click) {
    const bool moved = x != lastX_ || y != lastY_;
    lastX_ = x;
    lastY_ = y;
    if (!moved && !click) return;
    // A visible action button (the selected card's, or Back) is hit first; elsewhere on a card selects that file.
    const int sel = slot();
    const int back = adventure::kSlots * kColumns;
    for (int i = 0; i < static_cast<int>(menu_.items.size()); ++i) {
        const bool visible = i >= back || i / kColumns == sel;
        const UiRect rc = i >= back ? backRect() : actRect(i / kColumns, i % kColumns, kColumns);
        if (!visible || !menu_.items[static_cast<size_t>(i)].enabled || !rc.contains(x, y)) continue;
        if (i != menu_.focus()) { menu_.setFocus(i); hoverSound_ = MenuSound::Move; }
        if (click) clicked_ = i;
        return;
    }
    for (int s = 0; s < adventure::kSlots; ++s)
        if (cardRect(s).contains(x, y) && s != sel) {
            menu_.setFocus(s * kColumns);
            hoverSound_ = MenuSound::Move;
            return;
        }
}

void AdventureSlotScreen::drawClassic(SDL_Renderer* r, const UiSkin& skin) const {
    drawWindow(r, skin, {14, 8, kW - 28, 226}, "Classic Adventure");
    if (!store_ || !path_) return;
    const int sel = slot();
    const int worlds = std::max(1, static_cast<int>(path_->worlds.size()));
    const BitmapFont& font = skin.font();
    for (int s = 0; s < adventure::kSlots; ++s) {
        const adventure::Slot& sl = store_->slot(s);
        const UiRect c = cardRect(s);
        const bool focused = sel == s;
        card(r, c, focused ? 0xF0183058u : 0xC0201810u, focused ? 0xFFFFD800u : 0xFF6A5030u);
        ClipUi clip(r, {c.x + 1, c.y + 1, c.w - 2, c.h - 2});
        // File badge.
        card(r, {c.x + 6, c.y + 6, 15, 13}, focused ? 0xFFFFD800u : 0xFF6A5030u, focused ? 0xFFFFF0A0u : 0xFF8A7050u);
        skin.text(r, std::to_string(s + 1), c.x + 14, c.y + 8, focused ? 0xFF201000 : UiColor::Text, BitmapFont::Align::Center, false);
        if (!sl.used) {
            skin.text(r, "Empty file", c.x + 30, c.y + 9, focused ? UiColor::Text : kHint);
            skin.text(r, fitText(font, "Start a new adventure at World 1-1", c.w - 40), c.x + 30, c.y + 22, kHint);
        } else {
            // Picture: the avatar at 2x, or the name's first letter when none was painted.
            const UiRect pic{c.x + 28, c.y + 7, 34, 34};
            const uint32_t bgc = profile::avatarBgArgb(sl.avatarBg);
            card(r, pic, bgc ? bgc : 0xFF0C1428u, 0xFF485880u);
            bool painted = false;
            for (int i = 0; i < sl.avatar.w * sl.avatar.h && !painted; ++i)
                painted = pixelart::channel(sl.avatar.get(i % sl.avatar.w, i / sl.avatar.w), 3) != 0;
            if (painted) drawAvatarAt(r, sl.avatar, pic.x + 1, pic.y + 1, 2);
            else if (fallback_.w > 0) drawAvatarAt(r, fallback_, pic.x + 1, pic.y + 1, 2);
            else skin.text(r, sl.name.substr(0, 1), pic.x + pic.w / 2, pic.y + 13, kGold, BitmapFont::Align::Center);
            const int tx = c.x + 70;
            const int rightW = 76;  // time + date column on the right
            skin.text(r, fitText(font, sl.name, c.x + c.w - 8 - rightW - tx), tx, c.y + 4, kGold);
            skin.text(r, fitText(font, sl.finished ? std::string("All clear!") : sl.progressText(*path_), c.x + c.w - 8 - rightW - tx), tx, c.y + 15);
            skin.text(r, fitText(font, "Lives " + std::to_string(sl.lives) + "   Coins " + std::to_string(sl.coins) + "   Score " + std::to_string(sl.score),
                                 c.x + c.w - 8 - tx),
                      tx, c.y + 26, 0xFFD0D0E0);
            // World progress: one square per world, filled when every course in it is cleared, gold for the current one.
            const int at = std::max(0, path_->indexOf(sl.course));
            for (int w = 0; w < worlds && w < 8; ++w) {
                bool all = !path_->worlds[static_cast<size_t>(w)].courses.empty();
                bool here = false;
                for (int ci : path_->worlds[static_cast<size_t>(w)].courses) {
                    all = all && sl.hasCleared(path_->courses[static_cast<size_t>(ci)].stem);
                    here = here || ci == at;
                }
                const unsigned col = all ? 0xFF58D800u : (here && !sl.finished) ? 0xFFFFD800u : 0xFF384060u;
                card(r, {tx + w * 9, c.y + 40, 7, 7}, col, 0xFF000000u);
            }
            // Top right: time played and last played.
            skin.text(r, adventure::formatPlayTime(sl.playSeconds), c.x + c.w - 8, c.y + 6, kHint, BitmapFont::Align::Right);
            if (sl.lastPlayed > 0) skin.text(r, formatDate(sl.lastPlayed), c.x + c.w - 8, c.y + 17, kDate, BitmapFont::Align::Right);
        }
        if (!focused) continue;
        // The selected file's actions.
        for (int k = 0; k < kColumns; ++k) {
            const int i = s * kColumns + k;
            const UiButton& b = menu_.items[static_cast<size_t>(i)];
            if (!b.enabled) continue;
            const UiRect rc = actRect(s, k, kColumns);
            const bool on = menu_.focus() == i;
            card(r, {rc.x - 2, rc.y - 2, rc.w + 4, rc.h + 4}, on ? 0xFFFFD800u : 0xFF0C1428u, on ? 0xFFFFF0A0u : 0xFF7078B0u);
            skin.text(r, fitText(font, b.label, rc.w - 2), rc.x + rc.w / 2, rc.y + 2, on ? 0xFF201000 : UiColor::Text, BitmapFont::Align::Center,
                      false);
        }
    }
    const UiRect bk = backRect();
    const bool on = sel < 0;
    card(r, {bk.x - 2, bk.y - 2, bk.w + 4, bk.h + 4}, on ? 0xFFFFD800u : 0xFF3A2410u, on ? 0xFFFFF0A0u : 0xFF8A7050u);
    skin.text(r, menu_.items.back().label, bk.x + bk.w / 2, bk.y + 2, on ? 0xFF201000 : UiColor::Text, BitmapFont::Align::Center, false);
    skin.text(r, "Up / Down: file    Left / Right: action", kW / 2, 223, kHint, BitmapFont::Align::Center);
}

// --- Select World ---

void WorldSelectScreen::pointerClassic(int x, int y, bool click) {
    const bool moved = x != lastX_ || y != lastY_;
    lastX_ = x;
    lastY_ = y;
    if (click && worldEditRect().contains(x, y)) {  // the Edit button (mouse, or a tap)
        editRequested_ = true;
        return;
    }
    const UiRect a = worldListArea(list_.visible);
    if (!a.contains(x, y) || list_.rows.empty()) return;
    const int row = list_.first() + (y - a.y) / kPitch;
    if (row >= static_cast<int>(list_.rows.size())) return;
    if ((moved || click) && row != list_.focus()) {
        list_.setFocus(row);
        hoverSound_ = MenuSound::Move;
    }
    if (click) clicked_ = true;
}

void WorldSelectScreen::drawClassic(SDL_Renderer* r, const UiSkin& skin) const {
    const UiRect win{40, 16, kW - 80, 208};
    drawWindow(r, skin, win, "Select World");
    if (!path_ || !slot_) return;
    const UiRect a = worldListArea(list_.visible);
    list_.draw(r, skin, {a.x - 2, a.y, a.w, 0}, kPitch);
    // The focused world's courses on the right: cleared ones in gold, the next one marked.
    const int f = list_.focus();
    if (f < 0 || f >= static_cast<int>(path_->worlds.size())) return;
    const adventure::World& w = path_->worlds[static_cast<size_t>(f)];
    const int x = 222;
    {
        ClipUi clip(r, {x - 2, 36, win.x + win.w - x - 6, 150});
        skin.text(r, w.name, x, 42, kGold);
        int y = 56;
        for (int c : w.courses) {
            const adventure::Course& co = path_->courses[static_cast<size_t>(c)];
            const bool done = slot_->hasCleared(co.stem);
            const bool next = co.stem == slot_->course && !slot_->finished;
            skin.text(r, co.label + (done ? "   cleared" : next ? "   next" : ""), x + 6, y, done ? kGold : next ? UiColor::Text : kDim);
            y += 11;
            if (y > 180) break;
        }
    }
    skin.text(r, f < unlocked_ ? "Play this world" : "Clear the world before it first", win.x + 12, win.y + win.h - 14, kHint);
    // Edit (Open in Editor, ours): a pencil button, also key E / pad X; dimmed for a locked world.
    const UiRect e = worldEditRect();
    const bool can = f < unlocked_;
    const bool hot = can && e.contains(lastX_, lastY_);
    skin.panel(r, e, PanelStyle::Rounded, hot ? 0xE0505070u : 0xC0303040u);
    const unsigned col = can ? UiColor::Text : kDim;
    if (!kit::iconAt(r, kit::Icon::Pencil, e.x + 9.0f, e.y + e.h / 2.0f, 10, col, static_cast<float>(screenLayout().uiScale)))
        skin.text(r, "*", e.x + 5, e.y + 4, col);
    skin.text(r, "Edit  X", e.x + 18, e.y + 4, col);
}

}  // namespace mvr
