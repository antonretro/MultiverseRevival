#include "engine/audio/MusicLibrary.h"
#include "game/states/MenuScreens.h"
#include "engine/platform/Vfs.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <SDL.h>
#include <SDL_image.h>
#include "engine/platform/GamePad.h"
#include "engine/render/TextureCache.h"
#include "game/player/Character.h"
#include "game/levels/LevelLibrary.h"
#include "game/profile/Profile.h"
#include "game/ui/Hud.h"

namespace mvr {

namespace {

constexpr int kW = Hud::kScreenW, kH = Hud::kScreenH;
constexpr int kMenuW = 136;   // button width on the pause menu; placed by eye
constexpr unsigned kHeading = UiColor::TextFocus;  // section headings in lists; placed by eye
constexpr unsigned kHint = 0xFFB0B0B0;             // hint lines under menus; placed by eye

// Draws one frame of any sheet at its anchor, like UiSkin::frame does for UIElement.
void drawSprite(SDL_Renderer* r, TextureCache& tex, const SpriteSheet& sheet, int index, int x, int y) {
    if (index < 0 || index >= static_cast<int>(sheet.frames.size())) return;
    SDL_Texture* t = tex.get(sheet.image);
    if (!t) return;
    const SpriteFrame& f = sheet.frames[index];
    SDL_Rect src{f.x, f.y, f.w, f.h};
    SDL_Rect dst{x - static_cast<int>(f.ox), y - static_cast<int>(f.oy), f.w, f.h};
    SDL_RenderCopy(r, t, &src, &dst);
}

// A 16 x 16 avatar at (x, y), one rectangle per painted pixel (ours; no texture needed).
void drawAvatar(SDL_Renderer* r, const pixelart::Bitmap& b, int x, int y, int scale = 1) {
    for (int py = 0; py < b.h; ++py)
        for (int px = 0; px < b.w; ++px) {
            const pixelart::Colour c = b.get(px, py);
            if (pixelart::channel(c, 3) == 0) continue;
            SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
            SDL_SetRenderDrawColor(r, static_cast<Uint8>(pixelart::channel(c, 0)), static_cast<Uint8>(pixelart::channel(c, 1)),
                                   static_cast<Uint8>(pixelart::channel(c, 2)), 0xFF);
            SDL_Rect cell{x + px * scale, y + py * scale, scale, scale};
            SDL_RenderFillRect(r, &cell);
        }
}

SpriteSheet tryLoad(const std::string& dir, const std::string& name) {
    try {
        return loadSprite(dir, name);
    } catch (...) {
        return {};
    }
}

// Button width for a label before a font is at hand: FontPP capitals are 7 px + 1, plus padding.
int guessWidth(const std::string& label) { return static_cast<int>(label.size()) * 7 + 16; }

void fillBlack(SDL_Renderer* r) {
    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
    SDL_Rect all{0, 0, kW, kH};
    SDL_RenderFillRect(r, &all);
}

// A compact text list (no per-row boxes): label centred, focused row yellow with a '>' cursor,
// disabled rows grey. Used where a list is too long for the boxed UIButton look. Placed by eye.
void drawTextList(SDL_Renderer* r, const UiSkin& skin, const UiMenu& m) {
    for (size_t i = 0; i < m.items.size(); ++i) {
        const UiButton& b = m.items[i];
        const bool focused = static_cast<int>(i) == m.focus();
        const unsigned col = !b.enabled ? UiColor::TextDisabled : focused ? UiColor::TextFocus : UiColor::Text;
        const int ty = b.rect.y + (b.rect.h - BitmapFont::kCell) / 2;
        skin.text(r, b.label, b.rect.x + b.rect.w / 2, ty, col, BitmapFont::Align::Center);
        if (focused) {
            const int half = skin.font().textWidth(b.label) / 2;
            skin.text(r, ">", b.rect.x + b.rect.w / 2 - half - 10, ty, UiColor::TextFocus);
        }
    }
}

// A window sized around a menu's rows, with room for a hint line under them.
// Settings lists (ours, 1.0 Beta 4 fix): value rows sit on ONE continuous dark panel with the selected row softly lit, and
// button rows get plates exactly one row tall. UiMenu::draw pads every box 4 px on all sides; on lists with an 11 px pitch
// those translucent boxes overlapped and the overlaps showed as black stripes between the rows.
void drawSettingsRows(SDL_Renderer* r, const UiSkin& skin, const UiMenu& m, const std::vector<bool>& valueRow) {
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    auto fill = [&](unsigned argb, int x, int y, int w, int h) {
        SDL_SetRenderDrawColor(r, (argb >> 16) & 0xFF, (argb >> 8) & 0xFF, argb & 0xFF, argb >> 24);
        const SDL_Rect rc{x, y, w, h};
        SDL_RenderFillRect(r, &rc);
    };
    // Runs of consecutive value rows: one panel each.
    for (size_t i = 0; i < m.items.size();) {
        if (i >= valueRow.size() || !valueRow[i]) { ++i; continue; }
        size_t j = i;
        while (j + 1 < m.items.size() && j + 1 < valueRow.size() && valueRow[j + 1]) ++j;
        const UiRect& a = m.items[i].rect;
        const UiRect& z = m.items[j].rect;
        fill(UiColor::ButtonBox, a.x - 4, a.y - 3, a.w + 8, z.y + z.h + 3 - (a.y - 3));
        i = j + 1;
    }
    for (size_t i = 0; i < m.items.size(); ++i) {
        const UiButton& b = m.items[i];
        const bool focused = m.focus() == static_cast<int>(i);
        const bool value = i < valueRow.size() && valueRow[i];
        if (value) {
            if (focused) fill(0x40FFD800, b.rect.x - 2, b.rect.y, b.rect.w + 4, b.rect.h);
            continue;
        }
        // A button: a plate exactly its row tall (no overlap with the row below), label centred, '>' when focused.
        fill(UiColor::ButtonBox, b.rect.x - 2, b.rect.y - 1, b.rect.w + 4, b.rect.h + 1);
        if (focused) {
            SDL_SetRenderDrawColor(r, 0xFF, 0xD8, 0x00, 0xC0);
            const SDL_Rect rim{b.rect.x - 2, b.rect.y - 1, b.rect.w + 4, b.rect.h + 1};
            SDL_RenderDrawRect(r, &rim);
        }
        const unsigned col = !b.enabled ? UiColor::TextDisabled : focused ? UiColor::TextFocus : UiColor::Text;
        const int ty = b.rect.y + (b.rect.h - BitmapFont::kCell) / 2;
        skin.text(r, b.label, b.rect.x + b.rect.w / 2, ty, col, BitmapFont::Align::Center);
        if (focused) skin.text(r, ">", b.rect.x + 1, ty, UiColor::TextFocus);
    }
}

UiRect windowAround(const UiMenu& m, int padX, int padTop, int padBottom) {
    const UiRect b = m.bounds();
    return {b.x - padX, b.y - padTop, b.w + 2 * padX, b.h + padTop + padBottom};
}

}  // namespace

void MenuScreenBase::cue(UiMenu::Event e) {
    if (e == UiMenu::Event::Moved) sound_ = MenuSound::Move;
    else if (e == UiMenu::Event::Activated) sound_ = MenuSound::Confirm;
}

// --- ListView ---

void ListView::setFocus(int i) {
    focus_ = rows.empty() ? 0 : std::clamp(i, 0, static_cast<int>(rows.size()) - 1);
    clampView();
}

void ListView::clampView() {
    const int n = static_cast<int>(rows.size());
    if (selectable) {
        if (focus_ < first_) first_ = focus_;
        if (focus_ >= first_ + visible) first_ = focus_ - visible + 1;
    }
    first_ = std::clamp(first_, 0, std::max(0, n - visible));
}

bool ListView::update(const UiInput& in) {
    const int n = static_cast<int>(rows.size());
    if (n == 0) return false;
    const int f0 = focus_, v0 = first_;
    int step = in.up ? -1 : in.down ? 1 : in.left ? -visible : in.right ? visible : 0;
    if (step == 0) return false;
    if (selectable) {
        // Single steps wrap round; page jumps stop at the ends.
        if (step == 1 || step == -1) focus_ = (focus_ + step + n) % n;
        else focus_ = std::clamp(focus_ + step, 0, n - 1);
    } else {
        first_ += step;
    }
    clampView();
    return focus_ != f0 || first_ != v0;
}

void ListView::draw(SDL_Renderer* r, const UiSkin& skin, UiRect area, int pitch) const {
    const int n = static_cast<int>(rows.size());
    for (int i = first_; i < std::min(n, first_ + visible); ++i) {
        const int y = area.y + (i - first_) * pitch;
        const bool focused = selectable && i == focus_;
        unsigned col = i < static_cast<int>(colours.size()) && colours[i] ? colours[i] : UiColor::Text;
        if (focused) col = UiColor::TextFocus;
        if (selectable) {
            skin.text(r, rows[i], area.x + 12, y, col);
            if (focused) skin.text(r, ">", area.x + 2, y, UiColor::TextFocus);
        } else {
            skin.text(r, rows[i], area.x + (area.w - 10) / 2, y, col, BitmapFont::Align::Center);
        }
    }
    if (n > visible) skin.scrollbar(r, {area.x + area.w - 10, area.y - 2, 10, visible * pitch}, first_, visible, n);
}

// --- StageSelectScreen ---

void StageSelectScreen::open(std::vector<std::string> levels, int current) {
    list_.rows = std::move(levels);
    list_.visible = 14;
    list_.setFocus(current);
    ptrX_ = ptrY_ = -1;
    pendingWheel_ = 0;
    pendingMove_ = pendingClick_ = pendingCancel_ = false;
    sound_.clear();
}

void StageSelectScreen::pointer(int x, int y, bool click) {
    const bool moved = ptrX_ >= 0 && (x != ptrX_ || y != ptrY_);
    ptrX_ = x;
    ptrY_ = y;
    const UiRect win{40, 24, kW - 80, 196};
    if (click && !win.contains(x, y)) { pendingCancel_ = true; return; }
    if (!moved && !click) return;
    const int listX = win.x + 10, listY = win.y + 14, listW = win.w - 30, pitch = 11;
    if (x >= listX && x < listX + listW && y >= listY && y < listY + list_.visible * pitch) {
        const int row = list_.first() + (y - listY) / pitch;
        if (row >= 0 && row < static_cast<int>(list_.rows.size())) {
            if (row != list_.focus()) { list_.setFocus(row); pendingMove_ = true; }
            if (click) pendingClick_ = true;
        }
    }
}

void StageSelectScreen::wheel(int dy) {
    pendingWheel_ += dy;
}

StageSelectScreen::Action StageSelectScreen::update(const UiInput& input) {
    UiInput in = input;
    if (pendingCancel_) in.cancel = true;
    if (pendingClick_) in.confirm = true;
    if (pendingWheel_ > 0) in.up = true;
    else if (pendingWheel_ < 0) in.down = true;
    const bool moved = pendingMove_;
    pendingCancel_ = pendingClick_ = pendingMove_ = false;
    pendingWheel_ = 0;
    sound_.clear();
    if (moved) sound_ = MenuSound::Move;
    if (in.cancel) return Action::Back;
    if (in.confirm && !list_.rows.empty()) {
        sound_ = MenuSound::Confirm;
        return Action::Play;
    }
    if (list_.update(in)) sound_ = MenuSound::Move;
    return Action::None;
}

void StageSelectScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    const UiRect win{40, 24, kW - 80, 196};
    drawWindow(r, skin, win, "STAGE SELECT");
    list_.draw(r, skin, {win.x + 10, win.y + 14, win.w - 20, 0});
    const std::string pos = std::to_string(list_.focus() + 1) + " / " + std::to_string(list_.rows.size());
    skin.text(r, pos, win.x + win.w - 12, win.y + win.h - 14, kHint, BitmapFont::Align::Right);
    skin.text(r, "Left/Right: page", win.x + 12, win.y + win.h - 14, kHint);
}

