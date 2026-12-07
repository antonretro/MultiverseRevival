#include <chrono>
#include "game/profile/NameFilter.h"
#include "game/states/AvatarScreens.h"
#include "engine/platform/GamePad.h"
#include <algorithm>
#include <cmath>
#include "game/profile/Profile.h"
#include "game/states/AdventureScreens.h"
#include "engine/platform/Screen.h"
#include "engine/ui/Kit.h"
#include "engine/ui/Anim.h"
#include "game/ui/LevelText.h"
#include "game/ui/Hud.h"

namespace mvr {

namespace {
constexpr int kW = Hud::kScreenW;
constexpr unsigned kHint = UiColor::TextSecondary, kGold = 0xFFFFD800;
void solid(SDL_Renderer* r, unsigned argb, int x, int y, int w, int h) {
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, (argb >> 16) & 0xFF, (argb >> 8) & 0xFF, argb & 0xFF, argb >> 24);
    const SDL_Rect rc{x, y, w, h};
    SDL_RenderFillRect(r, &rc);
}
void plate(SDL_Renderer* r, UiRect c, unsigned fill, unsigned rim) {
    solid(r, fill, c.x + 1, c.y + 1, c.w - 2, c.h - 2);
    solid(r, rim, c.x + 1, c.y, c.w - 2, 1);
    solid(r, rim, c.x + 1, c.y + c.h - 1, c.w - 2, 1);
    solid(r, rim, c.x, c.y + 1, 1, c.h - 2);
    solid(r, rim, c.x + c.w - 1, c.y + 1, 1, c.h - 2);
}
bool sameBitmap(const pixelart::Bitmap& a, const pixelart::Bitmap& b) { return a.w == b.w && a.h == b.h && a.px == b.px; }

// A kit (Phosphor) icon inside this 416x240 pixel-skin screen: x, y, size are menu-area pixels. The kit canvas covers the
// whole output, so the position is moved by the menu area's offset and both are scaled by uiScale / kit scale (1 at 720p).
void kitIconAt(SDL_Renderer* r, kit::Icon icon, float x, float y, float size, kit::Argb color) {
    const ScreenLayout& s = screenLayout();
    const kit::Canvas cv = kit::begin(r);
    const float k = static_cast<float>(s.uiScale) / cv.scale;
    kit::icon(r, icon, (static_cast<float>(s.menuX) + x) * k, (static_cast<float>(s.menuY) + y) * k, size * k, color);
    kit::end(r);
}
}  // namespace

// --- AvatarPickScreen ---

void AvatarPickScreen::open(std::vector<std::pair<std::string, pixelart::Bitmap>> icons, const pixelart::Bitmap& current,
                            std::vector<pixelart::Bitmap> slots, int activeSlot) {
    icons_ = std::move(icons);
    slots_ = std::move(slots);
    activeSlot_ = activeSlot < static_cast<int>(slots_.size()) ? activeSlot : -1;
    current_ = -1;
    if (activeSlot_ < 0)
        for (size_t i = 0; i < icons_.size(); ++i)
            if (sameBitmap(icons_[i].second, current)) current_ = 1 + kSlotCells + static_cast<int>(i);
    focus_ = activeSlot_ >= 0 ? 1 + activeSlot_ : current_ > 0 ? current_ : (icons_.empty() ? 0 : 1 + kSlotCells);
    clicked_ = clickedBar_ = bar_ = deleteAsk_ = slot_ = -1;
    pending_ = Action::None;
    sound_.clear();
    shell_.open();
    hits_.valid = false;
}

void AvatarPickScreen::setSlots(std::vector<pixelart::Bitmap> slots, int activeSlot) {
    slots_ = std::move(slots);
    activeSlot_ = activeSlot < static_cast<int>(slots_.size()) ? activeSlot : -1;
    deleteAsk_ = -1;
    bar_ = -1;
    if (focus_ >= 1 && focus_ <= kSlotCells && focus_ - 1 >= static_cast<int>(slots_.size()))  // the focused slot went away
        focus_ = std::max(0, static_cast<int>(slots_.size()));
}

UiRect AvatarPickScreen::cellRect(int i) const {
    const int x0 = kW / 2 - kCols * kCell / 2;
    return {x0 + (i % kCols) * kCell, 34 + (i / kCols) * kCell, kCell - 2, kCell - 2};
}

UiRect AvatarPickScreen::barRect(int b) const {
    const int rows = (count() + kCols - 1) / kCols;
    const int x0 = kW / 2 - kCols * kCell / 2;
    return {x0 + b * 70, 34 + rows * kCell + 1, 66, 16};
}

