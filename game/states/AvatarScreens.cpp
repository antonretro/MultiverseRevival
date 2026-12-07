#include <chrono>
#include "game/profile/NameFilter.h"
#include "game/states/AvatarScreens.h"
#include "engine/platform/GamePad.h"
#include <algorithm>
#include "game/profile/Profile.h"
#include "game/states/AdventureScreens.h"
#include "engine/platform/Screen.h"
#include "engine/ui/Kit.h"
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

void AvatarPickScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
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

// --- NamePromptScreen ---

void NamePromptScreen::open(const std::string& name, bool firstRun) {
    firstRun_ = firstRun;
    error_ = false;
    suggested_ = name == profile::kDefaultName;
    seed_ = static_cast<uint32_t>(std::chrono::steady_clock::now().time_since_epoch().count());
    draft_ = name == profile::kDefaultName ? namefilter::randomName(seed_) : name;  // the suggestion is a random name
    keys_.clear();
    for (char c = 'A'; c <= 'Z'; ++c) keys_.push_back(std::string(1, c));
    for (char c = 'a'; c <= 'z'; ++c) keys_.push_back(std::string(1, c));
    for (char c = '0'; c <= '9'; ++c) keys_.push_back(std::string(1, c));
    for (const char* k : {"Space", "Del", "Dice", firstRun ? "Skip" : "Cancel", "OK"}) keys_.push_back(k);  // letters, digits and spaces only (the name filter)
    focus_ = 0;
    frame_ = 0;
    clicked_ = -1;
    pending_ = Action::None;
    sound_.clear();
}

UiRect NamePromptScreen::keyRect(int i) const {
    constexpr int kCols = 13, kKey = 22;
    const int x0 = kW / 2 - kCols * kKey / 2;
    const int letters = static_cast<int>(keys_.size()) - 5;  // the last five keys are wide
    if (i < letters) return {x0 + (i % kCols) * kKey, 86 + (i / kCols) * 18, kKey - 2, 16};
    const int k = i - letters, w = kCols * kKey / 5;
    return {x0 + k * w, 86 + ((letters + kCols - 1) / kCols) * 18 + 4, w - 4, 16};
}

NamePromptScreen::Action NamePromptScreen::press(int i) {
    if (i < 0 || i >= static_cast<int>(keys_.size())) return Action::None;
    const std::string& k = keys_[static_cast<size_t>(i)];
    if (k == "OK") { sound_ = MenuSound::Confirm; return Action::Done; }
    if (k == "Skip" || k == "Cancel") { sound_ = MenuSound::Confirm; return Action::Skip; }
    if (k == "Del") { if (suggested_) { draft_.clear(); suggested_ = false; } else if (!draft_.empty()) draft_.pop_back(); error_ = false; sound_ = MenuSound::Move; return Action::None; }
    if (k == "Dice") { rollName(); return Action::None; }
    if (suggested_) { draft_.clear(); suggested_ = false; }  // the first key replaces the suggested name
    if (draft_.size() >= profile::kMaxName) return Action::None;
    draft_ += k == "Space" ? " " : k;
    error_ = false;
    sound_ = MenuSound::Move;
    return Action::None;
}

void NamePromptScreen::rollName() {
    draft_ = namefilter::randomName(++seed_);
    suggested_ = true;
    error_ = false;
    sound_ = MenuSound::Move;
}

NamePromptScreen::Action NamePromptScreen::typeKey(SDL_Keycode key, bool shift) {
    sound_.clear();
    if (key == SDLK_RETURN || key == SDLK_KP_ENTER) { pending_ = Action::Done; return Action::Done; }
    if (key == SDLK_ESCAPE) { pending_ = Action::Skip; return Action::Skip; }
    if (key == SDLK_BACKSPACE) { if (suggested_) { draft_.clear(); suggested_ = false; } else if (!draft_.empty()) draft_.pop_back(); return Action::None; }
    char c = 0;
    if (key >= SDLK_a && key <= SDLK_z) c = static_cast<char>((shift ? 'A' : 'a') + (key - SDLK_a));
    else if (key >= SDLK_0 && key <= SDLK_9) c = static_cast<char>('0' + (key - SDLK_0));
    else if (key == SDLK_SPACE) c = ' ';
    if (c) {
        if (suggested_) { draft_.clear(); suggested_ = false; }  // the first key replaces the suggested name
        if (draft_.size() >= profile::kMaxName) return Action::None;
        draft_ += c;
        error_ = false;
    }
    return Action::None;
}