// --- ConfirmDialog ---

void ConfirmDialog::open(std::string question, std::string no, std::string yes) {
    question_ = std::move(question);
    menu_ = UiMenu{};
    menu_.columns = 2;
    menu_.add(std::move(no));
    menu_.add(std::move(yes));
    const int w = std::max(guessWidth(menu_.items[0].label), guessWidth(menu_.items[1].label));
    menu_.layout(kW / 2 - w - 6, 128, w, 12, 12);
    menu_.setFocus(0);
    ptrX_ = ptrY_ = -1;
    pendingMove_ = pendingClick_ = false;
    sound_.clear();
}

void ConfirmDialog::pointer(int x, int y, bool click) {
    const bool moved = ptrX_ >= 0 && (x != ptrX_ || y != ptrY_);
    ptrX_ = x;
    ptrY_ = y;
    if (!moved && !click) return;
    const int i = menu_.hit(x, y);
    if (i < 0) return;
    if (i != menu_.focus()) { menu_.setFocus(i); pendingMove_ = true; }
    if (click) pendingClick_ = true;
}

ConfirmDialog::Action ConfirmDialog::update(const UiInput& input) {
    UiInput in = input;
    if (pendingClick_) in.confirm = true;
    const bool moved = pendingMove_;
    pendingClick_ = pendingMove_ = false;
    sound_.clear();
    if (moved) sound_ = MenuSound::Move;
    const UiMenu::Event e = menu_.update(in);
    if (e == UiMenu::Event::Cancelled) return Action::No;
    cue(e);
    if (e != UiMenu::Event::Activated) return Action::None;
    return menu_.focus() == 1 ? Action::Yes : Action::No;
}