void AvatarPickScreen::pointer(int x, int y, bool click) {
    const bool moved = x != lastX_ || y != lastY_;
    lastX_ = x;
    lastY_ = y;
    if (!classic_) {  // the kit window: the rectangles of the last drawn frame, in kit units
        advui::toKit(x, y, ptrX_, ptrY_);
        if (!hits_.valid) return;
        if (onSlot() || bar_ >= 0)
            for (int b = 0; b < 3; ++b)
                if (hits_.bar[b].contains(ptrX_, ptrY_)) {
                    if (click) clickedBar_ = b;
                    return;
                }
        for (int i = 0; i < count() && i < static_cast<int>(hits_.cell.size()); ++i)
            if (hits_.cell[static_cast<size_t>(i)].contains(ptrX_, ptrY_)) {
                if ((moved || click) && i != focus_) { focus_ = i; bar_ = -1; hoverSound_ = MenuSound::Move; }
                if (click) clicked_ = i;
                return;
            }
        return;
    }
    if (onSlot() || bar_ >= 0)
        for (int b = 0; b < 3; ++b)
            if (barRect(b).contains(x, y)) {
                if (click) clickedBar_ = b;
                return;
            }
    for (int i = 0; i < count(); ++i)
        if (cellRect(i).contains(x, y)) {
            if ((moved || click) && i != focus_) { focus_ = i; bar_ = -1; hoverSound_ = MenuSound::Move; }
            if (click) clicked_ = i;
            return;
        }
}

AvatarPickScreen::Action AvatarPickScreen::slotAction(int which) {
    if (!onSlot()) return Action::None;
    slot_ = focus_ - 1;
    sound_ = MenuSound::Confirm;
    if (which == 0) return Action::EditSlot;
    if (which == 1) return Action::DuplicateSlot;
    if (deleteAsk_ != slot_) {  // delete asks twice, so a stray press never loses a picture
        deleteAsk_ = slot_;
        sound_ = MenuSound::Move;
        return Action::None;
    }
    deleteAsk_ = -1;
    return Action::DeleteSlot;
}

void AvatarPickScreen::key(SDL_Keycode k) {
    if (!onSlot()) return;
    if (k == SDLK_e) pending_ = Action::EditSlot;
    else if (k == SDLK_d) pending_ = Action::DuplicateSlot;
    else if (k == SDLK_DELETE || k == SDLK_x) pending_ = Action::DeleteSlot;
}

AvatarPickScreen::Action AvatarPickScreen::update(const UiInput& in) {
    const int clicked = clicked_, clickedBar = clickedBar_;
    clicked_ = clickedBar_ = -1;
    const std::string hover = hoverSound_;  // a hover cue plays once
    hoverSound_.clear();
    sound_.clear();
    if (pending_ != Action::None) {
        const Action p = pending_;
        pending_ = Action::None;
        return slotAction(p == Action::EditSlot ? 0 : p == Action::DuplicateSlot ? 1 : 2);
    }
    if (clickedBar >= 0) return slotAction(clickedBar);
    const int n = count();
    auto choose = [&](int i) {
        sound_ = MenuSound::Confirm;
        focus_ = i;
        if (i == 0) {
            if (static_cast<int>(slots_.size()) >= kSlotCells) { sound_ = MenuSound::Move; return Action::None; }  // all 10 used
            return Action::Paint;
        }
        if (i <= kSlotCells) {
            if (i - 1 < static_cast<int>(slots_.size())) { slot_ = i - 1; return Action::PickSlot; }
            return Action::Paint;  // an empty slot paints a new one (it is the next free slot, so there is room)
        }
        return Action::Pick;
    };
    if (clicked >= 0) return choose(clicked);
    sound_ = hover;
    if (in.cancel) {
        if (bar_ >= 0) { bar_ = -1; return Action::None; }
        if (deleteAsk_ >= 0) { deleteAsk_ = -1; return Action::None; }
        return Action::Back;
    }
    if (bar_ >= 0) {  // the Edit / Copy / Delete buttons
        if (in.confirm) return slotAction(bar_);
        const int was = bar_;
        if (in.left && bar_ > 0) { --bar_; sound_ = MenuSound::Move; }
        if (in.right && bar_ < 2) { ++bar_; sound_ = MenuSound::Move; }
        if (in.up || in.nextTab || in.prevTab) { bar_ = -1; sound_ = MenuSound::Move; }
        if (bar_ != was) deleteAsk_ = -1;
        return Action::None;
    }
    if (in.confirm) return choose(focus_);
    if ((in.nextTab || in.prevTab) && onSlot()) { bar_ = 0; sound_ = MenuSound::Move; return Action::None; }
    int f = focus_;
    if (in.left) f = (f + n - 1) % n;
    if (in.right) f = (f + 1) % n;
    if (in.up) f = f - kCols >= 0 ? f - kCols : f;
    if (in.down) f = f + kCols < n ? f + kCols : f;
    if (f != focus_) { focus_ = f; sound_ = MenuSound::Move; deleteAsk_ = -1; }
    return Action::None;
}