void NamePromptScreen::pointer(int x, int y, bool click) {
    const bool moved = x != lastX_ || y != lastY_;
    lastX_ = x;
    lastY_ = y;
    for (int i = 0; i < static_cast<int>(keys_.size()); ++i)
        if (keyRect(i).contains(x, y)) {
            if ((moved || click) && i != focus_) focus_ = i;
            if (click) clicked_ = i;
            return;
        }
}

void NamePromptScreen::pressKey(const std::string& label) {
    for (size_t i = 0; i < keys_.size(); ++i)
        if (keys_[i] == label) { clicked_ = static_cast<int>(i); return; }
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
    const int n = static_cast<int>(keys_.size()), letters = n - 5;
    if (in.confirm) return press(focus_);
    if (in.cancel) {  // Back deletes, or skips when nothing is typed
        if (suggested_) { draft_.clear(); suggested_ = false; return Action::None; }  // Back first drops the suggested name
        if (!draft_.empty()) { draft_.pop_back(); return Action::None; }
        return Action::Skip;
    }
    int f = focus_;
    if (in.left) f = (f + n - 1) % n;
    if (in.right) f = (f + 1) % n;
    if (in.down) f = f < letters ? std::min(f + 13, f + 13 >= letters ? n - 1 : f + 13) : f;
    if (in.up) f = f >= letters ? std::max(0, letters - 13) : (f >= 13 ? f - 13 : f);
    if (f != focus_) { focus_ = f; sound_ = MenuSound::Move; }
    return Action::None;
}

void NamePromptScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    const UiRect win{kW / 2 - 156, 18, 312, 204};
    drawWindow(r, skin, win, firstRun_ ? "Welcome!" : "Your name");
    skin.text(r, "What's your name?", kW / 2, win.y + 14, UiColor::Text, BitmapFont::Align::Center);
    const UiRect box{kW / 2 - 90, 50, 180, 20};
    plate(r, box, 0xFF0C1428u, 0xFF7078B0u);
    const std::string shown = draft_ + ((frame_ / 20) % 2 == 0 && draft_.size() < profile::kMaxName ? "_" : " ");
    skin.text(r, fitText(skin.font(), draft_.empty() && (frame_ / 20) % 2 ? std::string("_") : shown, box.w - 8), kW / 2, box.y + 6, kGold,
              BitmapFont::Align::Center);
    for (int i = 0; i < static_cast<int>(keys_.size()); ++i) {
        const UiRect k = keyRect(i);
        const bool on = i == focus_;
        plate(r, k, on ? 0xFFFFD800u : 0xFF141A30u, on ? 0xFFFFF0A0u : 0xFF485070u);
        skin.text(r, fitText(skin.font(), keys_[static_cast<size_t>(i)], k.w - 2), k.x + k.w / 2, k.y + 4, on ? 0xFF201000 : UiColor::Text,
                  BitmapFont::Align::Center, false);
    }
    const std::string tip = PadPrompts::active
                                ? Prompt::label(Prompt::Confirm) + " type   " + Prompt::label(Prompt::Back) + " delete   " + Prompt::label(Prompt::Alt2) +
                                      " space   " + Prompt::label(Prompt::Menu) + " OK"
                                : std::string("Type, pick letters, or roll the dice. Shown on your saves and uploads.");
    if (error_) skin.text(r, fitText(skin.font(), namefilter::kRejectedText, win.w - 16), kW / 2, 73, 0xFFFF6A5Au, BitmapFont::Align::Center);
    else skin.text(r, fitText(skin.font(), tip, win.w - 16), kW / 2, 73, kHint, BitmapFont::Align::Center);
}

}  // namespace mvr