void ConfirmDialog::draw(SDL_Renderer* r, const UiSkin& skin) const {
    skin.dim(r, kW, kH);  // UIPopup dim, confirmed colour
    const UiRect b = menu_.bounds();
    const int w = std::max(b.w + 32, skin.font().textWidth(question_) + 32);
    const UiRect win{kW / 2 - w / 2, 96, w, 56};
    skin.panel(r, win, PanelStyle::Navy);
    skin.text(r, question_, kW / 2, win.y + 12, UiColor::Text, BitmapFont::Align::Center);
    menu_.draw(r, skin);
}

// --- PauseMenu ---

PauseMenu::PauseMenu() {
    menu_.add("Continue");
    menu_.add("Restart Stage");
    menu_.add("Give up 1 life");
    menu_.add("Sound settings");
    menu_.add("Go to Title");
    menu_.layout(kW / 2 - kMenuW / 2, 64, kMenuW, 12, 8);
}

void PauseMenu::open() {
    menu_.setFocus(kContinue);
    dim_ = 0;
    ptrX_ = ptrY_ = -1;
    pendingMove_ = pendingClick_ = false;
    sound_ = MenuSound::Pause;
}

void PauseMenu::pointer(int x, int y, bool click) {
    const bool moved = ptrX_ >= 0 && (x != ptrX_ || y != ptrY_);
    ptrX_ = x;
    ptrY_ = y;
    if (!moved && !click) return;
    const int i = menu_.hit(x, y);
    if (i < 0) return;
    if (i != menu_.focus()) { menu_.setFocus(i); pendingMove_ = true; }
    if (click) pendingClick_ = true;
}