void AvatarPickScreen::drawClassic(SDL_Renderer* r, const UiSkin& skin) const {
    const int rows = (count() + kCols - 1) / kCols;
    const UiRect win{kW / 2 - kCols * kCell / 2 - 12, 6, kCols * kCell + 22, 24 + rows * kCell + 20 + 14};
    drawWindow(r, skin, win, "Choose your icon");
    const uint32_t bgc = profile::avatarBgArgb(profile::current().avatarBg);  // the icon colour behind every choice
    const bool full = static_cast<int>(slots_.size()) >= kSlotCells;
    for (int i = 0; i < count(); ++i) {
        const UiRect c = cellRect(i);
        const bool on = i == focus_ && bar_ < 0;
        const bool isSlot = i >= 1 && i <= kSlotCells, filled = isSlot && i - 1 < static_cast<int>(slots_.size());
        const bool mine = isSlot ? i - 1 == activeSlot_ && filled : i == current_;
        plate(r, c, on ? 0xFF203A70u : isSlot && !filled ? 0xFF0E1224u : 0xFF141A30u, on ? kGold : mine ? 0xFF58D800u : 0xFF485070u);
        if (i == 0 || (isSlot && !filled)) {  // Paint = a pencil, an empty slot = a plus: kit icons, centred, no text (the line below names them)
            const bool paint = i == 0, dim = !paint || full;
            const kit::Argb col = on ? 0xFFFFD800u : dim ? 0x99B8C0E0u : 0xFFFFFFFFu;
            kitIconAt(r, paint ? kit::Icon::Pencil : kit::Icon::Plus, c.x + c.w / 2.0f, c.y + c.h / 2.0f, 20, col);
            continue;
        }
        const pixelart::Bitmap& pic = isSlot ? slots_[static_cast<size_t>(i - 1)] : icons_[static_cast<size_t>(i - 1 - kSlotCells)].second;
        if (bgc) solid(r, bgc, c.x + c.w / 2 - 16, c.y + c.h / 2 - 16, 32, 32);
        drawAvatarAt(r, pic, c.x + c.w / 2 - 16, c.y + c.h / 2 - 16, 2);
    }
    // Edit / Copy / Delete for the focused slot (touch, mouse, or R / E then left / right).
    if (onSlot() || bar_ >= 0) {
        static const char* kNames[3] = {"Edit", "Copy", "Delete"};
        for (int b = 0; b < 3; ++b) {
            const UiRect k = barRect(b);
            const bool on = bar_ == b, ask = b == 2 && deleteAsk_ >= 0;
            plate(r, k, on ? 0xFFFFD800u : ask ? 0xFF8A1818u : 0xFF141A30u, on ? 0xFFFFF0A0u : 0xFF485070u);
            skin.text(r, ask ? "Sure?" : kNames[b], k.x + k.w / 2, k.y + 4, on ? 0xFF201000 : UiColor::Text, BitmapFont::Align::Center, false);
        }
    }
    std::string label;
    if (focus_ == 0) label = full ? "All 10 slots are used: delete one first" : "Paint a new icon";
    else if (focus_ <= kSlotCells)
        label = focus_ - 1 < static_cast<int>(slots_.size()) ? "My icon " + std::to_string(focus_) + (focus_ - 1 == activeSlot_ ? " (in use)" : "")
                                                              : "Empty slot: paint a new icon";
    else label = icons_[static_cast<size_t>(focus_ - 1 - kSlotCells)].first;
    const int barY = barRect(0).y;  // the label shares the row with the Edit / Copy / Delete buttons (centred when they are hidden)
    if (onSlot() || bar_ >= 0) skin.text(r, fitText(skin.font(), label, win.w - 230), kW / 2 - kCols * kCell / 2 + 214, barY + 4, kGold, BitmapFont::Align::Left);
    else skin.text(r, fitText(skin.font(), label, win.w - 20), kW / 2, barY + 4, kGold, BitmapFont::Align::Center);
    skin.text(r, fitText(skin.font(), onSlot() ? (PadPrompts::active ? Prompt::label(Prompt::Confirm) + ": use   " + Prompt::tabs() + ": edit / copy / delete   " + Prompt::label(Prompt::Back) + ": back"
                                                                    : std::string("Enter: use  E edit  D copy  Del remove  Esc: back"))
                                                         : Prompt::move() + ": choose   " + Prompt::label(Prompt::Confirm) + ": pick   " + Prompt::label(Prompt::Back) + ": back", win.w - 20),
              kW / 2, win.y + win.h - 14, kHint, BitmapFont::Align::Center);
}