PauseMenu::Action PauseMenu::update(const UiInput& input) {
    UiInput in = input;
    if (pendingClick_) in.confirm = true;
    const bool moved = pendingMove_;
    pendingClick_ = pendingMove_ = false;
    sound_.clear();
    if (moved) sound_ = MenuSound::Move;
    if (dim_ < kDimTarget) dim_ += std::max(1, (kDimTarget - dim_) / 3);  // GameStatePause::vfunction4
    const UiMenu::Event e = menu_.update(in);
    if (e == UiMenu::Event::Cancelled) return Action::Continue;  // Esc resumes, no sound (original)
    cue(e);
    if (e != UiMenu::Event::Activated) return Action::None;
    switch (menu_.focus()) {
    case kContinue: return Action::Continue;
    case kRestart: return Action::Restart;
    case kGiveUp: return Action::GiveUp;
    case kSoundSettings: return Action::SoundSettings;
    case kGoToTitle: return Action::GoToTitle;
    default: return Action::None;
    }
}

void PauseMenu::draw(SDL_Renderer* r, const UiSkin& skin) const {
    skin.dim(r, kW, kH, static_cast<unsigned>(std::min(255, dim_ * 3)) << 24);
    const UiRect win = windowAround(menu_, 36, 18, 34);
    drawWindow(r, skin, win, "PAUSE");
    menu_.draw(r, skin);
    // Demo 2.1 hint strings under two of the items.
    const char* hint = menu_.focus() == kRestart ? "- You'll lose all progress"
                       : menu_.focus() == kGiveUp ? "- Continue from CheckPoint"
                                                  : "";
    skin.text(r, hint, kW / 2, win.y + win.h - 20, kHint, BitmapFont::Align::Center);
}

// --- ProfileScreen ---

ProfileScreen::ProfileScreen() {
    menu_.add("Name");
    menu_.add("Flag");
    menu_.add("Avatar");
    menu_.add("Icon colour");
    menu_.add("Back");
    menu_.layout(kW / 2 - 96, 44, 192, 18, 6);
}

void ProfileScreen::load(const std::string& spriteDir) { flags_ = tryLoad(spriteDir, "WorldFlag"); }

void ProfileScreen::open() {
    menu_.setFocus(kName);
    editing_ = false;
    ptrX_ = ptrY_ = -1;
    pendingDir_ = 0;
    pendingMove_ = pendingClick_ = false;
    sound_.clear();
}

void ProfileScreen::pointer(int x, int y, bool click) {
    const bool moved = ptrX_ >= 0 && (x != ptrX_ || y != ptrY_);
    ptrX_ = x;
    ptrY_ = y;
    if (!moved && !click) return;
    const int i = menu_.hit(x, y);
    if (i < 0) return;
    if (i != menu_.focus()) { menu_.setFocus(i); pendingMove_ = true; }
    if (!click) return;
    if (i == kFlag) {  // left half steps back, right half forward (like the Options value rows)
        const UiRect& rc = menu_.items[i].rect;
        pendingDir_ = x < rc.x + rc.w / 2 ? -1 : 1;
    } else {
        pendingClick_ = true;
    }
}

void ProfileScreen::wheel(int dy) {
    if (menu_.focus() == kFlag && dy != 0) pendingDir_ = dy > 0 ? 1 : -1;
}