namespace {
using kit::FRect;
// A 16 x 16 picture centred in a square box (kit units): whole device pixels per picture pixel, so the cells never leave seams.
void bitmapIn(SDL_Renderer* r, const pixelart::Bitmap& b, FRect box) {
    if (b.w == 0) return;
    const float sc = kit::canvas().scale;
    const int side = std::max(b.w, b.h);
    const float devPx = std::max(1.0f, std::floor(box.w * sc / static_cast<float>(side)));  // device pixels per picture pixel
    const float cell = devPx / sc;
    const float ox = box.cx() - cell * b.w / 2, oy = box.cy() - cell * b.h / 2;
    for (int py = 0; py < b.h; ++py)
        for (int px = 0; px < b.w; ++px) {
            const pixelart::Colour c = b.get(px, py);
            if (pixelart::channel(c, 3) == 0) continue;
            const uint32_t rgb = (pixelart::channel(c, 0) << 16) | (pixelart::channel(c, 1) << 8) | pixelart::channel(c, 2);
            kit::fill(r, {std::round((ox + px * cell) * sc) / sc, std::round((oy + py * cell) * sc) / sc, cell, cell}, kit::argb(rgb));
        }
}
// A hint that fits: the first of the forms that does, else the last one cut.
std::string fitHint(const std::vector<std::string>& forms, float size, float maxW) {
    for (const std::string& f : forms)
        if (kit::textW(f, size, kit::Weight::Bold) <= maxW) return f;
    return kit::fit(forms.back(), size, maxW, kit::Weight::Bold);
}
}  // namespace

void AvatarPickScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    if (classic_) {  // Options > Menu look: Classic = the Beta 4 gold frame in the menu area
        drawClassic(r, skin);
        return;
    }
    kit::loadFonts(r);
    kit::setPixelFont(&skin);
    const kit::Canvas cv = kit::begin(r);
    const kit::Look& L = kit::look();
    const float px1 = 1.0f / cv.scale;
    const std::string chip = std::to_string(slots_.size()) + " of " + std::to_string(kSlotCells) + " icons saved";
    const advui::Frame fr = shell_.begin(r, cv, "Choose your icon", kit::Icon::Char, chip, 420, 280, hits_.back.contains(ptrX_, ptrY_));
    Hits h;
    h.back = fr.back;
    h.cell.assign(static_cast<size_t>(count()), {});
    const int rows = (count() + kCols - 1) / kCols;
    const float pad = 5, gap = 2.5f;
    const float cell = std::clamp(std::min((fr.body.w - 2 * pad - (kCols - 1) * gap) / kCols, (fr.body.h - 2 * pad - (rows - 1) * gap) / rows), 12.0f, 40.0f);
    const float gridW = kCols * cell + (kCols - 1) * gap, gridH = rows * cell + (rows - 1) * gap;
    const float x0 = fr.body.x + (fr.body.w - gridW) / 2, y0 = fr.body.y + (fr.body.h - gridH) / 2;
    const uint32_t bgc = profile::avatarBgArgb(profile::current().avatarBg);  // the icon colour behind every choice
    const bool full = static_cast<int>(slots_.size()) >= kSlotCells;
    for (int i = 0; i < count(); ++i) {
        const FRect c{x0 + (i % kCols) * (cell + gap), y0 + (i / kCols) * (cell + gap), cell, cell};
        h.cell[static_cast<size_t>(i)] = c;
        const bool on = i == focus_ && bar_ < 0, hov = c.contains(ptrX_, ptrY_);
        const bool isSlot = i >= 1 && i <= kSlotCells, filled = isSlot && i - 1 < static_cast<int>(slots_.size());
        const bool mine = isSlot ? i - 1 == activeSlot_ && filled : i == current_;
        const float rad = kit::rCard;
        kit::roundFill(r, c, rad, on ? kit::mix(L.panel, L.accent, 0.22f) : isSlot && !filled ? L.panelAlt : L.panel);
        if (hov && !on) kit::roundFill(r, c, rad, kit::withAlpha(L.hover, 0.5f));
        kit::roundFrame(r, c, rad, on ? std::max(px1, 1.0f) : px1, on ? L.accent : mine ? L.ok : kit::withAlpha(L.rim, 0.7f));
        if (i == 0 || (isSlot && !filled)) {  // Paint = a pencil, an empty slot = a plus
            const bool paint = i == 0, dim = !paint || full;
            kit::icon(r, paint ? kit::Icon::Pencil : kit::Icon::Plus, c.cx(), c.cy(), cell * 0.5f, on ? L.accent : dim ? L.textDim : L.text);
            continue;
        }
        const pixelart::Bitmap& pic = isSlot ? slots_[static_cast<size_t>(i - 1)] : icons_[static_cast<size_t>(i - 1 - kSlotCells)].second;
        const FRect pb = c.inset(cell * 0.12f);
        if (bgc) kit::roundFill(r, pb, 2, kit::argb(bgc & 0xFFFFFF));
        bitmapIn(r, pic, pb);
        if (mine) kit::circle(r, c.r() - 3, c.y + 3, 1.8f, L.ok);  // the one in use
    }
    if (focus_ >= 0 && focus_ < count() && bar_ < 0) {  // the focused cell lifts its rim over its neighbours
        const FRect c = h.cell[static_cast<size_t>(focus_)];
        kit::roundFrame(r, c.inset(-0.6f), kit::rCard + 0.6f, 1.2f, kit::withAlpha(L.accent, 0.8f));
    }
    // footer: the focused icon's name on the left; on one of my icons the Edit / Copy / Delete pills (touch, mouse, or tabs then left / right)
    std::string label;
    if (focus_ == 0) label = full ? "All 10 slots are used: delete one first" : "Paint a new icon";
    else if (focus_ <= kSlotCells)
        label = focus_ - 1 < static_cast<int>(slots_.size()) ? "My icon " + std::to_string(focus_) + (focus_ - 1 == activeSlot_ ? " (in use)" : "")
                                                              : "Empty slot: paint a new icon";
    else label = icons_[static_cast<size_t>(focus_ - 1 - kSlotCells)].first;
    const float small = 14.0f / 3;
    float rightEdge = fr.foot.r() - 8;
    if (onSlot() || bar_ >= 0) {
        static const char* kNames[3] = {"Edit", "Copy", "Delete"};
        const float bw = 40, bh = std::min(15.0f, fr.foot.h - 5), bg = 3;
        for (int b = 2; b >= 0; --b) {
            const FRect k{rightEdge - bw, fr.foot.cy() - bh / 2, bw, bh};
            h.bar[b] = k;
            const bool ask = b == 2 && deleteAsk_ >= 0;
            kit::button(r, anim::id("pick.bar", static_cast<uint32_t>(b) + 1), k, ask ? "Sure?" : kNames[b], ask, {k.contains(ptrX_, ptrY_), false, bar_ == b, false},
                        kit::Icon::None, small);
            if (b == 2 && !ask) kit::roundFrame(r, k, kit::pressR(k), px1, kit::withAlpha(L.danger, 0.55f));
            rightEdge = k.x - bg;
        }
        if (PadPrompts::active) {  // how a pad reaches the pills
            const std::string t = Prompt::tabs();
            const float w = kit::textW(t, small, kit::Weight::Bold);
            kit::textMid(r, t, rightEdge - w - 3, fr.foot.y, fr.foot.h, small, L.textDim, kit::Align::Left, kit::Weight::Bold);
            rightEdge -= w + 8;
        }
        kit::textMid(r, kit::fit(label, small, rightEdge - fr.foot.x - 14, kit::Weight::Bold), fr.foot.x + 8, fr.foot.y, fr.foot.h, small, L.text,
                     kit::Align::Left, kit::Weight::Bold);
    } else {
        const std::string hint = fitHint({Prompt::fmt("{MOVE}  choose      {OK}  pick      {BACK}  back"), Prompt::fmt("{MOVE} choose  {OK} pick  {BACK} back"), Prompt::fmt("{OK} pick  {BACK} back")}, small, fr.foot.w * 0.5f);
        const float hw = kit::textW(hint, small, kit::Weight::Bold);
        kit::textMid(r, kit::fit(label, small, rightEdge - hw - fr.foot.x - 24, kit::Weight::Bold), fr.foot.x + 8, fr.foot.y, fr.foot.h, small, L.text,
                     kit::Align::Left, kit::Weight::Bold);
        kit::textMid(r, hint, rightEdge, fr.foot.y, fr.foot.h, small, L.textDim, kit::Align::Right, kit::Weight::Bold);
    }
    shell_.end(r);
    h.valid = true;
    hits_ = h;
    kit::end(r);
}

// --- NamePromptScreen ---