ProfileScreen::Action ProfileScreen::typeKey(SDL_Keycode key, bool shift) {
    if (!editing_) return Action::None;
    if (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_ESCAPE) {
        editing_ = false;
        return Action::None;
    }
    const std::string before = nameDraft_;
    if (key == SDLK_BACKSPACE) {
        if (!nameDraft_.empty()) nameDraft_.pop_back();
    } else if (nameDraft_.size() < profile::kMaxName &&
               ((key >= 'a' && key <= 'z') || (key >= '0' && key <= '9') || key == ' ')) {
        char c = static_cast<char>(key);
        if (shift && c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
        nameDraft_.push_back(c);
    }
    if (nameDraft_ == before) return Action::None;
    profile::Profile p = profile::current();
    p.name = nameDraft_;
    profile::setCurrent(p);
    return Action::Changed;
}

void ProfileScreen::setAvatar(const pixelart::Bitmap& avatar) {
    profile::Profile p = profile::current();
    p.avatar = avatar;
    profile::setCurrent(p);
}

ProfileScreen::Action ProfileScreen::update(const UiInput& input) {
    UiInput in = input;
    if (pendingClick_) in.confirm = true;
    if (pendingDir_ < 0) in.left = true;
    else if (pendingDir_ > 0) in.right = true;
    const bool moved = pendingMove_;
    pendingClick_ = pendingMove_ = false;
    pendingDir_ = 0;
    sound_.clear();
    if (moved) sound_ = MenuSound::Move;
    if (editing_) {  // while typing, keys go to typeKey(); a pad cancel ends the typing
        if (in.cancel) editing_ = false;
        return Action::None;
    }
    const int item = menu_.focus();
    if (item == kFlag && (in.left || in.right)) {
        profile::Profile p = profile::current();
        const int next = profile::clampFlag(p.flag + (in.left ? -1 : 1));  // None < 0 < 1 < ... < 44
        if (next == p.flag) return Action::None;
        p.flag = next;
        profile::setCurrent(p);
        sound_ = MenuSound::Move;
        return Action::Changed;
    }
    if (item == kAvatarBg && (in.left || in.right || in.confirm)) {  // the icon's background colour (ours)
        profile::Profile p = profile::current();
        const int n = static_cast<int>(profile::kAvatarBgs.size());
        p.avatarBg = (p.avatarBg + (in.left ? -1 : 1) + n) % n;
        profile::setCurrent(p);
        sound_ = MenuSound::Move;
        return Action::Changed;
    }
    if (item == kAvatar && (in.left || in.right) && !presets_.empty()) {  // ready-made avatars (ours)
        const int n = static_cast<int>(presets_.size());
        preset_ = preset_ < 0 ? (in.left ? n - 1 : 0) : (preset_ + (in.left ? -1 : 1) + n) % n;
        profile::Profile p = profile::current();
        p.avatar = presets_[static_cast<size_t>(preset_)].second;
        profile::setCurrent(p);
        sound_ = MenuSound::Move;
        return Action::Changed;
    }
    const UiMenu::Event e = menu_.update(in);
    if (e == UiMenu::Event::Cancelled) return Action::Back;
    cue(e);
    if (e == UiMenu::Event::Activated && item == kName) return Action::EditName;  // the name screen, on-screen keyboard too
    if (e == UiMenu::Event::Activated && item == kAvatar) return Action::PaintAvatar;
    if (e == UiMenu::Event::Activated && item == kBack) return Action::Back;
    return Action::None;
}

void ProfileScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    const UiRect win = windowAround(menu_, 16, 18, 34);
    drawWindow(r, skin, win, "PROFILE");
    const profile::Profile& p = profile::current();
    std::vector<bool> valueRows(menu_.items.size(), false);
    for (int i = kName; i <= kAvatarBg; ++i) valueRows[static_cast<size_t>(i)] = true;
    drawSettingsRows(r, skin, menu_, valueRows);
    for (int i = kName; i <= kAvatarBg; ++i) {
        const UiRect& rc = menu_.items[i].rect;
        const bool focused = menu_.focus() == i;
        const unsigned col = focused ? UiColor::TextFocus : UiColor::Text;
        const int ty = rc.y + (rc.h - BitmapFont::kCell) / 2;
        skin.text(r, menu_.items[i].label, rc.x + 8, ty, col);
        const int right = rc.x + rc.w - 8;
        if (i == kName) {
            const std::string shownName = editing_ ? nameDraft_ + "_" : p.name;
            skin.text(r, shownName, right, ty, col, BitmapFont::Align::Right);
        } else if (i == kFlag) {
            if (p.flag == profile::kNoFlag) {
                skin.text(r, "None", right, ty, col, BitmapFont::Align::Right);
            } else if (p.flag < static_cast<int>(flags_.frames.size())) {
                drawSprite(r, skin.textures(), flags_, p.flag, right - 16, rc.y + (rc.h - 11) / 2);
            } else {  // the sheet is not in this data folder: show the frame number
                skin.text(r, "#" + std::to_string(p.flag + 1), right, ty, col, BitmapFont::Align::Right);
            }
        } else if (i == kAvatarBg) {
            const uint32_t c = profile::avatarBgArgb(p.avatarBg);
            if (!c) {
                skin.text(r, focused ? "< None >" : "None", right, ty, col, BitmapFont::Align::Right);
            } else {
                SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
                SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
                SDL_Rect o{right - 30, rc.y + 2, 30, rc.h - 4};
                SDL_RenderFillRect(r, &o);
                SDL_SetRenderDrawColor(r, (c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF, 255);
                SDL_Rect sw{o.x + 1, o.y + 1, o.w - 2, o.h - 2};
                SDL_RenderFillRect(r, &sw);
                if (focused) {
                    skin.text(r, "<", o.x - 10, ty, col);
                    skin.text(r, ">", right + 3, ty, col);
                }
            }
        } else {
            bool painted = false;
            for (int k = 0; k < p.avatar.w * p.avatar.h && !painted; ++k) painted = pixelart::channel(p.avatar.get(k % p.avatar.w, k / p.avatar.w), 3) != 0;
            if (const uint32_t bgc = profile::avatarBgArgb(p.avatarBg)) {
                SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
                SDL_SetRenderDrawColor(r, (bgc >> 16) & 0xFF, (bgc >> 8) & 0xFF, bgc & 0xFF, 255);
                SDL_Rect bgr{right - profile::kAvatarSide, rc.y + (rc.h - profile::kAvatarSide) / 2, profile::kAvatarSide, profile::kAvatarSide};
                SDL_RenderFillRect(r, &bgr);
            }
            drawAvatar(r, painted || fallback_.w == 0 ? p.avatar : fallback_, right - profile::kAvatarSide, rc.y + (rc.h - profile::kAvatarSide) / 2);
            if (preset_ >= 0 && preset_ < static_cast<int>(presets_.size()) && menu_.focus() == kAvatar)
                skin.text(r, presets_[static_cast<size_t>(preset_)].first, right - profile::kAvatarSide - 6, rc.y + (rc.h - 8) / 2, 0xFFB0B0B0,
                          BitmapFont::Align::Right);
        }
    }
    const char* hint = editing_ ? "Type a name. Enter or Esc to finish"
                       : menu_.focus() == kName ? "Enter to type a name (16 letters or digits at most)"
                       : menu_.focus() == kFlag ? "Left / right: country flag; the first step is none"
                       : menu_.focus() == kAvatar ? "Enter: paint your own   Left / Right: ready-made"
                                                  : "Back to Options";
    skin.text(r, hint, kW / 2, win.y + win.h - 22, kHint, BitmapFont::Align::Center);
}

// --- ControlsScreen ---

ControlsScreen::ControlsScreen() {
    for (int a = 0; a < GameConfig::kActionCount; ++a) menu_.add(GameConfig::actionName(a));
    menu_.add("Reset to defaults");
    menu_.add("Back");
    menu_.layout(kW / 2 - 96, 40, 192, 12, 4);
}

void ControlsScreen::open() {
    menu_.setFocus(0);
    waiting_ = false;
    ptrX_ = ptrY_ = -1;
    pendingMove_ = pendingClick_ = pendingTab_ = false;
    sound_.clear();
}

void ControlsScreen::pointer(int x, int y, bool click) {
    if (waiting_) return;
    const bool moved = ptrX_ >= 0 && (x != ptrX_ || y != ptrY_);
    ptrX_ = x;
    ptrY_ = y;
    if (click && y >= 14 && y < 38 && x >= kW / 2 - 96 && x <= kW / 2 + 96) {
        pendingTab_ = true;
        return;
    }
    if (!moved && !click) return;
    const int i = menu_.hit(x, y);
    if (i < 0) return;
    if (i != menu_.focus()) { menu_.setFocus(i); pendingMove_ = true; }
    if (click) pendingClick_ = true;
}

ControlsScreen::Action ControlsScreen::capture(int keycode) {
    sound_.clear();
    if (!waiting_) return Action::None;
    if (keycode == SDLK_ESCAPE) { waiting_ = false; return Action::None; }
    if (padTab_) return Action::None;  // still waiting for a pad button
    waiting_ = false;
    config.bind(menu_.focus(), keycode);
    sound_ = MenuSound::Confirm;
    return Action::Changed;
}

ControlsScreen::Action ControlsScreen::capturePad(int button) {
    sound_.clear();
    if (!waiting_) return Action::None;
    if (button == PadButton::Back) { waiting_ = false; return Action::None; }
    if (!padTab_) return Action::None;  // still waiting for a key
    waiting_ = false;
    config.bindPad(menu_.focus(), button);
    sound_ = MenuSound::Confirm;
    return Action::Changed;
}

ControlsScreen::Action ControlsScreen::update(const UiInput& input) {
    UiInput in = input;
    if (pendingClick_) in.confirm = true;
    if (pendingTab_) in.right = true;
    const bool moved = pendingMove_;
    pendingClick_ = pendingMove_ = pendingTab_ = false;
    sound_.clear();
    if (moved) sound_ = MenuSound::Move;
    if (waiting_) return Action::None;
    if (in.left || in.right) {  // switch tab
        padTab_ = !padTab_;
        sound_ = MenuSound::Move;
        return Action::None;
    }
    const UiMenu::Event e = menu_.update(in);
    if (e == UiMenu::Event::Cancelled) return Action::Back;
    cue(e);
    if (e != UiMenu::Event::Activated) return Action::None;
    const int item = menu_.focus();
    if (item < GameConfig::kActionCount) {
        waiting_ = true;
        return Action::None;
    }
    if (item == GameConfig::kActionCount) {
        if (padTab_) config.pad = GameConfig::defaultPad();
        else config.keys = GameConfig::defaultKeys();
        return Action::Changed;
    }
    return Action::Back;
}

std::string ControlsScreen::valueText(int a) const {
    if (!padTab_) return SDL_GetKeyName(config.keys[a]);
    std::string out;
    for (int b : config.pad[a]) {
        if (b < 0) continue;
        if (!out.empty()) out += " / ";
        out += padButtonLabel(b, PadPrompts::style);
    }
    if (a <= GameConfig::kDown && config.padAxis) out += out.empty() ? "Stick" : " + Stick";
    return out.empty() ? "-" : out;
}

void ControlsScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    const UiRect win = windowAround(menu_, 28, 18, 30);
    drawWindow(r, skin, win, padTab_ ? "CONTROLS  < GAMEPAD >" : "CONTROLS  < KEYBOARD >");
    UiMenu shown = menu_;
    for (int a = 0; a < GameConfig::kActionCount; ++a) shown.items[a].label.clear();
    shown.draw(r, skin);
    for (int a = 0; a < GameConfig::kActionCount; ++a) {
        const UiRect& rc = menu_.items[a].rect;
        const bool focused = menu_.focus() == a;
        const unsigned col = focused ? UiColor::TextFocus : UiColor::Text;
        const int ty = rc.y + (rc.h - BitmapFont::kCell) / 2;
        skin.text(r, menu_.items[a].label, rc.x + 8, ty, col);
        const std::string key = focused && waiting_ ? (padTab_ ? "press a button..." : "press a key...") : valueText(a);
        skin.text(r, key, rc.x + rc.w - 8, ty, col, BitmapFont::Align::Right);
    }
    std::string hint;
    if (waiting_) hint = padTab_ ? std::string(padButtonLabel(PadButton::Back, PadPrompts::style)) + " cancels" : "Esc cancels";
    else if (PadPrompts::active) hint = std::string(padButtonLabel(PadButton::A, PadPrompts::style)) + ": change   Left/Right: tab";
    else hint = padTab_ ? "Confirm, then press a pad button" : "Confirm, then press a key";
    skin.text(r, hint, kW / 2, win.y + win.h - 20, kHint, BitmapFont::Align::Center);
}

// --- CreditsScreen ---

CreditsScreen::CreditsScreen() {
    // Demo 2.1 credit strings. The names and headings are verbatim; which names sit under which
    // heading follows their order in the string pool (inferred).
    struct Line { const char* text; bool heading; };
    static const Line lines[] = {
        {"Mario Multiverse", true},
        {"* Project Name *", false},
        {"Super fanmade Mario Bros.", false},
        {"* Code Name *", false},
        {"MarioV3 - since 2016.06.17", false},
        {"", false},
        {"Development", true},
        {"Engine & Game", false},
        {"neoarc", false},
        {"Presented by neoarc", false},
        {"", false},
        {"Supporters", true},
        {"Mad Nyle", false},
        {"hyron", false},
        {"Johanna", false},
        {"GlitchyPSI", false},
        {"ProneSlone", false},
        {"Idiwit", false},
        {"BatteryShark", false},
        {"Toonn", false},
        {"Cloudz :3", false},
        {"Abacta", false},
        {"Hooked", false},
        {"DeepInside", false},
        {"", false},
        {"DEMO2 Testers", true},
        {"SharkyTheGamingShark aka. JDFRG", false},
        {"Paperou", false},
        {"Pikachu Gamer", false},
        {"OrangeBucketGamer_", false},
        {"C_cat", false},
        {"Arkium", false},
        {"Gaco=MarioStormZ=Cake=Toadlie=Ali", false},
        {"Someone who made 5.22/7.8 patcher", false},
        {"", false},
        {"Every current and past beta tester", false},
        {"has contributed to the game in some way,", false},
        {"big or small.", false},
        {"", false},
        {"Inspired By", true},
        {"Super Mario Bros. 1,2,3", false},
        {"Super Mario World", false},
        {"Super Mario Maker 1,2", false},
        {"", false},
        {"Original Game By", true},
        {"Nintendo", false},
        {"", false},
        {"Multiverse Revival", true},
        {"Mario Multiverse by neoarc.", false},
        {"Not affiliated with or endorsed by Nintendo.", false},
        {"", false},
        {"Costumes", true},
        {"Hotel Mario (Philips / Fantasy Factory, 1994)", false},
        {"A celebration of Mario", false},
    };
    for (const Line& l : lines) {
        list_.rows.push_back(l.text);
        list_.colours.push_back(l.heading ? kHeading : 0u);
    }
    // Music library credits (ours): each Music/<Game>/credits.json (hack authors, song porters).
    const auto music = musiclib::creditsScreenLines();
    if (!music.empty()) { list_.rows.push_back(""); list_.colours.push_back(0u); }
    for (const auto& [text, heading] : music) {
        list_.rows.push_back(text);
        list_.colours.push_back(heading ? kHeading : 0u);
    }
    list_.selectable = false;
    list_.visible = 15;
}