void NamePromptScreen::open(const std::string& name, bool firstRun) {
    firstRun_ = firstRun;
    error_ = false;
    suggested_ = name == profile::kDefaultName;
    seed_ = static_cast<uint32_t>(std::chrono::steady_clock::now().time_since_epoch().count());
    draft_ = name == profile::kDefaultName ? namefilter::randomName(seed_) : name;  // the suggestion is a random name
    // A phone-style keyboard, 10 key units across: digits, qwerty, and a bottom row of Skip / Space / OK. Letters, digits and
    // spaces only (the name filter); Shift capitalises the next letter.
    cells_.clear();
    auto add = [&](const std::string& l, int row, float x, float w) { cells_.push_back({l, row, x, w}); };
    int row = 0;
    float x = 0;
    for (char c : std::string("1234567890")) add(std::string(1, c), row, x++, 1);
    row = 1, x = 0;
    for (char c : std::string("qwertyuiop")) add(std::string(1, c), row, x++, 1);
    row = 2, x = 0;
    for (char c : std::string("asdfghjkl")) add(std::string(1, c), row, x++, 1);
    add("Del", row, x, 1);
    row = 3, x = 0;
    add("Shift", row, x, 1.5f);
    x += 1.5f;
    for (char c : std::string("zxcvbnm")) add(std::string(1, c), row, x++, 1);
    add("Dice", row, x, 1.5f);
    row = 4;
    add(firstRun ? "Skip" : "Cancel", row, 0, 2.5f);
    add("Space", row, 2.5f, 4.5f);
    add("OK", row, 7, 3);
    shift_ = true;
    focus_ = 0;
    frame_ = 0;
    clicked_ = -1;
    pending_ = Action::None;
    sound_.clear();
    shell_.open();
    hits_.valid = false;
}

void NamePromptScreen::autoShift() { shift_ = draft_.empty() || draft_.back() == ' '; }

UiRect NamePromptScreen::keyRect(int i) const {  // the Classic (menu-area) layout
    const Cell& c = cells_[static_cast<size_t>(i)];
    constexpr int kUnit = 30;
    const int x0 = kW / 2 - 5 * kUnit;
    return {x0 + static_cast<int>(c.x * kUnit) + 1, 86 + c.row * 18, static_cast<int>(c.w * kUnit) - 3, 16};
}

NamePromptScreen::Action NamePromptScreen::press(int i) {
    if (i < 0 || i >= static_cast<int>(cells_.size())) return Action::None;
    const std::string& k = cells_[static_cast<size_t>(i)].label;
    if (k == "OK") { sound_ = MenuSound::Confirm; return Action::Done; }
    if (k == "Skip" || k == "Cancel") { sound_ = MenuSound::Confirm; return Action::Skip; }
    if (k == "Del") { if (suggested_) { draft_.clear(); suggested_ = false; } else if (!draft_.empty()) draft_.pop_back(); error_ = false; autoShift(); sound_ = MenuSound::Move; return Action::None; }
    if (k == "Dice") { rollName(); return Action::None; }
    if (k == "Shift") { shift_ = !shift_; sound_ = MenuSound::Move; return Action::None; }
    if (suggested_) { draft_.clear(); suggested_ = false; }  // the first key replaces the suggested name
    if (draft_.size() >= profile::kMaxName) return Action::None;
    if (k == "Space") draft_ += ' ';
    else draft_ += k.size() == 1 && k[0] >= 'a' && k[0] <= 'z' && shift_ ? static_cast<char>(k[0] - 'a' + 'A') : k[0];
    autoShift();
    error_ = false;
    sound_ = MenuSound::Move;
    return Action::None;
}

void NamePromptScreen::rollName() {
    draft_ = namefilter::randomName(++seed_);
    suggested_ = true;
    shift_ = true;
    error_ = false;
    sound_ = MenuSound::Move;
}

NamePromptScreen::Action NamePromptScreen::typeKey(SDL_Keycode key, bool shift) {
    sound_.clear();
    if (key == SDLK_RETURN || key == SDLK_KP_ENTER) { pending_ = Action::Done; return Action::Done; }
    if (key == SDLK_ESCAPE) { pending_ = Action::Skip; return Action::Skip; }
    if (key == SDLK_BACKSPACE) { if (suggested_) { draft_.clear(); suggested_ = false; } else if (!draft_.empty()) draft_.pop_back(); autoShift(); return Action::None; }
    char c = 0;
    if (key >= SDLK_a && key <= SDLK_z) c = static_cast<char>((shift ? 'A' : 'a') + (key - SDLK_a));
    else if (key >= SDLK_0 && key <= SDLK_9) c = static_cast<char>('0' + (key - SDLK_0));
    else if (key == SDLK_SPACE) c = ' ';
    if (c) {
        if (suggested_) { draft_.clear(); suggested_ = false; }  // the first key replaces the suggested name
        if (draft_.size() >= profile::kMaxName) return Action::None;
        draft_ += c;
        autoShift();
        error_ = false;
    }
    return Action::None;
}

void NamePromptScreen::pointer(int x, int y, bool click) {
    const bool moved = x != lastX_ || y != lastY_;
    lastX_ = x;
    lastY_ = y;
    if (!classic_) {  // the kit window: the rectangles of the last drawn frame, in kit units
        advui::toKit(x, y, ptrX_, ptrY_);
        if (!hits_.valid) return;
        for (int i = 0; i < static_cast<int>(hits_.key.size()); ++i)
            if (hits_.key[static_cast<size_t>(i)].contains(ptrX_, ptrY_)) {
                if ((moved || click) && i != focus_) focus_ = i;
                if (click) clicked_ = i;
                return;
            }
        return;
    }
    for (int i = 0; i < static_cast<int>(cells_.size()); ++i)
        if (keyRect(i).contains(x, y)) {
            if ((moved || click) && i != focus_) focus_ = i;
            if (click) clicked_ = i;
            return;
        }
}