void CreditsScreen::open() {
    list_.setFocus(0);
    while (list_.update({true}))  // back to the top
        ;
    ptrX_ = ptrY_ = -1;
    pendingWheel_ = 0;
    pendingMove_ = pendingClick_ = pendingCancel_ = false;
    sound_.clear();
}

void CreditsScreen::pointer(int, int, bool click) {
    if (click) pendingClick_ = true;
}

void CreditsScreen::wheel(int dy) {
    pendingWheel_ += dy;
}

CreditsScreen::Action CreditsScreen::update(const UiInput& input) {
    UiInput in = input;
    if (pendingClick_ || pendingCancel_) in.confirm = true;
    if (pendingWheel_ > 0) in.up = true;
    else if (pendingWheel_ < 0) in.down = true;
    pendingClick_ = pendingCancel_ = pendingMove_ = false;
    pendingWheel_ = 0;
    sound_.clear();
    if (in.cancel || in.confirm) return Action::Back;
    list_.update(in);
    return Action::None;
}

void CreditsScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    const UiRect win{48, 20, kW - 96, 200};
    drawWindow(r, skin, win, "CREDITS");
    list_.draw(r, skin, {win.x + 10, win.y + 14, win.w - 20, 0});
}

// --- StageIntroCard ---

void StageIntroCard::load(const std::string& spriteDir, const std::string& character) {
    character_ = tryLoad(spriteDir, character);
}

std::vector<std::string> StageIntroCard::layoutName(const std::string& name) {
    std::string t = cleanForFont(name);
    if (t.empty()) t = "Untitled level";
    // A generated label ("World 8-13", "Level 0534") is shown the way the original shows it: in capitals.
    for (const char* prefix : {"World ", "Level "}) {
        const size_t n = std::char_traits<char>::length(prefix);
        if (t.compare(0, n, prefix) == 0 && t.size() > n && looksNumeric(t.substr(n))) {
            for (char& c : t) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            break;
        }
    }
    // Greedy word wrap; a word longer than a line is split.
    std::vector<std::string> lines;
    std::string cur;
    size_t pos = 0;
    while (pos < t.size()) {
        size_t end = t.find(' ', pos);
        if (end == std::string::npos) end = t.size();
        std::string word = t.substr(pos, end - pos);
        pos = end + 1;
        while (word.size() > static_cast<size_t>(kMaxChars)) {  // split a very long word
            if (!cur.empty()) { lines.push_back(cur); cur.clear(); }
            lines.push_back(word.substr(0, kMaxChars));
            word.erase(0, kMaxChars);
        }
        if (word.empty()) continue;
        if (!cur.empty() && cur.size() + 1 + word.size() > static_cast<size_t>(kMaxChars)) { lines.push_back(cur); cur.clear(); }
        cur += (cur.empty() ? "" : " ") + word;
    }
    if (!cur.empty()) lines.push_back(cur);
    if (lines.size() > static_cast<size_t>(kMaxLines)) {  // too long even wrapped: end the last line with "..."
        lines.resize(kMaxLines);
        std::string& last = lines.back();
        if (last.size() > static_cast<size_t>(kMaxChars - 3)) last.resize(kMaxChars - 3);
        while (!last.empty() && last.back() == ' ') last.pop_back();
        last += "...";
    }
    return lines;
}

void StageIntroCard::open(std::string worldName, int lives) {
    lines_ = layoutName(worldName);
    world_ = std::move(worldName);
    lives_ = lives;
    frame_ = 0;
    sound_.clear();
}

StageIntroCard::Action StageIntroCard::update(const UiInput&) {
    if (frame_ < kHoldFrames) ++frame_;
    return frame_ >= kHoldFrames ? Action::Done : Action::None;
}

void StageIntroCard::draw(SDL_Renderer* r, const UiSkin& skin) const {
    fillBlack(r);
    TextureCache& tex = skin.textures();
    // The name block is centred on the original's WORLD line (y = 80) and each line by its own measured width, so a short name, a
    // wrapped long one and a label all sit in the middle; it never reaches the lives row (y = 111).
    const int n = static_cast<int>(lines_.size());
    const int lineStep = BitmapFont::kCell + 3;
    const int top = std::min(kWorldY + BitmapFont::kCell / 2 - (n * lineStep - 3) / 2, kLivesY - 6 - (n * lineStep - 3));
    for (int i = 0; i < n; ++i) {
        const int w = fixed_.textWidth(lines_[static_cast<size_t>(i)]);
        fixed_.draw(r, tex, lines_[static_cast<size_t>(i)], kW / 2 - w / 2, top + i * lineStep, 0xFFFFFFFF, BitmapFont::Align::Left);
    }
    drawSprite(r, tex, character_, 0, kW / 2 - 28, kLivesY + 8);  // feet on the text baseline
    fixed_.draw(r, tex, "*", kW / 2 - 8, kLivesY);
    fixed_.draw(r, tex, std::to_string(lives_), kW / 2 + 15, kLivesY);
}

// --- ResultBanner ---

void ResultBanner::open(Kind k) {
    kind_ = k;
    frame_ = 0;
    done_ = false;
    sound_.clear();
}

ResultBanner::Action ResultBanner::update(const UiInput& in) {
    if (done_) return Action::Done;
    // GameStateTimeUp / GameStateGameOver::vfunction4: a jump or confirm press skips to the end.
    if (in.confirm) frame_ = holdFrames();
    else ++frame_;
    if (frame_ >= holdFrames()) done_ = true;
    return done_ ? Action::Done : Action::None;
}

void ResultBanner::draw(SDL_Renderer* r, const UiSkin& skin, const Hud& hud) const {
    fillBlack(r);
    // Hud::drawBanner centres on cy; the banners are 12 px tall, so cy = bottom - 6.
    hud.drawBanner(r, skin.textures(), kind_ == Kind::GameOver ? Hud::Banner::GameOver : Hud::Banner::TimeUp,
                   kW / 2, kBottomY - 6);
}

}  // namespace mvr