void NamePromptScreen::pressKey(const std::string& label) {
    for (size_t i = 0; i < cells_.size(); ++i)
        if (cells_[i].label == label) { clicked_ = static_cast<int>(i); return; }
}

// The key above / below: the nearest centre in the next row (stays put at the first / last row).
int NamePromptScreen::moveRow(int from, int dir) const {
    const Cell& c = cells_[static_cast<size_t>(from)];
    const int row = c.row + dir;
    int best = from;
    float bestD = 1e9f;
    for (int i = 0; i < static_cast<int>(cells_.size()); ++i) {
        const Cell& o = cells_[static_cast<size_t>(i)];
        if (o.row != row) continue;
        const float d = std::abs((o.x + o.w / 2) - (c.x + c.w / 2));
        if (d < bestD) { bestD = d; best = i; }
    }
    return best;
}

NamePromptScreen::Action NamePromptScreen::update(const UiInput& in) {
    ++frame_;
    const int clicked = clicked_;
    clicked_ = -1;
    sound_.clear();
    if (pending_ != Action::None) {
        const Action a = pending_;
        pending_ = Action::None;
        sound_ = MenuSound::Confirm;
        return a;
    }
    if (clicked >= 0) { focus_ = clicked; return press(clicked); }
    const int n = static_cast<int>(cells_.size());
    if (in.confirm) return press(focus_);
    if (in.cancel) {  // Back deletes, or skips when nothing is typed
        if (suggested_) { draft_.clear(); suggested_ = false; autoShift(); return Action::None; }  // Back first drops the suggested name
        if (!draft_.empty()) { draft_.pop_back(); autoShift(); return Action::None; }
        return Action::Skip;
    }
    int f = focus_;
    if (in.left) f = (f + n - 1) % n;
    if (in.right) f = (f + 1) % n;
    if (in.down) f = moveRow(f, 1);
    if (in.up) f = moveRow(f, -1);
    if (f != focus_) { focus_ = f; sound_ = MenuSound::Move; }
    return Action::None;
}

namespace {
// A key's face: a letter follows Shift.
std::string keyFace(const std::string& label, bool shift) {
    if (shift && label.size() == 1 && label[0] >= 'a' && label[0] <= 'z') return std::string(1, static_cast<char>(label[0] - 'a' + 'A'));
    return label;
}
}  // namespace

void NamePromptScreen::drawClassic(SDL_Renderer* r, const UiSkin& skin) const {
    const UiRect win{kW / 2 - 156, 18, 312, 204};
    drawWindow(r, skin, win, firstRun_ ? "Welcome!" : "Your name");
    skin.text(r, "What's your name?", kW / 2, win.y + 14, UiColor::Text, BitmapFont::Align::Center);
    const UiRect box{kW / 2 - 90, 50, 180, 20};
    plate(r, box, 0xFF0C1428u, 0xFF7078B0u);
    const std::string shown = draft_ + ((frame_ / 20) % 2 == 0 && draft_.size() < profile::kMaxName ? "_" : " ");
    skin.text(r, fitText(skin.font(), draft_.empty() && (frame_ / 20) % 2 ? std::string("_") : shown, box.w - 8), kW / 2, box.y + 6, kGold,
              BitmapFont::Align::Center);
    for (int i = 0; i < static_cast<int>(cells_.size()); ++i) {
        const UiRect k = keyRect(i);
        const bool on = i == focus_;
        plate(r, k, on ? 0xFFFFD800u : 0xFF141A30u, on ? 0xFFFFF0A0u : 0xFF485070u);
        skin.text(r, fitText(skin.font(), keyFace(cells_[static_cast<size_t>(i)].label, shift_), k.w - 2), k.x + k.w / 2, k.y + 4, on ? 0xFF201000 : UiColor::Text,
                  BitmapFont::Align::Center, false);
    }
    const std::string tip = PadPrompts::active
                                ? Prompt::label(Prompt::Confirm) + " type   " + Prompt::label(Prompt::Back) + " delete   " + Prompt::label(Prompt::Alt2) +
                                      " space   " + Prompt::label(Prompt::Menu) + " OK"
                                : std::string("Type, pick letters, or roll the dice. Shown on your saves and uploads.");
    if (error_) skin.text(r, fitText(skin.font(), namefilter::kRejectedText, win.w - 16), kW / 2, 73, 0xFFFF6A5Au, BitmapFont::Align::Center);
    else skin.text(r, fitText(skin.font(), tip, win.w - 16), kW / 2, 73, kHint, BitmapFont::Align::Center);
}

void NamePromptScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    if (classic_) {  // Options > Menu look: Classic = the Beta 4 gold frame in the menu area
        drawClassic(r, skin);
        return;
    }
    kit::loadFonts(r);
    kit::setPixelFont(&skin);
    const kit::Canvas cv = kit::begin(r);
    const kit::Look& L = kit::look();
    const float px1 = 1.0f / cv.scale;
    const std::string chip = std::to_string(draft_.size()) + "/" + std::to_string(profile::kMaxName);
    const advui::Frame fr = shell_.begin(r, cv, firstRun_ ? "Welcome! What's your name?" : "What's your name?", kit::Icon::Char, chip, 480, 280,
                                         hits_.back.contains(ptrX_, ptrY_));
    Hits h;
    h.back = fr.back;
    // the name field
    const float pad = 5;
    const kit::FRect field{fr.body.x + pad, fr.body.y + pad, fr.body.w - 2 * pad, 18};
    kit::roundFill(r, field, kit::rSmall, L.panelAlt);
    kit::roundFrame(r, field, kit::rSmall, std::max(px1, 0.8f), error_ ? L.danger : L.accent);
    const bool blink = (frame_ / 20) % 2 == 0 && draft_.size() < profile::kMaxName;
    const float fs = 8.0f;
    std::string shown = draft_;
    while (shown.size() > 1 && kit::textW(shown, fs, kit::Weight::Heavy) > field.w - 14) shown.erase(0, 1);  // keep the end in view
    const float tw = kit::textW(shown, fs, kit::Weight::Heavy);
    const float tx = field.cx() - tw / 2;
    kit::textMid(r, shown, tx, field.y, field.h, fs, suggested_ ? L.textSoft : L.textBright, kit::Align::Left, kit::Weight::Heavy);
    if (blink) kit::fill(r, {tx + tw + 1.5f, field.y + 3.5f, std::max(px1, 1.0f), field.h - 7}, L.accent);
    // the keys: big pills, 10 units across
    const float top = field.b() + 4, gap = 2.5f;
    const float keyH = std::clamp((fr.body.b() - pad - top - 4 * gap) / 5, 12.0f, 48.0f);
    const float unit = (fr.body.w - 2 * pad) / 10.0f;
    h.key.assign(cells_.size(), {});
    for (int i = 0; i < static_cast<int>(cells_.size()); ++i) {
        const Cell& c = cells_[static_cast<size_t>(i)];
        const kit::FRect k{fr.body.x + pad + c.x * unit + gap / 2, top + c.row * (keyH + gap), c.w * unit - gap, keyH};
        h.key[static_cast<size_t>(i)] = k;
        const bool special = c.label.size() > 1;
        const float size = std::clamp(keyH * (special ? 0.3f : 0.38f), 4.5f, 12.0f);
        const bool lit = c.label == "Shift" && shift_;
        const std::string face = keyFace(c.label, shift_);
        const bool hover = k.contains(ptrX_, ptrY_);
        kit::button(r, anim::id("name.key", static_cast<uint32_t>(i) + 1), k, face, c.label == "OK" || lit, {hover, hover && (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_LMASK) != 0, i == focus_, false},
                    kit::Icon::None, size);
    }
    // footer: the rejection message, else key hints
    const float small = 14.0f / 3;
    const float avail = fr.foot.w - 16;
    if (error_) {
        kit::textMid(r, kit::fit(namefilter::kRejectedText, small, avail, kit::Weight::Bold), fr.foot.x + 8, fr.foot.y, fr.foot.h, small, L.danger,
                     kit::Align::Left, kit::Weight::Bold);
    } else {
        const std::string longHint = PadPrompts::active ? Prompt::fmt("{MOVE}  choose      {OK}  type      {BACK}  delete") + "      " + Prompt::label(Prompt::Alt2) + "  space      " + Prompt::label(Prompt::Menu) + "  OK"
                                                        : std::string("Type, tap the keys, or roll the dice.  Shown on your saves and uploads.");
        const std::string shortHint = PadPrompts::active ? Prompt::fmt("{OK} type  {BACK} delete  ") + Prompt::label(Prompt::Alt2) + " space  " + Prompt::label(Prompt::Menu) + " OK" : std::string("Type, or tap the keys");
        kit::textMid(r, kit::textW(longHint, small, kit::Weight::Bold) <= avail ? longHint : kit::fit(shortHint, small, avail, kit::Weight::Bold), fr.foot.x + 8,
                     fr.foot.y, fr.foot.h, small, L.textDim, kit::Align::Left, kit::Weight::Bold);
    }
    shell_.end(r);
    h.valid = true;
    hits_ = h;
    kit::end(r);
}

}  // namespace mvr
