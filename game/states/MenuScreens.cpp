#include "engine/audio/MusicLibrary.h"
#include "game/states/MenuScreens.h"
#include "engine/assets/AbilityFlag.h"
#include "game/abilities/AbilityCards.h"
#include "game/abilities/CardInsert.h"
#include "game/ui/ClearConditionUi.h"
#include "engine/platform/Vfs.h"
#include "engine/platform/Screen.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <SDL.h>
#include <SDL_image.h>
#include "engine/platform/GamePad.h"
#include "engine/render/TextureCache.h"
#include "game/player/Character.h"
#include "engine/ui/TextShape.h"
#include "game/levels/LevelLibrary.h"
#include "game/levels/LevelThumbnails.h"
#include "engine/assets/Level.h"
#include "game/profile/Profile.h"
#include "game/ui/Hud.h"

namespace mvr {

namespace {

constexpr int kW = Hud::kScreenW, kH = Hud::kScreenH;
constexpr int kMenuW = 136;   // button width on the pause menu; placed by eye
constexpr unsigned kHeading = UiColor::TextFocus;  // section headings in lists; placed by eye
constexpr unsigned kHint = UiColor::TextSecondary;             // hint lines under menus; placed by eye

// Draws one frame of any sheet at its anchor, like UiSkin::frame does for UIElement.
void drawSprite(SDL_Renderer* r, TextureCache& tex, const SpriteSheet& sheet, int index, int x, int y, bool hd = false, int scale = 1) {
    if (index < 0 || index >= static_cast<int>(sheet.frames.size())) return;
    SDL_Texture* t = tex.get(sheet.image);
    if (!t) return;
    const SpriteFrame& f = sheet.frames[index];
    SDL_Rect src{f.x, f.y, f.w, f.h};
    SDL_Rect dst{x - static_cast<int>(f.ox) * scale, y - static_cast<int>(f.oy) * scale, f.w * scale, f.h * scale};
    drawUiPicture(r, t, &src, &dst, hd);  // hd: the @2x partner, smooth (hd-ui-art); otherwise the 1x picture, crisp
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

namespace {
// "12. SMB/1-2" -> {"12", "SMB/1-2"}; a label without a leading number is all text.
std::pair<std::string, std::string> splitNumber(const std::string& s) {
    size_t i = 0;
    while (i < s.size() && std::isdigit(static_cast<unsigned char>(s[i]))) ++i;
    if (i > 0 && i + 2 <= s.size() && s[i] == '.' && s[i + 1] == ' ') return {s.substr(0, i), s.substr(i + 2)};
    return {"", s};
}

// A style's icon: a plate in the style's own accent colour (the designer-picked seed, kit::styleSeed) with its short code.
// Styles with no seed get the neutral plate. Ours (kit only; the games' logos are not ours to ship).
void stylePlate(SDL_Renderer* r, kit::FRect rc, const std::string& style) {
    const kit::Look& L = kit::look();
    const uint32_t seed = style.empty() ? 0 : kit::styleSeed(style);
    const uint32_t rgb = seed ? kit::clampAccent(seed) : 0;
    kit::roundFill(r, rc, 2.0f, seed ? kit::argb(rgb) : L.panelAlt);
    kit::roundFrame(r, rc, 2.0f, 0.5f, seed ? kit::withAlpha(kit::argb(0x000000), 0.4f) : L.rim);
    const std::string code = kit::fit(style.empty() ? std::string("?") : style, pane::kSmall, rc.w - 4, kit::Weight::Bold);
    kit::textMid(r, code, rc.cx(), rc.y, rc.h, pane::kSmall, seed ? kit::argb(kit::textOn(rgb)) : L.textDim, kit::Align::Center, kit::Weight::Bold);
}

std::string stemOf(const std::string& path) {
    const size_t s = path.find_last_of("/\\");
    std::string n = s == std::string::npos ? path : path.substr(s + 1);
    if (const size_t d = n.rfind('.'); d != std::string::npos) n.resize(d);
    return n;
}
}  // namespace

void StageSelectScreen::open(std::vector<std::string> levels, int current) {
    list_.rows = std::move(levels);
    visible_ = 14;
    list_.visible = visible_;
    list_.setFocus(current);
    const int n = static_cast<int>(list_.rows.size());
    top_ = static_cast<float>(std::clamp(list_.focus() - visible_ / 2, 0, std::max(0, n - visible_)));
    sv_.s = anim::kGentle;
    sv_.snap(top_);
    rim_.hide();
    chrome_.open();
    hits_.valid = false;
    paths_.clear();
    thumbs_ = nullptr;
    meta_.assign(static_cast<size_t>(n), Meta{});
    lastFocus_ = -1;
    ptrX_ = ptrY_ = -1;
    pendingWheel_ = 0;
    pendingMove_ = pendingClick_ = pendingCancel_ = dragBar_ = false;
    sound_.clear();
}

void StageSelectScreen::setSource(std::vector<std::string> paths, LevelThumbnails* thumbs) {
    paths_ = std::move(paths);
    if (paths_.size() != list_.rows.size()) paths_.clear();
    thumbs_ = thumbs;
    meta_.assign(list_.rows.size(), Meta{});
}

// Style / theme / creator / size of level i from its file; `detail` also reads the time limit (the focused level only).
void StageSelectScreen::loadMeta(int i, bool detail) const {
    if (i < 0 || i >= static_cast<int>(paths_.size())) return;
    Meta& m = meta_[static_cast<size_t>(i)];
    if (m.detailed || (m.loaded && !detail)) return;
    if (m.info.path.empty()) m.info = levelInfoFor(paths_[static_cast<size_t>(i)], LevelSource::Game, "");
    if (detail) {
        try {
            const Level lv = loadLevel(m.info.path);
            m.info.title = lv.title;
            m.info.creator = lv.creator;
            m.info.style = lv.gameTheme.empty() ? "SMB" : lv.gameTheme;
            m.info.theme = lv.theme;
            m.info.pagesW = lv.widthTiles / Level::kPageTiles;
            m.info.pagesH = lv.heightTiles / Level::kPageTiles;
            m.timeLimit = stageTimeLimit(lv.raw);
            m.info.broken = false;
        } catch (const std::exception&) {
            m.info.broken = true;
        }
        m.info.metaLoaded = true;
        m.loaded = m.detailed = true;
        return;
    }
    mvr::loadMeta(m.info);
    m.loaded = true;
}

void StageSelectScreen::keepVisible() const {
    const int n = static_cast<int>(list_.rows.size()), f = list_.focus();
    if (f < top_) top_ = static_cast<float>(f);
    else if (f > top_ + visible_ - 1) top_ = static_cast<float>(f - visible_ + 1);
    top_ = std::clamp(top_, 0.0f, static_cast<float>(std::max(0, n - visible_)));
}

void StageSelectScreen::pointer(int x, int y, bool click) {
    const bool moved = ptrX_ >= 0 && (x != ptrX_ || y != ptrY_);
    ptrX_ = x;
    ptrY_ = y;
    pane::toKit(x, y, px_, py_);
    if (!hits_.valid) return;
    const int n = static_cast<int>(list_.rows.size());
    auto barTo = [&](float py) {
        const float frac = std::clamp((py - hits_.track.y) / std::max(1.0f, hits_.track.h), 0.0f, 1.0f);
        top_ = frac * static_cast<float>(std::max(0, n - visible_));
        sv_.snap(top_);
    };
    if (dragBar_) {
        if (!pane::mouseHeld() && !click) dragBar_ = false;
        else { barTo(py_); return; }
    }
    if (click && !hits_.win.contains(px_, py_)) { pendingCancel_ = true; return; }
    if (click && n > visible_ && hits_.track.inset(-6, 0).contains(px_, py_)) { dragBar_ = true; barTo(py_); return; }
    if (click && hits_.back.contains(px_, py_)) { pendingCancel_ = true; return; }
    if (click && hits_.play.contains(px_, py_)) { pendingClick_ = true; return; }
    if (!moved && !click) return;
    if (hits_.list.contains(px_, py_)) {
        const int row = static_cast<int>(std::floor((py_ - hits_.list.y) / hits_.rowH + sv_.value));
        if (row >= 0 && row < n) {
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
    const int n = static_cast<int>(list_.rows.size());
    if (pendingWheel_ != 0)  // the wheel scrolls the view (three rows a notch); the focus stays where it is
        top_ = std::clamp(top_ - 3.0f * static_cast<float>(pendingWheel_), 0.0f, static_cast<float>(std::max(0, n - visible_)));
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
    list_.visible = std::max(1, visible_);
    if (list_.update(in)) {
        sound_ = MenuSound::Move;
        keepVisible();
    }
    return Action::None;
}

void StageSelectScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    const kit::Canvas cv = chrome_.start(r, skin);
    const kit::Look& L = kit::look();
    const bool pixel = cv.pixel;
    const float headH = pixel ? 20.0f : 64.0f / 3, bh = pane::buttonH(), footH = bh + 12;
    const float rowH = pixel ? 17.0f : 16.0f;
    if (thumbs_) thumbs_->beginFrame();
    const int n = static_cast<int>(list_.rows.size());
    const bool split = cv.w >= 260;  // phone-upright widths get the list alone (the Play button moves to the footer)
    chrome_.setBack(true);  // the shared Back, top-left (design pass)
    const pane::Frame f = chrome_.shell(r, pixel ? cv.w - 8 : 400.0f, pixel ? cv.h - 8 : 224.0f, headH, footH);
    chrome_.title(r, f, kit::Icon::Play, "Stage select", n ? std::to_string(list_.focus() + 1) + " / " + std::to_string(n) : std::string());

    const float listW = split ? std::floor(f.body.w * 0.6f) : f.body.w;
    const kit::FRect listArea{f.body.x, f.body.y, listW, f.body.h};
    kit::FRect list = listArea.inset(6, 4);
    list.w -= 8;  // the scroll bar's lane
    visible_ = std::max(1, static_cast<int>(std::floor(list.h / rowH)));
    list.y += (list.h - visible_ * rowH) / 2;
    list.h = visible_ * rowH;
    keepVisible();
    sv_.s = anim::kGentle;
    if (!dragBar_) sv_.set(top_);
    sv_.step(anim::lastDt());
    const float shown = sv_.value;
    const bool src = !paths_.empty();
    const float now = anim::now();
    const int foc = n ? list_.focus() : -1;
    if (foc != lastFocus_) { lastFocus_ = foc; focusAt_ = now; }

    Hits h;
    h.win = f.win;
    h.list = list;
    h.rowH = rowH;
    h.track = {list.r() + 3, list.y, pixel ? 4.0f : 3.0f, list.h};
    const bool listHover = hits_.valid && hits_.list.contains(px_, py_);
    if (n == 0) {
        kit::icon(r, kit::Icon::Search, listArea.cx(), f.body.cy() - 8, 24, L.textDim);
        kit::textMid(r, "No stages found", listArea.cx(), f.body.cy() + 4, 12, pane::kBody, L.textDim, kit::Align::Center);
    } else {
        const SDL_Rect clip{static_cast<int>(std::floor(list.x - 2)), static_cast<int>(std::floor(list.y - 2)), static_cast<int>(std::ceil(list.w + 4)),
                            static_cast<int>(std::ceil(list.h + 4))};
        SDL_RenderSetClipRect(r, &clip);
        const float numW = pixel ? 24.0f : 18.0f, plateW = pixel ? 38.0f : 30.0f, plateH = pixel ? 12.0f : 10.0f;
        int budget = 3;  // rows read from disk this frame
        const int i0 = std::max(0, static_cast<int>(std::floor(shown))), i1 = std::min(n, static_cast<int>(std::ceil(shown)) + visible_ + 1);
        for (int i = i0; i < i1; ++i) {
            if (src && !meta_[static_cast<size_t>(i)].loaded && budget > 0) { loadMeta(i, false); --budget; }
            const kit::FRect rc{list.x, list.y + (static_cast<float>(i) - shown) * rowH, list.w, rowH};
            const bool fo = i == list_.focus();
            const bool hov = listHover && rc.contains(px_, py_);
            kit::propRow(r, anim::id("ss.row", static_cast<uint32_t>(i) + 1), rc.inset(0, 0.4f), {hov, false, false, false});
            const auto [num, name] = splitNumber(list_.rows[static_cast<size_t>(i)]);
            float tx = rc.x + 4;
            if (!num.empty()) {
                kit::textMid(r, num, tx + numW, rc.y, rc.h, pane::kSmall, fo ? L.accent : L.textDim, kit::Align::Right, kit::Weight::Bold);
                tx += numW + 5;
            }
            if (src) {
                const Meta& m = meta_[static_cast<size_t>(i)];
                if (m.loaded && !m.info.broken) stylePlate(r, {tx, rc.cy() - plateH / 2, plateW, plateH}, m.info.style);
                else if (m.loaded) kit::badge(r, {tx, rc.cy() - plateH / 2, plateW, plateH}, "BAD", L.danger, kit::argb(0xFFFFFF));
                else kit::roundFill(r, {tx, rc.cy() - plateH / 2, plateW, plateH}, 2.0f, kit::withAlpha(L.panelAlt, 0.6f));
                tx += plateW + 5;
            }
            const float maxW = rc.r() - tx - (fo ? 14.0f : 4.0f);
            kit::textMid(r, kit::fit(name, pane::kBody, maxW), tx, rc.y, rc.h, pane::kBody, fo ? L.textBright : L.text, kit::Align::Left,
                         fo ? kit::Weight::Bold : kit::Weight::Regular);
            if (fo) kit::icon(r, kit::Icon::Play, rc.r() - 7, rc.cy(), 7, L.accent, true);
        }
        pane::edgeFades(r, list.inset(-1, 0), 7, shown > 0.05f, shown < static_cast<float>(n - visible_) - 0.05f);
        const float fi = static_cast<float>(list_.focus()) - shown;
        if (fi > -0.5f && fi < static_cast<float>(visible_) - 0.5f) {
            rim_.to(kit::FRect{list.x, list.y + fi * rowH, list.w, rowH}.inset(0.3f), !rim_.shown() || !sv_.resting() || dragBar_);
            rim_.draw(r, kit::rCard, pixel);
        } else {
            rim_.hide();
        }
        SDL_RenderSetClipRect(r, nullptr);
        pane::scrollbar(r, h.track, shown, static_cast<float>(visible_), static_cast<float>(n), dragBar_ || (hits_.valid && hits_.track.inset(-6, 0).contains(px_, py_)));
    }

    // the detail pane (right 40%): picture, title, info, Play
    const pane::Btn playB{"Play", kit::Icon::Play, true};
    if (split) {
        const kit::FRect side{f.body.x + listW, f.body.y, f.body.w - listW, f.body.h};
        kit::fill(r, side, L.panel);
        kit::fill(r, {side.x, side.y, f.px, side.h}, L.border);
        h.detail = side;
        if (n > 0) {
            if (src && now - focusAt_ > 0.1f) loadMeta(foc, true);
            else if (src && !meta_[static_cast<size_t>(foc)].loaded) loadMeta(foc, false);
            const Meta* m = src ? &meta_[static_cast<size_t>(foc)] : nullptr;
            const kit::FRect in = side.inset(8, 7);
            const float playH = bh, lh = kit::lineH(pane::kBody) + 1.5f;
            const bool full = m && m->detailed;
            const int infoRows = src ? 4 : 0;
            const float titleH = kit::lineH(8.0f) + (src ? kit::lineH(pane::kSmall) + 3 : 2);
            const float infoH = infoRows * lh;
            // the picture: as large as the room allows, in the level's 416 x 240 shape
            const float roomH = in.h - playH - 6 - titleH - infoH - 6;
            const float aspect = 416.0f / 240.0f;
            const float tw = std::min(in.w, std::max(40.0f, roomH) * aspect), th = tw / aspect;
            const kit::FRect pic{in.x + (in.w - tw) / 2, in.y, tw, th};
            if (th >= 30 && src) {
                kit::roundFill(r, pic.inset(-1), 2.0f, kit::argb(0x000000));
                SDL_Texture* tex = m && !m->info.path.empty() && thumbs_ ? thumbs_->get(m->info) : nullptr;
                const bool failed = m && (m->info.broken || (thumbs_ && thumbs_->failed(m->info)));
                const float a = anim::fade(anim::id("ss.pic", static_cast<uint32_t>(foc) + 1), tex ? 1.0f : 0.0f, 0.18f);
                if (tex) {
                    SDL_SetTextureScaleMode(tex, SDL_ScaleModeLinear);
                    SDL_SetTextureAlphaMod(tex, static_cast<Uint8>(255 * std::clamp(a, 0.0f, 1.0f)));
                    const SDL_FRect d{pic.x, pic.y, pic.w, pic.h};
                    SDL_RenderCopyF(r, tex, nullptr, &d);
                    SDL_SetTextureAlphaMod(tex, 255);
                } else {
                    kit::textMid(r, failed ? "No picture" : "Making picture...", pic.cx(), pic.y, pic.h, pane::kSmall, L.textDim, kit::Align::Center, kit::Weight::Bold);
                }
                kit::roundFrame(r, pic.inset(-1), 2.0f, 0.5f, L.rim);
            }
            float y = in.y + (th >= 30 && src ? th + 6 : 0);
            const std::string name = src && m && !m->info.path.empty() ? displayNameFor(stemOf(m->info.path), full ? m->info.title : std::string()) : splitNumber(list_.rows[static_cast<size_t>(foc)]).second;
            kit::text(r, kit::fit(name, 8.0f, in.w, kit::Weight::Heavy), in.x, y, 8.0f, L.text, kit::Align::Left, kit::Weight::Heavy);
            y += kit::lineH(8.0f) + 1;
            if (src) {
                const std::string by = m && m->info.metaLoaded && !m->info.creator.empty() ? "by " + m->info.creator : std::string(full ? "" : "Reading the level...");
                kit::text(r, kit::fit(by, pane::kSmall, in.w), in.x, y, pane::kSmall, L.textDim, kit::Align::Left, kit::Weight::Bold);
                y += kit::lineH(pane::kSmall) + 3;
                const std::string rowsK[4] = {"Style", "Theme", "Size", "Time limit"};
                std::string rowsV[4];
                if (m && m->info.metaLoaded && !m->info.broken) {
                    rowsV[0] = m->info.style;
                    rowsV[1] = m->info.theme.empty() ? "Default" : m->info.theme;
                    rowsV[2] = m->info.pagesW ? std::to_string(m->info.pagesW) + (pixel ? "x" : " x ") + std::to_string(m->info.pagesH) + (m->info.pagesW * m->info.pagesH == 1 ? " page" : " pages") : "-";
                    rowsV[3] = !full ? "-" : m->timeLimit > 0 ? std::to_string(m->timeLimit) + " s" : "No limit";
                } else if (m && m->info.broken) {
                    rowsV[0] = "This level could not be read";
                }
                const float keyW = pixel ? 66.0f : 40.0f;
                for (int k = 0; k < 4; ++k) {
                    if (rowsV[k].empty()) continue;
                    const float ry = y + k * lh;
                    kit::textMid(r, rowsK[k], in.x, ry, lh, pane::kSmall, L.textDim, kit::Align::Left, kit::Weight::Bold);
                    if (k == 0 && !m->info.broken) {
                        stylePlate(r, {in.x + keyW, ry + (lh - 10) / 2, pixel ? 44.0f : 30.0f, pixel ? 12.0f : 10.0f}, rowsV[0]);
                    } else {
                        kit::textMid(r, kit::fit(rowsV[k], pane::kBody, in.w - keyW), in.x + keyW, ry, lh, pane::kBody, k == 0 ? L.danger : L.text);
                    }
                }
            }
            h.play = {in.r() - pane::buttonW(playB, bh), in.b() - playH, pane::buttonW(playB, bh), playH};
            const bool hov = hits_.valid && h.play.contains(px_, py_);
            kit::button(r, anim::id("ss.play"), h.play, playB.label, true, {hov, hov && pane::mouseHeld(), false, false}, playB.icon);
        }
    }

    // footer: Back (left), the keys (middle); Play too when there is no detail pane
    const kit::FRect fa{f.foot.x + 8, f.foot.y, f.foot.w - 16, f.foot.h};
    h.back = kit::backRect(f.compact);
    chrome_.backState({hits_.valid && h.back.contains(px_, py_), pane::mouseHeld() && h.back.contains(px_, py_), false, false});
    if (!split) {
        const auto rects = pane::layoutButtons({playB}, fa, bh, 4, true);
        h.play = rects[0];
        kit::button(r, anim::id("ss.play"), h.play, playB.label, true, {hits_.valid && h.play.contains(px_, py_), pane::mouseHeld() && h.play.contains(px_, py_), false, n == 0}, playB.icon);
    }
    if (!pixel && f.foot.w > 230 && n > visible_) kit::textMid(r, "Up / Down level    Left / Right page", fa.x, f.foot.y, f.foot.h, pane::kSmall, L.textDim, kit::Align::Left, kit::Weight::Bold);
    h.valid = true;
    hits_ = h;
    chrome_.finish(r, f);
}
// --- ConfirmDialog ---

void ConfirmDialog::open(std::string question, std::string no, std::string yes, kit::Icon icon, bool yesFirst) {
    question_ = std::move(question);
    icon_ = icon == kit::Icon::None ? kit::Icon::Warning : icon;
    no_ = no;
    yes_ = yes;
    menu_ = UiMenu{};
    menu_.columns = 2;
    menu_.add(std::move(no));
    if (!yes_.empty()) menu_.add(std::move(yes));  // empty yes: a notice with one button ("OK"), answered as No
    menu_.setFocus(yesFirst && !yes_.empty() ? 1 : 0);
    rim_.hide();
    chrome_.open();
    hit_[0] = hit_[1] = {};
    ptrX_ = ptrY_ = -1;
    pendingMove_ = pendingClick_ = false;
    sound_.clear();
    anim::cue(UiSfx::Pop);
}

void ConfirmDialog::pointer(int x, int y, bool click) {
    const bool moved = ptrX_ >= 0 && (x != ptrX_ || y != ptrY_);
    ptrX_ = x;
    ptrY_ = y;
    pane::toKit(x, y, px_, py_);
    if (!moved && !click) return;
    for (int i = 0; i < 2; ++i) {
        if (!hit_[i].contains(px_, py_)) continue;
        if (i != menu_.focus()) { menu_.setFocus(i); pendingMove_ = true; }
        if (click) pendingClick_ = true;
    }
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
    const kit::Canvas cv = chrome_.start(r, skin);
    const kit::Look& L = kit::look();
    const bool pixel = cv.pixel;
    const float pad = pixel ? 8.0f : 12.0f, bh = pane::buttonH(), gap = 4;
    const bool badge = cv.w >= 150;
    const float badgeD = pixel ? 20.0f : 24.0f, tsz = pixel ? pane::kBody : 6.0f;
    const float maxTextW = std::min(pixel ? 250.0f : 190.0f, cv.w - 2 * pad - 24 - (badge ? badgeD + 8 : 0));
    // A '\n' starts a new line (Beta 7's missing-pack prompt lists one pack per line); a plain question wraps to 4 lines.
    std::vector<std::string> lines;
    for (size_t at = 0; at <= question_.size();) {
        const size_t nl = std::min(question_.find('\n', at), question_.size());
        for (std::string& l : pane::wrap(std::string_view(question_).substr(at, nl - at), tsz, maxTextW, 4, kit::Weight::Heavy))
            lines.push_back(std::move(l));
        at = nl + 1;
    }
    if (lines.size() > 9) lines.resize(9);
    float tw = 0;
    for (const std::string& l : lines) tw = std::max(tw, kit::textW(l, tsz, kit::Weight::Heavy));
    const float lh = kit::lineH(tsz) + 1.5f, textH = lh * static_cast<float>(lines.size());
    std::vector<pane::Btn> btns{{no_, yes_.empty() ? kit::Icon::Check : kit::Icon::Close, false}};
    if (!yes_.empty()) btns.push_back({yes_, kit::Icon::Check, false});
    const int nb = static_cast<int>(btns.size());
    float rowW = gap * static_cast<float>(nb - 1);
    for (const pane::Btn& b : btns) rowW += pane::buttonW(b, bh);
    const float contentW = (badge ? badgeD + 8 : 0) + tw;
    const float W = std::min(cv.w - 16, std::max({contentW, rowW, 120.0f}) + 2 * pad);
    const float btnH = pane::buttonsHeight(btns, W - 2 * pad, bh, gap);
    const float topH = std::max(badge ? badgeD : 0.0f, textH);
    const float H = pad + topH + 10 + btnH + pad;
    const pane::Frame f = chrome_.shell(r, W, H, 0, 0, 0.6f);

    const float x0 = f.win.x + pad, y0 = f.win.y + pad;
    float tx = x0;
    if (badge) {
        const float cx = x0 + badgeD / 2, cy = y0 + topH / 2;
        // Warning in the warn colour; any other picture (Restart now: Reset) in the area accent.
        const kit::Argb tone = icon_ == kit::Icon::Warning ? L.warn : L.accent;
        kit::circle(r, cx, cy, badgeD / 2, kit::withAlpha(tone, 0.16f));
        kit::ring(r, cx, cy, badgeD / 2 - 0.5f, 1.0f, kit::withAlpha(tone, 0.7f));
        if (icon_ == kit::Icon::Warning && !kit::iconFontLoaded()) {  // no Phosphor font: our own "!" (Warning has no vector stand-in)
            kit::fill(r, {cx - 1.0f, cy - badgeD * 0.26f, 2.0f, badgeD * 0.32f}, tone);
            kit::circle(r, cx, cy + badgeD * 0.2f, 1.2f, tone);
        } else {
            kit::icon(r, icon_, cx, cy, badgeD * 0.55f, tone, icon_ == kit::Icon::Warning);  // Reset: the outline arrow reads better
        }
        tx += badgeD + 8;
    }
    float ty = y0 + (topH - textH) / 2;
    for (const std::string& l : lines) {
        kit::text(r, l, tx, ty + (lh - kit::lineH(tsz)) / 2, tsz, L.text, kit::Align::Left, kit::Weight::Heavy);
        ty += lh;
    }
    const kit::FRect area{f.win.x + pad, f.win.b() - pad - btnH, W - 2 * pad, btnH};
    const auto rects = pane::layoutButtons(btns, area, bh, gap, true);
    hit_[1] = {};
    for (int i = 0; i < nb; ++i) {
        hit_[i] = rects[static_cast<size_t>(i)];
        const bool hov = hit_[i].contains(px_, py_);
        kit::button(r, anim::id("cfm.b", static_cast<uint32_t>(i) + 1), hit_[i], btns[static_cast<size_t>(i)].label, i == menu_.focus(),
                    {hov, hov && pane::mouseHeld(), false, false}, btns[static_cast<size_t>(i)].icon);
    }
    rim_.to(hit_[menu_.focus()], !rim_.shown());
    rim_.draw(r, kit::rSmall, pixel);
    chrome_.finish(r, f);
}
// --- PauseMenu ---

PauseMenu::PauseMenu() {
    menu_.add("Continue");
    menu_.add("Restart Stage");
    menu_.add("Give up 1 life");
    menu_.add("Options");  // Demo 2.1: "Sound settings" (BGM / S.E only); Beta 6 #23: the full Options, named as on the title
    menu_.add("Edit level");  // ours (Open in Editor)
    menu_.add("Screenshot");  // ours: F12 for pad / touch players (the Gallery lists them)
    menu_.add("Report a bug");  // ours (Shift+F12): a BugReport zip to send to AntonRetro (game/screens/BugReport.h)
    menu_.add("Ability cards");
    menu_.add("Go to Title");
    menu_.layout(kW / 2 - kMenuW / 2, 64, kMenuW, 12, 8);
}

void PauseMenu::setEditable(bool canEdit, bool makesCopy) {
    menu_.items[kEditLevel].enabled = canEdit;
    editCopy_ = makesCopy;
}

void PauseMenu::open() {
    guidePage_ = -1;
    menu_.setFocus(kContinue);
    dim_ = 0;
    ptrX_ = ptrY_ = -1;
    px_ = py_ = -1;
    pendingMove_ = pendingClick_ = false;
    for (kit::FRect& h : hit_) h = {};
    rim_.hide();
    chrome_.open();
    sound_ = MenuSound::Pause;
}

void PauseMenu::pointer(int x, int y, bool click) {
    const bool moved = ptrX_ >= 0 && (x != ptrX_ || y != ptrY_);
    ptrX_ = x;
    ptrY_ = y;
    pane::toKit(x, y, px_, py_);
    if (!moved && !click) return;
    if (guidePage_ >= 0) {
        if (click) {
            if (guideButtons_[0].contains(px_, py_)) pendingClick_ = true;
            else if (guideButtons_[1].contains(px_, py_)) guideStep(-1);
            else if (guideButtons_[2].contains(px_, py_)) guideStep(1);
        }
        return;
    }
    for (int i = 0; i < kItemCount; ++i) {
        if (!menu_.items[i].enabled || !hit_[i].contains(px_, py_)) continue;
        if (i != menu_.focus()) { menu_.setFocus(i); pendingMove_ = true; }
        if (click) pendingClick_ = true;
    }
}

PauseMenu::Action PauseMenu::update(const UiInput& input) {
    UiInput in = input;
    if (pendingClick_) in.confirm = true;
    const bool moved = pendingMove_;
    pendingClick_ = pendingMove_ = false;
    sound_.clear();
    if (moved) sound_ = MenuSound::Move;
    if (dim_ < kDimTarget) dim_ += std::max(1, (kDimTarget - dim_) / 3);  // GameStatePause::vfunction4
    if (guidePage_ >= 0) {
        if (in.cancel || in.confirm) guidePage_ = -1;
        else if (in.left || in.up || in.prevTab) guideStep(-1);
        else if (in.right || in.down || in.nextTab) guideStep(1);
        return Action::None;
    }
    const UiMenu::Event e = menu_.update(in);
    if (e == UiMenu::Event::Cancelled) return Action::Continue;  // Esc resumes, no sound (original)
    cue(e);
    if (e != UiMenu::Event::Activated) return Action::None;
    switch (menu_.focus()) {
    case kContinue: return Action::Continue;
    case kRestart: return Action::Restart;
    case kGiveUp: return Action::GiveUp;
    case kOptions: return Action::Options;
    case kEditLevel: return Action::EditLevel;
    case kScreenshot: return Action::Screenshot;
    case kBugReport: return Action::BugReport;
    case kAbilities: guidePage_ = 0; return Action::None;
    case kGoToTitle: return Action::GoToTitle;
    default: return Action::None;
    }
}

namespace {
constexpr int kRows = 6;
constexpr int kPages = (ability::kCount + kRows - 1) / kRows;
const char* guideTip(const ability::Info& a, const GameConfig* controls) {
    switch (a.bit) {
    case ability::CarryObject: return "Hold Run to carry a shell.";
    case ability::SpinJump:
        if (controls && controls->spinJumpKeyType == 1) return "Press Up + Jump to spin.";
        if (controls && controls->spinJumpKeyType == 2) return "Press Spin or Up + Jump.";
        return "Press Spin on the ground.";
    case ability::AutoAccel: return "Run without holding Run.";
    case ability::AutoWalk: return "Move forward automatically.";
    case ability::HighJumpOutOfWater: return "Jump higher at the water surface.";
    case ability::ItemBox: return "Save one item for later.";
    case ability::WallJump: return "Slide down a wall and jump off.";
    case ability::GetItemByShell: return "Kick a shell to collect items.";
    case ability::NoJump: return "The Jump button is disabled.";
    case ability::GroundPound: return "Press Down in midair to slam.";
    case ability::AirSpin:
        if (controls && controls->airSpinKeyType == 1) return "Press Jump in midair to spin.";
        if (controls && controls->airSpinKeyType == 2) return "Press Spin or Jump in midair.";
        return "Press Spin in midair.";
    case ability::NoAccel: return "The Run button cannot speed you up.";
    case ability::HealthPoint: return "Lose health when you get hit.";
    case ability::SuperJump: return "Hold crouch to charge a jump.";
    case ability::SlopeSlide: return "Hold Down to slide down a slope.";
    case ability::DoubleJump: return "Jump on landing to go higher.";
    case ability::LongJump: return "Run, crouch, then jump for distance.";
    case ability::TripleJump: return "Chain three jumps for a high flip.";
    default: return a.tip;
    }
}
}

void PauseMenu::guideStep(int step) {
    if (guidePage_ < 0) return;
    guidePage_ = (guidePage_ + kPages + step) % kPages;
    sound_ = MenuSound::Move;
}

void PauseMenu::drawGuide(SDL_Renderer* r, const UiSkin& skin, int flags, const SpriteSheet* cards, const GameConfig* controls) const {
    const auto cv = kit::canvas();
    const auto& L = kit::look();
    chrome_.setFrameless(false);
    const auto f = chrome_.shell(r, std::min(cv.w - 10, 350.f), std::min(cv.h - 10, 288.f), 24, 30, 0.6f);
    kit::headline(r, "ABILITY CARDS", f.head.cx(), f.head.cy() - 1, 16, f.head.w - 12);
    SDL_Texture* tex = cards && !cards->frames.empty() ? skin.textures().get(cards->image) : nullptr;
    const float h = (f.body.h - 4) / kRows;
    // Keep the level's cards together on the first pages, preserving editor order within each group.
    int index = 0;
    for (bool active : {true, false}) for (const auto& a : ability::kAll) {
        if (((flags & a.bit) != 0) != active) continue;
        const int row = index++ - guidePage_ * kRows;
        if (row < 0 || row >= kRows) continue;
        kit::FRect rc{f.body.x + 6, f.body.y + 3 + row * h, f.body.w - 12, h - 2};
        kit::roundFill(r, rc, 5, active ? L.accent : L.panelAlt);
        const auto ink = active ? L.accentText : L.text;
        abilities::Card card;
        card.id = a.bit;
        const int x = static_cast<int>(std::round(rc.x + 17));
        const int y = static_cast<int>(std::round(rc.cy()));
        if (!cards || !abilities::drawImprovedCard(r, tex, *cards, card, x - 20, y - 26, 1, (rc.h - 2) / 42))
            kit::icon(r, kit::Icon::Runner, x, y, 18, ink);
        const float tx = rc.x + 34;
        kit::text(r, a.label, tx, rc.cy() - kit::lineH(8), 8, ink, kit::Align::Left, kit::Weight::Bold);
        kit::text(r, guideTip(a, controls), tx, rc.cy(), 7, active ? ink : L.textDim);
        if (active) kit::text(r, "IN USE", rc.x + rc.w - 7, rc.cy() - kit::lineH(7), 7, ink, kit::Align::Right, kit::Weight::Bold);
    }
    const float top = f.foot.cy() - 10;
    guideButtons_[0] = {f.foot.x + 8, top, 68, 20};
    guideButtons_[1] = {f.foot.cx() - 44, top, 20, 20};
    guideButtons_[2] = {f.foot.cx() + 24, top, 20, 20};
    for (int i = 0; i < 3; ++i) {
        const auto b = guideButtons_[i];
        const bool over = b.contains(px_, py_);
        kit::Interact st{over, over && pane::mouseHeld()};
        if (!i) kit::button(r, anim::id("guide.back"), b, "Back", false, st, kit::Icon::Back, 7);
        else kit::iconButton(r, anim::id("guide.page", i), b, i == 1 ? kit::Icon::Left : kit::Icon::Right, st);
    }
    kit::text(r, std::to_string(guidePage_ + 1) + " / " + std::to_string(kPages), f.foot.cx(), f.foot.cy() - kit::lineH(8) / 2, 8, L.text, kit::Align::Center);
    chrome_.finish(r, f);
}

void PauseMenu::draw(SDL_Renderer* r, const UiSkin& skin, bool styleSkin, int flags, const SpriteSheet* cards, const GameConfig* controls) const {
    const kit::Canvas cv = chrome_.start(r, skin);
    if (guidePage_ >= 0) return drawGuide(r, skin, flags, cards, controls);
    const kit::Look& L = kit::look();
    const bool pixel = cv.pixel;
    static const kit::Icon kIcons[kItemCount] = {kit::Icon::Play, kit::Icon::Reset, kit::Icon::Skull, kit::Icon::Gear, kit::Icon::Pencil, kit::Icon::Picture, kit::Icon::Warning, kit::Icon::Runner, kit::Icon::Home};
    pane::Btn kBtns[kItemCount];  // labels from the menu (the last one follows where the stage came from: setBackLabel)
    for (int i = 0; i < kItemCount; ++i) kBtns[i] = {menu_.items[static_cast<size_t>(i)].label, kIcons[i], false};
    if (kBtns[kGoToTitle].label != "Go to Title") kBtns[kGoToTitle].icon = kit::Icon::Back;
    constexpr int n = kItemCount;
    // Demo 2.1 hint strings under two of the items (the leading "- " dropped: the kit line has its own icon); Edit's is ours.
    const char* hint = menu_.focus() == kRestart ? "You'll lose all progress"
                       : menu_.focus() == kGiveUp ? "Continue from CheckPoint"
                       : menu_.focus() == kOptions ? "All settings: sound, video, controls..."
                       : menu_.focus() == kEditLevel ? (editCopy_ ? "Opens a copy in My Levels" : "Opens this level in the editor")
                       : menu_.focus() == kScreenshot ? "Saves the game picture to the Gallery"
                       : menu_.focus() == kBugReport ? (PadPrompts::active ? "Saves a report file to send to AntonRetro"
                                                                           : "Saves a report file to send to AntonRetro (Shift+F12)")
                                                     : "";
    const float pad = cv.h < 300 ? 5.f : 9.f, gap = cv.h < 300 ? 2.f : 3.f;
    float bh = pane::buttonH();
    const float headH = pixel ? 18.0f : 20.0f, hintH = kit::lineH(pane::kSmall) + (pixel ? 4.0f : 6.0f);
    float bw = 0;
    for (const pane::Btn& b : kBtns) bw = std::max(bw, pane::buttonW(b, bh));
    const float W = std::max(bw + 24, pixel ? 150.0f : 140.0f) + 2 * pad;
    // The level card under PAUSE: title (up to 2 lines, fitted), then "by creator", then where it is from / the sub-area.
    const float infoW = W - 2 * pad;
    // A short canvas (3DS, UI size Large: 240 units) gets the compact card: one title line, "by X - from Y" on one line.
    const bool compact = cv.h < 300;
    const kit::TitleFit tf = kit::fitTitle(levelTitle_, infoW, pixel ? 8.0f : 7.0f, kit::Weight::Bold, compact ? 1 : 2);
    const float smallH = kit::lineH(pane::kSmall);
    std::string byLine = levelBy_.empty() ? std::string() : "by " + levelBy_;
    std::string whereLine = levelWhere_;
    if (compact && !whereLine.empty()) {
        byLine = byLine.empty() ? whereLine : byLine + "  -  " + whereLine;
        whereLine.clear();
    }
    float infoH = 0;
    if (!levelTitle_.empty()) infoH += static_cast<float>(tf.lines.size()) * kit::lineH(tf.size);
    if (!byLine.empty()) infoH += smallH;
    if (!whereLine.empty()) infoH += smallH;
    if (infoH > 0) infoH += pixel ? 4.0f : 6.0f;
    const float available = cv.h - (pixel ? 8.f : 24.f);
    bh = std::min(bh, std::floor((available - headH - 2 * pad - infoH - (n - 1) * gap - hintH) / n));
    const float H = headH + pad + infoH + n * bh + (n - 1) * gap + hintH + pad;
    // The original's dim (alpha 3 * v, v easing to kDimTarget) is the scrim; the kit fades the window in over it.
    // The style's own panel art is the whole box (Classic box style, Anthony: no rounded corners, nothing poking out): no kit
    // window, striped header or rim round it, and the art at a whole number of device pixels per art pixel (pane::pixelPanel).
    chrome_.setFrameless(styleSkin);
    const pane::Frame f = chrome_.shell(r, W, H, headH, 0, std::min(255, dim_ * 3) / 255.0f);
    if (styleSkin) {  // the style's own panel art behind the kit layout (B9, docs/style_packs.md)
        pane::pixelPanel(r, skin, f.win, static_cast<int>(PanelStyle::Brown));
        const float art = std::max(1.0f, std::floor(cv.scale + 0.01f)) / cv.scale;  // one art pixel in u
        const float pw = static_cast<float>(skin.font().textWidth("PAUSE") + 16) * art, ph = 16.0f * art;
        pane::pixelPanel(r, skin, {std::round(f.win.cx() - pw / 2), f.win.y + headH / 2 - ph / 2, pw, ph},
                         static_cast<int>(PanelStyle::Block), "PAUSE");
    } else {
        // An in-game headline: the game's own Mario letters (kit::headline; Anthony: "a Mario looking font").
        // Centred in the striped band, above the 2 u dark rule that closes the header (pane::Chrome::shell).
        kit::headline(r, "PAUSE", f.head.cx(), f.head.y + (f.head.h - 2.0f) / 2, f.head.h * 0.72f, f.head.w - 12);
    }
    const float x0 = f.win.x + pad, w0 = W - 2 * pad;
    if (infoH > 0) {
        const kit::Argb tc = styleSkin ? kit::argb(0xFFFFFF) : L.text, dc = styleSkin ? kit::argb(0xE8E8E8) : L.textDim;
        float iy = f.body.y + pad;
        for (const std::string& line : tf.lines) {
            kit::text(r, line, f.win.cx(), iy, tf.size, tc, kit::Align::Center, kit::Weight::Bold);
            iy += kit::lineH(tf.size);
        }
        if (!byLine.empty()) {
            kit::text(r, kit::fit(byLine, pane::kSmall, infoW, kit::Weight::Regular), f.win.cx(), iy, pane::kSmall, dc,
                      kit::Align::Center, kit::Weight::Regular);
            iy += smallH;
        }
        if (!whereLine.empty())
            kit::text(r, kit::fit(whereLine, pane::kSmall, infoW, kit::Weight::Bold), f.win.cx(), iy, pane::kSmall, L.accent,
                      kit::Align::Center, kit::Weight::Bold);
    }
    const float y0 = f.body.y + pad + infoH;
    for (int i = 0; i < n; ++i) {
        hit_[i] = {x0, y0 + i * (bh + gap), w0, bh};
        const bool off = !menu_.items[i].enabled, hov = !off && hit_[i].contains(px_, py_);
        kit::button(r, anim::id("pause.b", static_cast<uint32_t>(i) + 1), hit_[i], kBtns[i].label, i == menu_.focus(),
                    {hov, hov && pane::mouseHeld(), false, off}, kBtns[i].icon);  // focused = accent fill (as ConfirmDialog)
    }
    if (*hint) {
        const float hy = y0 + n * bh + (n - 1) * gap;
        const kit::Argb hc = styleSkin ? kit::argb(0xFFFFFF) : L.textDim;
        const float iw = pixel ? 8.0f : 6.0f, tw = kit::textW(hint, pane::kSmall, kit::Weight::Bold);
        const float hx = f.win.cx() - (iw + 3 + tw) / 2;
        kit::icon(r, kit::Icon::Info, hx + iw / 2, hy + hintH / 2, iw, menu_.focus() == kRestart ? L.warn : hc);
        kit::textMid(r, hint, hx + iw + 3, hy, hintH, pane::kSmall, hc, kit::Align::Left, kit::Weight::Bold);
    }
    rim_.to(hit_[menu_.focus()], !rim_.shown());
    rim_.draw(r, kit::rSmall, pixel);
    chrome_.finish(r, f);
}

// --- ControlsScreen ---

ControlsScreen::ControlsScreen() {
    for (int a = 0; a < GameConfig::kActionCount; ++a) menu_.add(GameConfig::actionName(a));
    menu_.add("Reset to defaults");
    menu_.add("Back");
}

void ControlsScreen::open() {
    menu_.setFocus(0);
    waiting_ = false;
    rim_.hide();
    chrome_.open();
    hits_.valid = false;
    ptrX_ = ptrY_ = -1;
    pendingMove_ = pendingClick_ = false;
    pendingTabTo_ = -1;
    sound_.clear();
}

void ControlsScreen::pointer(int x, int y, bool click) {
    if (waiting_) return;
    const bool moved = ptrX_ >= 0 && (x != ptrX_ || y != ptrY_);
    ptrX_ = x;
    ptrY_ = y;
    pane::toKit(x, y, px_, py_);
    if (!hits_.valid || (!moved && !click)) return;
    for (int t = 0; t < 2; ++t)
        if (click && hits_.tabs[t].contains(px_, py_)) {
            if ((t == 1) != padTab_) pendingTabTo_ = t;
            return;
        }
    int hit = -1;
    for (int a = 0; a < GameConfig::kActionCount; ++a)
        if (a < static_cast<int>(hits_.row.size()) && hits_.row[static_cast<size_t>(a)].contains(px_, py_)) hit = a;
    if (hits_.reset.contains(px_, py_)) hit = GameConfig::kActionCount;
    if (hits_.back.contains(px_, py_)) hit = GameConfig::kActionCount + 1;
    if (hit < 0) return;
    if (hit != menu_.focus()) { menu_.setFocus(hit); pendingMove_ = true; }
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
    if (!padTab_) {  // waiting for a key: B (or Back) cancels, so a pad player is never stuck here
        if (button == PadButton::B) waiting_ = false;
        return Action::None;
    }
    waiting_ = false;
    config.bindPad(menu_.focus(), button);
    sound_ = MenuSound::Confirm;
    return Action::Changed;
}

ControlsScreen::Action ControlsScreen::update(const UiInput& input) {
    UiInput in = input;
    if (pendingClick_) in.confirm = true;
    const bool moved = pendingMove_;
    const int tabTo = pendingTabTo_;
    pendingClick_ = pendingMove_ = false;
    pendingTabTo_ = -1;
    sound_.clear();
    if (moved) sound_ = MenuSound::Move;
    if (waiting_) return Action::None;
    if (tabTo >= 0) {
        padTab_ = tabTo == 1;
        sound_ = MenuSound::Move;
        return Action::None;
    }
    if (in.left || in.right || in.prevTab || in.nextTab) {  // switch tab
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
    const kit::Canvas cv = chrome_.start(r, skin);
    const kit::Look& L = kit::look();
    const bool pixel = cv.pixel;
    const int nA = GameConfig::kActionCount;
    const float headH = pixel ? 20.0f : 64.0f / 3, bh = pane::buttonH(), footH = bh + 12;
    const float capH = pixel ? 12.0f : 11.0f, hintH = 14, maxH = cv.h - (pixel ? 8.0f : 24.0f);
    // Rows shrink (down to 14) so every action fits the screen (8 since the Item Box's Item).
    const float rowH = std::max(14.0f, std::min(pixel ? 18.0f : 17.0f, (maxH - (headH + 8 + 4 + hintH + 6 + footH)) / nA));
    const float W = pixel ? cv.w - 16 : 320, H = std::min(maxH, headH + 8 + nA * rowH + 4 + hintH + 6 + footH);
    chrome_.setBack(true);  // the shared Back, top-left, replaces "Done" (design pass)
    const pane::Frame f = chrome_.shell(r, W, H, headH, footH);
    chrome_.title(r, f, kit::Icon::Pad, "Controls");

    Hits h;
    h.win = f.win;
    h.rowH = rowH;
    // header tabs: Keyboard | Gamepad
    {
        const std::vector<kit::TabItem> items{{"Keyboard", kit::Icon::None}, {"Gamepad", kit::Icon::Pad}};
        const float titleEnd = f.head.x + 6 + kit::kHeaderTitleIcon + 10.0f / 3 + kit::textW("Controls", kit::kHeaderTitle, kit::Weight::Display) + 8;
        const bool iconsOnly = kit::tabsWidth(items, pane::kBody, false) > f.head.r() - 6 - titleEnd;
        const float tw = kit::tabsWidth(items, pane::kBody, iconsOnly), th = pixel ? 16.0f : 44.0f / 3;
        const kit::FRect track{f.head.r() - 6 - tw, f.head.cy() - th / 2, tw, th};
        int hov = -1;
        for (int t = 0; t < 2 && t < static_cast<int>(hits_.valid ? 2 : 0); ++t)
            if (hits_.tabs[t].contains(px_, py_)) hov = t;
        std::vector<kit::FRect> out;
        kit::tabs(r, anim::id("ctl.tabs"), track, items, padTab_ ? 1 : 0, hov, &out, pane::kBody, iconsOnly);
        for (size_t t = 0; t < out.size() && t < 2; ++t) h.tabs[t] = out[t];
    }
    // rows
    const float rx = f.body.x + 6, rw = f.body.w - 12;
    float y = f.body.y + 6;
    h.rows = {rx, y, rw, nA * rowH};
    for (int a = 0; a < nA; ++a) {
        const kit::FRect rc{rx, y + a * rowH, rw, rowH};
        h.row.push_back(rc);
        const bool foc = menu_.focus() == a, hov = hits_.valid && rc.contains(px_, py_);
        kit::propRow(r, anim::id("ctl.row", static_cast<uint32_t>(a) + 1), rc.inset(0, 0.4f), {hov, false, false, false});
        kit::textMid(r, GameConfig::actionName(a), rc.x + 7, rc.y, rc.h, pane::kBody, foc ? L.textBright : L.text, kit::Align::Left, kit::Weight::Bold);
        if (foc && waiting_) {
            const std::string msg = padTab_ ? "Press a button..." : "Press a key...";
            const float pw = kit::textW(msg, pane::kBody, kit::Weight::Bold) + 12;
            const kit::FRect pill{rc.r() - 6 - pw, rc.cy() - capH / 2, pw, capH};
            const float br = anim::breathe();
            kit::roundFill(r, pill, kit::rSmall, kit::withAlpha(L.accent, 0.18f + 0.14f * br));
            kit::roundFrame(r, pill, kit::rSmall, 0.8f, L.accent);
            kit::textMid(r, msg, pill.cx(), pill.y, pill.h, pane::kBody, L.accent, kit::Align::Center, kit::Weight::Bold);
            continue;
        }
        // the binding: one keycap per key / button
        std::vector<std::string> caps;
        {
            std::string v = valueText(a), part;
            for (size_t i = 0; i <= v.size(); ++i) {
                if (i == v.size() || (v[i] == '/' && i > 0 && v[i - 1] == ' ')) {
                    while (!part.empty() && part.back() == ' ') part.pop_back();
                    if (!part.empty()) caps.push_back(part);
                    part.clear();
                    if (i < v.size()) ++i;  // the space after the slash
                } else {
                    part.push_back(v[i]);
                }
            }
        }
        float total = 3.0f * static_cast<float>(caps.size() > 0 ? caps.size() - 1 : 0);
        for (const std::string& c : caps) total += pane::keycap(nullptr, c, 0, 0, capH);
        float cx = rc.r() - 6 - total;
        for (const std::string& c : caps) cx += pane::keycap(r, c, cx, rc.cy(), capH, foc) + 3;
    }
    y += nA * rowH + 4;
    {  // the hint under the rows
        std::string hint;
        if (waiting_ && padTab_) hint = std::string(padButtonLabel(PadButton::Back, PadPrompts::style)) + " cancels";
        else if (waiting_) hint = PadPrompts::active ? "Press a key   " + std::string(padButtonLabel(PadButton::B, PadPrompts::style)) + " cancels"
                                                     : "Esc cancels";
        else if (PadPrompts::active) hint = std::string(padButtonLabel(PadButton::A, PadPrompts::style)) + ": change   Left / Right: tab";
        else hint = padTab_ ? "Pick a row, confirm, then press a pad button" : "Pick a row, press Enter, then press the new key";
        kit::textMid(r, kit::fit(hint, pane::kSmall, rw), f.body.cx(), y, hintH, pane::kSmall, waiting_ ? L.accent : L.textDim, kit::Align::Center, kit::Weight::Bold);
    }
    // footer: Reset to defaults, Done
    {
        const std::vector<pane::Btn> bt{{"Reset to defaults", kit::Icon::Reset, false}};  // the shared Back closes Controls
        const kit::FRect fa{f.foot.x + 8, f.foot.y, f.foot.w - 16, f.foot.h};
        const auto rc = pane::layoutButtons(bt, fa, bh, 4, true);
        h.reset = rc[0];
        h.back = kit::backRect(f.compact);
        chrome_.backState({hits_.valid && h.back.contains(px_, py_), pane::mouseHeld() && h.back.contains(px_, py_), false, false});
        for (int i = 0; i < 1; ++i) {
            const bool hov = hits_.valid && rc[static_cast<size_t>(i)].contains(px_, py_);
            kit::button(r, anim::id("ctl.btn", static_cast<uint32_t>(i) + 1), rc[static_cast<size_t>(i)], bt[static_cast<size_t>(i)].label,
                        bt[static_cast<size_t>(i)].primary, {hov, hov && pane::mouseHeld(), false, false}, bt[static_cast<size_t>(i)].icon);
        }
    }
    {  // the one focus rim
        kit::FRect target;
        float rad = kit::rCard;
        const int fo = menu_.focus();
        if (fo < nA) target = h.row[static_cast<size_t>(fo)].inset(0.3f);
        else { target = fo == nA ? h.reset : h.back; rad = kit::pressR(target); }  // pills (Modern) / boxes (Classic)
        rim_.to(target, !rim_.shown());
        rim_.draw(r, rad, pixel);
    }
    h.valid = true;
    hits_ = h;
    chrome_.finish(r, f);
}

// --- CreditsScreen ---

CreditsScreen::CreditsScreen() { build(); }

// The Nintendo notice comes from an installed pack (Mario Core's pack.json "notice"; Anthony: "Mario Core gets the thing"):
// none in the base game. neoarc's credit always stays.
void CreditsScreen::setPackNotice(const std::string& notice) {
    if (notice == notice_) return;
    notice_ = notice;
    build();
}

void CreditsScreen::build() {
    lines_.clear();
    // Demo 2.1 credit strings. The names and headings are verbatim; which names sit under which
    // heading follows their order in the string pool (inferred).
    using K = Kind;
    auto add = [&](K k, const char* text = "") { lines_.push_back({text, k}); };
    add(K::Heading, "Mario Multiverse");
    add(K::Label, "Project name");
    add(K::Name, "Super fanmade Mario Bros.");
    add(K::Label, "Code name");
    add(K::Name, "MarioV3 - since 2016.06.17");
    add(K::Gap);
    add(K::Heading, "Development");
    add(K::Label, "Engine & Game");
    add(K::Name, "neoarc");
    add(K::Note, "Presented by neoarc");
    add(K::Gap);
    add(K::Heading, "Supporters");
    for (const char* n : {"Mad Nyle", "hyron", "Johanna", "GlitchyPSI", "ProneSlone", "Idiwit", "BatteryShark", "Toonn", "Cloudz :3", "Abacta",
                          "Hooked", "DeepInside"})
        add(K::Name, n);
    add(K::Gap);
    add(K::Heading, "DEMO2 Testers");
    for (const char* n : {"SharkyTheGamingShark aka. JDFRG", "Paperou", "Pikachu Gamer", "OrangeBucketGamer_", "C_cat", "Arkium",
                          "Gaco=MarioStormZ=Cake=Toadlie=Ali", "Someone who made 5.22/7.8 patcher"})
        add(K::Name, n);
    add(K::Gap);
    add(K::Note, "Every current and past beta tester has contributed to the game in some way, big or small.");
    add(K::Gap);
    add(K::Heading, "Inspired by");
    for (const char* n : {"Super Mario Bros. 1,2,3", "Super Mario World", "Super Mario Maker 1,2"}) add(K::Name, n);
    add(K::Gap);
    add(K::Heading, "Multiverse Revival");
    add(K::Label, "Revival by");
    add(K::Name, "AntonRetro");
    add(K::Note, "Mario Multiverse by neoarc.");
    // 2.0: stage sharing in LAN rooms (PR #88) and https on Mac (PR #87) are Grayski's code.
    add(K::Label, "LAN play and Mac support with");
    add(K::Name, "Grayski (grayskidevlab)");
    if (!notice_.empty()) lines_.push_back({notice_, K::Note});  // only while Mario Core (Nintendo content) is installed
    add(K::Gap);
    // The owners of the non-Nintendo characters our own costumes are based on (Anthony, 2026-12-02).
    add(K::Heading, "Guest characters & costumes");
    add(K::Label, "Yumetaro");
    add(K::Name, "from Gimmick! (c) Sunsoft");
    add(K::Label, "Hotel Mario");
    add(K::Name, "from Hotel Mario (c) Philips Interactive Media / Fantasy Factory");
    add(K::Label, "The Noob");
    add(K::Name, "a Roblox-style character, Roblox (c) Roblox Corporation");
    add(K::Label, "Tomataro");
    add(K::Name, "from Paintra by AntonRetro");
    add(K::Note, "All trademarks belong to their respective owners; this is a non-commercial fan project.");
    add(K::Gap);
    // The base game's own look and stages (Beta 7: no Nintendo data; Anthony, Dec 14).
    add(K::Heading, "Built-in style & stages");
    add(K::Label, "CandyArcade style");
    add(K::Name, "Gato");
    add(K::Label, "Candy Nights stage pack");
    add(K::Name, "Abacta (Jerome Botang)");
    add(K::Gap);
    // 2.0: the themes that came with SFMB Restored v0.6 (Anthony, 2026-12-26: credit Nintendp). The names are the themes' own
    // ThemeSettings "Manager" / "Contributors", and SMB2Restored/Credits.txt.
    add(K::Heading, "SFMB Restored themes");
    add(K::Note, "Check out their project: the SFMB Restored Mod for Mario Multiverse");
    add(K::Note, "github.com/Nintendp-SFMB");
    add(K::Label, "Theme makers");
    for (const char* n : {"Nintendp", "Vini", "Keira S.", "Elpepe", "Gonza"}) add(K::Name, n);
    add(K::Label, "With help from");
    for (const char* n : {"NachoRED274", "MylesWS", "Bel2004", "christian035255 (Boomer)", "Urikett", "Chilllll", "Marco Alejandro", "ChefGatu"})
        add(K::Name, n);
    add(K::Label, "Super Mario Bros. 2 theme");
    for (const char* n : {"Oxiriark", "Hzx_Gato", "Magnus87", "Bredi", "SubPixuru", "Felipe", "EmmaNerd", "MadNyle", "MauroGRF"}) add(K::Name, n);
    // Music library credits (ours): each Music/<Game>/credits.json (hack authors, song porters).
    const auto music = musiclib::creditsScreenLines();
    if (!music.empty()) add(K::Gap);
    for (const auto& [text, heading] : music) lines_.push_back({text, heading ? K::Heading : K::Name});
    add(K::Gap);
    add(K::Heading, "Icons");
    add(K::Name, "Phosphor Icons");
    add(K::Note, "MIT license");
    add(K::Gap);
    // World-language fonts (shipped in the data pak with their licence files, Ours/Resources/Font).
    add(K::Heading, "Fonts");
    add(K::Name, "Noto Sans CJK, Noto Sans Arabic");
    add(K::Note, "Google / Adobe, SIL Open Font License 1.1");
    add(K::Name, "GNU Unifont");
    add(K::Note, "Unifoundry, SIL Open Font License 1.1 / GPL with font exception");
    add(K::Gap);
    add(K::Note, "Thank you for playing!");
}

void CreditsScreen::open() {
    target_ = 0;
    pos_.s = anim::kGentle;
    pos_.snap(0);
    idle_ = 0;
    maxScroll_ = 100000;
    chrome_.open();
    hits_.valid = false;
    ptrX_ = ptrY_ = -1;
    pendingWheel_ = 0;
    pendingBack_ = dragBar_ = false;
    sound_.clear();
}

void CreditsScreen::setLogo(const std::string& png) {
    if (png == logoPng_) return;
    logoPng_ = png;
    logoTex_.reset();
    logoTried_ = false;
}

void CreditsScreen::pointer(int x, int y, bool click) {
    ptrX_ = x;
    ptrY_ = y;
    pane::toKit(x, y, px_, py_);
    if (!hits_.valid) return;
    auto barTo = [&](float py) {
        const float frac = std::clamp((py - hits_.track.y) / std::max(1.0f, hits_.track.h), 0.0f, 1.0f);
        target_ = frac * std::max(0.0f, maxScroll_);
        pos_.snap(target_);
        idle_ = 0;
    };
    if (dragBar_) {
        if (!pane::mouseHeld() && !click) dragBar_ = false;
        else { barTo(py_); return; }
    }
    if (!click) return;
    if (!hits_.win.contains(px_, py_) || hits_.back.contains(px_, py_)) { pendingBack_ = true; return; }
    if (maxScroll_ > 0 && hits_.track.inset(-6, 0).contains(px_, py_)) { dragBar_ = true; barTo(py_); }
}

void CreditsScreen::wheel(int dy) {
    pendingWheel_ += dy;
}

CreditsScreen::Action CreditsScreen::update(const UiInput& input) {
    sound_.clear();
    bool touched = false;
    if (pendingWheel_ != 0) {
        target_ -= 40.0f * static_cast<float>(pendingWheel_);
        pendingWheel_ = 0;
        touched = true;
    }
    if (input.up) { target_ -= 28; touched = true; }
    if (input.down) { target_ += 28; touched = true; }
    if (input.left) { target_ -= std::max(40.0f, viewH_ - 24); touched = true; }
    if (input.right) { target_ += std::max(40.0f, viewH_ - 24); touched = true; }
    if (pendingBack_ || input.cancel || input.confirm) {
        pendingBack_ = false;
        sound_ = MenuSound::Confirm;
        return Action::Back;
    }
    target_ = std::clamp(target_, 0.0f, std::max(0.0f, maxScroll_));
    if (touched || dragBar_) idle_ = 0;
    else ++idle_;
    if (idle_ > 150 && target_ < maxScroll_) target_ = std::min(maxScroll_, target_ + 0.2f);  // the roll: 12 u a second after 2.5 s without input
    return Action::None;
}

void CreditsScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    const kit::Canvas cv = chrome_.start(r, skin);
    const kit::Look& L = kit::look();
    const bool pixel = cv.pixel;
    const float headH = pixel ? 20.0f : 64.0f / 3, bh = pane::buttonH(), footH = bh + 12;
    chrome_.setBack(true);  // the shared Back, top-left (design pass)
    const pane::Frame f = chrome_.shell(r, pixel ? cv.w - 16 : 280, pixel ? cv.h - 8 : 216.0f, headH, footH);
    chrome_.title(r, f, kit::Icon::Star, "Credits");

    const kit::FRect view = f.body;
    const float cw = std::min(230.0f, view.w - 28);
    const float cx = view.x + (view.w - 8) / 2;  // the centre of the text column (the bar's lane is on the right)
    // Lay the roll out: y of each block from the top of the content.
    struct Placed {
        const Line* ln;
        std::vector<std::string> wrapped;
        float y, h;
    };
    std::vector<Placed> placed;
    const float nameSz = 5.2f, labelSz = 3.9f, noteSz = 4.4f, headSz = 4.4f;
    float y = 10;
    // Options > Logo: the hero's title is the logo picture when there is one (game/ui/TitleLogos.h), else the text.
    if (!logoTried_ && !logoPng_.empty()) {
        logoTried_ = true;
        if (SDL_Texture* t = vfs::loadTexture(r, logoPng_)) {
            SDL_SetTextureScaleMode(t, SDL_ScaleModeLinear);  // stored at 4x: smooth and sharp when drawn smaller
            logoTex_.reset(t, SDL_DestroyTexture);
        }
    }
    int logoW = 0, logoH = 0;
    if (logoTex_) SDL_QueryTexture(logoTex_.get(), nullptr, nullptr, &logoW, &logoH);
    constexpr float kHeroLogoH = 40;
    const float titleH = logoTex_ && logoH > 0 ? kHeroLogoH : kit::lineH(12.0f);
    const float heroH = 46 - kit::lineH(12.0f) + titleH;
    y += heroH;
    for (const Line& l : lines_) {
        Placed p{&l, {}, y, 0};
        switch (l.kind) {
            case Kind::Heading:
                p.y = y + (y > 10 + heroH ? 6.0f : 0.0f);
                p.h = (p.y - y) + kit::lineH(headSz) + 5;
                break;
            case Kind::Label: p.h = kit::lineH(labelSz) + 1; break;
            case Kind::Name:
                p.wrapped = pane::wrap(l.text, nameSz, cw);
                p.h = static_cast<float>(p.wrapped.size()) * (kit::lineH(nameSz) + 2.5f);
                break;
            case Kind::Note:
                p.wrapped = pane::wrap(l.text, noteSz, cw);
                p.h = static_cast<float>(p.wrapped.size()) * (kit::lineH(noteSz) + 2.0f) + 1;
                break;
            case Kind::Gap: p.h = 8; break;
        }
        y += p.h;
        placed.push_back(std::move(p));
    }    totalH_ = y + 14;
    viewH_ = view.h;
    maxScroll_ = std::max(0.0f, totalH_ - view.h);
    target_ = std::clamp(target_, 0.0f, maxScroll_);
    pos_.s = anim::kGentle;
    if (!dragBar_) pos_.set(target_);
    pos_.step(anim::lastDt());
    const float scroll = pos_.value;

    const SDL_Rect clip{static_cast<int>(std::floor(view.x)), static_cast<int>(std::floor(view.y)), static_cast<int>(std::ceil(view.w)),
                        static_cast<int>(std::ceil(view.h))};
    SDL_RenderSetClipRect(r, &clip);
    const float oy = view.y - scroll;
    {  // the hero
        const float hy = oy + 10;
        if (logoTex_ && logoH > 0) {
            const float lw = std::min(cw, titleH * static_cast<float>(logoW) / static_cast<float>(logoH));
            const float lh = lw * static_cast<float>(logoH) / static_cast<float>(logoW);
            SDL_SetTextureAlphaMod(logoTex_.get(), static_cast<Uint8>(255.0f * kit::opacity()));
            const SDL_FRect dst{cx - lw / 2, hy + (titleH - lh) / 2, lw, lh};
            SDL_RenderCopyF(r, logoTex_.get(), nullptr, &dst);
            SDL_SetTextureAlphaMod(logoTex_.get(), 0xFF);
        } else {
            kit::text(r, "MULTIVERSE REVIVAL", cx, hy, pixel ? 8.0f : 12.0f, L.textBright, kit::Align::Center, kit::Weight::Heavy);
        }
        kit::text(r, "A fan-made rebuild of Mario Multiverse", cx, hy + titleH + 3, 4.6f, L.textDim, kit::Align::Center);
        kit::roundFill(r, {cx - 14, hy + titleH + kit::lineH(4.6f) + 9, 28, 1.6f}, 0.8f, L.accent);
    }
    for (const Placed& p : placed) {
        const float py = oy + p.y;
        if (py > view.b() + 4 || py + p.h < view.y - 4) continue;
        switch (p.ln->kind) {
            case Kind::Heading: {
                const std::string t = [&] { std::string s = p.ln->text; for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c))); return s; }();
                const float w = kit::textSpacedW(t, headSz, 0.12f);
                kit::textSpaced(r, t, cx - w / 2, py, headSz, L.accent, 0.12f);
                const float ly = py + kit::lineH(headSz) / 2;
                const float gl = std::min(34.0f, std::max(0.0f, (cw - w) / 2 - 6));
                if (gl > 6) {
                    kit::fill(r, {cx - w / 2 - 5 - gl, ly, gl, 0.5f}, kit::withAlpha(L.accent, 0.5f));
                    kit::fill(r, {cx + w / 2 + 5, ly, gl, 0.5f}, kit::withAlpha(L.accent, 0.5f));
                }
                break;
            }
            case Kind::Label: kit::text(r, p.ln->text, cx, py, labelSz, L.textDim, kit::Align::Center, kit::Weight::Bold); break;
            case Kind::Name: {
                float ly = py;
                for (const std::string& s : p.wrapped) {
                    kit::text(r, s, cx, ly, nameSz, L.text, kit::Align::Center, kit::Weight::Bold);
                    ly += kit::lineH(nameSz) + 2.5f;
                }
                break;
            }
            case Kind::Note: {
                float ly = py;
                for (const std::string& s : p.wrapped) {
                    kit::text(r, s, cx, ly, noteSz, L.textSoft, kit::Align::Center);
                    ly += kit::lineH(noteSz) + 2.0f;
                }
                break;
            }
            case Kind::Gap: break;
        }
    }
    pane::edgeFades(r, view, 12, scroll > 1, scroll < maxScroll_ - 1);
    SDL_RenderSetClipRect(r, nullptr);

    Hits h;
    h.win = f.win;
    h.view = view;
    h.track = {view.r() - 7, view.y + 6, pixel ? 4.0f : 3.0f, view.h - 12};
    pane::scrollbar(r, h.track, scroll, view.h, totalH_, dragBar_ || (hits_.valid && hits_.track.inset(-6, 0).contains(px_, py_)));

    h.back = kit::backRect(f.compact);
    const bool bhov = hits_.valid && h.back.contains(px_, py_);
    chrome_.backState({bhov, bhov && pane::mouseHeld(), false, false});
    if (!pixel)
        kit::textMid(r, (PadPrompts::active ? "Scroll with the D-Pad   " + Prompt::label(Prompt::Back) + ": back" : std::string("Scroll with the wheel or arrow keys")), f.foot.x + 8, f.foot.y, f.foot.h, pane::kSmall, L.textDim, kit::Align::Left, kit::Weight::Bold);
    h.valid = true;
    hits_ = h;
    chrome_.finish(r, f);
}
// --- StageIntroCard ---

void StageIntroCard::load(const std::string& spriteDir, const std::string& character) {
    character_ = tryLoad(spriteDir, character);
    cards_ = tryLoad(spriteDir, "AbilityFlag");
    for (size_t i = 0; i < character::kNames.size(); ++i) heads_[i] = tryLoad(spriteDir, std::string(character::kNames[i]) + "Small");
}

std::vector<StageIntroCard::CardPos> StageIntroCard::cardLayout(int flags, int w, int h) {
    std::vector<CardPos> out;
    for (const ability::Info& a : ability::kAll)
        if (ability::has(flags, a.bit)) out.push_back({a.bit, a.anim, 0, h - kCardLift, 0});
    const int n = static_cast<int>(out.size());
    int x = w / 2 - (n * kCardStep - 0x10) / 2 + 0x18 / 2;
    for (CardPos& c : out) {
        c.x = x;
        c.wait = std::abs(w / 2 - x) / 0x14;
        x += kCardStep;
    }
    return out;
}

std::vector<std::string> StageIntroCard::layoutName(const std::string& name, int kMaxChars) {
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
    // Counted in characters, not bytes (UTF-8 names); words at spaces, each CJK character its own unit (TextShape.h).
    auto chars = [](std::string_view s) { return text::decode(s).size(); };
    auto cutChars = [](const std::string& s, size_t n) { return s.substr(0, text::fittingPrefix(s, [&](std::string_view p) { return text::decode(p).size() <= n; })); };
    std::vector<std::string> lines;
    std::string cur;
    for (const text::Token& tok : text::tokens(t)) {
        std::string word = tok.text;
        while (chars(word) > static_cast<size_t>(kMaxChars)) {  // split a very long word
            if (!cur.empty()) { lines.push_back(cur); cur.clear(); }
            const std::string head = cutChars(word, kMaxChars);
            lines.push_back(head);
            word.erase(0, head.size());
        }
        if (word.empty()) continue;
        const size_t gap = cur.empty() || !tok.spaceBefore ? 0 : 1;
        if (!cur.empty() && chars(cur) + gap + chars(word) > static_cast<size_t>(kMaxChars)) { lines.push_back(cur); cur.clear(); }
        cur += (cur.empty() || !tok.spaceBefore ? "" : " ") + word;
    }
    if (!cur.empty()) lines.push_back(cur);
    if (lines.size() > static_cast<size_t>(kMaxLines)) {  // too long even wrapped: end the last line with "..."
        lines.resize(kMaxLines);
        std::string& last = lines.back();
        if (chars(last) > static_cast<size_t>(kMaxChars - 3)) last = cutChars(last, kMaxChars - 3);
        while (!last.empty() && last.back() == ' ') last.pop_back();
        last += "...";
    }
    return lines;
}

void StageIntroCard::open(std::string worldName, int lives, bool infiniteLives, std::string creator, std::string characterName) {
    lines_ = layoutName(worldName);
    world_ = std::move(worldName);
    lives_ = lives;
    infinite_ = infiniteLives;
    creator_ = std::move(creator);
    {
        const int want = character::index(characterName);
        selected_ = 0;
        for (size_t i = 0; i < roster_.size(); ++i)
            if (roster_[i] == want) selected_ = static_cast<int>(i);
    }
    chosen_.clear();
    worldLabel_.clear();
    frame_ = 0;
    sound_.clear();
    slidePrev_ = -1;
    slideDir_ = slideT_ = pendingStep_ = 0;
    arrowL_ = arrowR_ = startBtn_ = HitBox{};
    selecting_ = pendingPick_ = false;  // setSelecting turns the select on
    sincePick_ = -1;
}

std::string StageIntroCard::worldLabelFor(const std::string& levelName, const std::string& title) {
    if (levelName.empty() || !looksNumeric(levelName)) return {};
    if (title.find(levelName) != std::string::npos) return {};  // "World 1-3" as the title already says it
    return "WORLD " + levelName;
}

void StageIntroCard::step(int dir) {
    // The select wraps around both ends, as 2.1's does (FUN_0065f6c0 [C]); the non-blocking card stops at the ends (ours, as before).
    const int n = static_cast<int>(roster_.size());
    if (n < 2) return;
    const int to = selecting_ ? ((selected_ + dir) % n + n) % n : std::clamp(selected_ + dir, 0, n - 1);
    if (to == selected_) return;
    slidePrev_ = selected_;
    slideDir_ = dir;
    slideT_ = kSlideFrames;
    selected_ = to;
    chosen_ = character::kNames[static_cast<size_t>(roster_[static_cast<size_t>(to)])];
    sound_ = "MenuTok";
}

void StageIntroCard::pointer(int uiX, int uiY, bool click) {
    const float k = static_cast<float>(screenLayout().uiScale) / kit::scaleFor(screenLayout().outH);  // window-UI -> kit units
    const float px = uiX * k, py = uiY * k;
    ptrX_ = px;
    ptrY_ = py;
    if (!click || !selecting_) return;
    if (arrowL_.contains(px, py)) pendingStep_ = -1;
    else if (arrowR_.contains(px, py)) pendingStep_ = 1;
    else if (startBtn_.contains(px, py)) pendingPick_ = true;
}

StageIntroCard::Action StageIntroCard::update(const UiInput& in) {
    sound_.clear();
    if (slideT_ > 0) --slideT_;
    if (selecting_) {  // 2.1's select: Left / Right (or a click / tap on an arrow) switch, confirm / Start picks
        if (in.left || in.right) step(in.right ? 1 : -1);
        else if (pendingStep_) step(pendingStep_);
        if (in.confirm || pendingPick_) {
            selecting_ = false;
            sincePick_ = 0;
            chosen_ = character::kNames[static_cast<size_t>(roster_[static_cast<size_t>(selected_)])];
            sound_ = "SceneCut";  // Demo 2.1's stage intro sounds: StageIntroTitle, SceneCut, StageIntroCurtainOpen [C]
        }
    } else if (sincePick_ >= 0 && sincePick_ < kAfterPickFrames) {
        ++sincePick_;
    }
    pendingStep_ = 0;
    pendingPick_ = false;
    if (frame_ < kHoldFrames && ++frame_ == kTitleSoundFrame) sound_ = "StageIntroTitle";
    // A card clicking into place makes a small click (ours; the motion is abilities::cardInsertAnim).
    for (const CardPos& c : cardLayout(abilities_, kW, kH))
        if (frame_ - kCardStart - c.wait == abilities::kSnapTick) sound_ = "MenuTak";  // the confirm click [guess]
    const bool picked = !selecting_ && (sincePick_ < 0 || sincePick_ >= kAfterPickFrames);
    return frame_ >= kHoldFrames && picked ? Action::Done : Action::None;
}

// An infinity mark (two touching rings, 11 x 5 px, white, with the HUD text's soft shadow): "lives: infinite" (ours; the 8 px font
// has no such glyph).
static void drawInfinity(SDL_Renderer* r, int x, int y) {
    static const char* kRows[5] = {".###...###.", "#...#.#...#", "#....#....#", "#...#.#...#", ".###...###."};
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    for (int pass = 0; pass < 2; ++pass) {
        SDL_SetRenderDrawColor(r, pass == 0 ? 0 : 255, pass == 0 ? 0 : 255, pass == 0 ? 0 : 255, pass == 0 ? 0x90 : 0xFF);
        for (int row = 0; row < 5; ++row)
            for (int col = 0; col < 11; ++col)
                if (kRows[row][col] == '#') {
                    const SDL_Rect px{x + col + (pass == 0 ? 1 : 0), y + row + (pass == 0 ? 1 : 0), 1, 1};
                    SDL_RenderFillRect(r, &px);
                }
    }
}

// The zigzag edge of the intro's strips: a triangle wave of period 2 * kZigTooth and height kZigTeeth units, offset by `base`.
static constexpr int kZigTooth = 6, kZigTeeth = 4;
static int zigzagY(int x, int base) {
    const int p = ((x % (2 * kZigTooth)) + 2 * kZigTooth) % (2 * kZigTooth);
    return base + (p < kZigTooth ? p : 2 * kZigTooth - p) * kZigTeeth / kZigTooth;
}

// D4 stage intro, the 1.0 "Spotlight" look (Anthony picked mockup A, 2026-12-02: "way better"; the original card is the reference
// for WHAT it shows, the look is ours): the level's start view stays visible edge to edge under a light dim (the world pass draws
// it), a black strip with a zigzag edge along the top (the "WORLD 1-3" label when the level has one) and along the bottom, the
// title big in the style's own Mario letters and colours (kit::headline), the creator in a chip under it, the hero with "x lives"
// and the switch arrows in one row, the ability cartridges with their names, and the clear conditions beside them (above them on a
// narrow screen). It all eases in during the first frames of the 150 frame hold. Laid out on the kit canvas, so it follows the real
// screen (a 400 x 240 top screen, a 16:9 window).
void StageIntroCard::draw(SDL_Renderer* r, const UiSkin& skin) const {
    TextureCache& tex = skin.textures();
    kit::loadFonts(r);
    kit::setPixelFont(&skin);
    const kit::Canvas cv = kit::begin(r);
    const float cw = cv.w, ch = cv.h;
    // Rounded up: the masks reach the window's last pixel column / row (floored, a sliver of the stage showed there).
    const int W = static_cast<int>(std::ceil(cw)), H = static_cast<int>(std::ceil(ch));
    auto fill = [&](int x, int y, int w, int h, int a) {
        if (w <= 0 || h <= 0 || a <= 0) return;
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(r, 0, 0, 0, static_cast<Uint8>(std::min(a, 255)));
        const SDL_Rect rc{x, y, w, h};
        SDL_RenderFillRect(r, &rc);
    };
    // Ease-out (cubic) from 0 to 1 over `len` frames starting at `start`.
    auto ease = [&](int start, int len) {
        const float t = std::clamp(static_cast<float>(frame_ - start) / static_cast<float>(len), 0.0f, 1.0f);
        return 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
    };
    const float inStrip = ease(0, 10), inTitle = ease(3, 14), inChip = ease(9, 12), inHero = ease(13, 12);

    // The level under a light dim, a little darker behind the title so the letters always read.
    fill(0, 0, W, H, 60);
    constexpr int kWash = 70;
    for (int y = 0; y < kWash; y += 2) fill(0, y, W, 2, 90 * (kWash - y) / kWash);

    // The strips slide in from the top and bottom edges; their teeth point into the picture.
    constexpr int kTopH = 14, kBotH = 9;
    const int topB = kTopH - static_cast<int>(std::lround((1.0f - inStrip) * (kTopH + kZigTeeth)));
    const int botT = H - kBotH + static_cast<int>(std::lround((1.0f - inStrip) * (kBotH + kZigTeeth)));
    fill(0, 0, W, topB, 255);
    fill(0, botT, W, H - botT, 255);
    for (int x = 0; x < W; ++x) {
        const int z = zigzagY(x, 0);
        fill(x, topB, 1, z, 255);                                     // teeth hanging from the top strip
        fill(x, botT - (kZigTeeth - z), 1, kZigTeeth - z, 255);       // teeth standing on the bottom strip
    }
    if (!worldLabel_.empty() && topB > 2)
        kit::headline(r, worldLabel_, cw / 2, static_cast<float>(topB) - kTopH / 2.0f, 7.0f, cw - 32.0f, kit::HeadlineColours::Classic);

    // Title (the style's letters and colours) and the creator chip.
    constexpr int kMargin = 16;
    const std::string name = cleanForFont(world_).empty() ? std::string("Untitled level") : cleanForFont(world_);
    const kit::TitleFit title = kit::fitTitle(name, cw - 2.0f * kMargin, cv.pixel ? 14.0f : 20.0f, kit::Weight::Bold, 2);
    float y = kTopH + kZigTeeth + (cv.pixel ? 8.0f : 12.0f);
    {
        const kit::Opacity op(inTitle);
        float ty = y - (1.0f - inTitle) * 10.0f;  // drops into place
        for (const std::string& line : title.lines) {
            kit::headline(r, line, cw / 2, ty + kit::lineH(title.size) / 2, title.size * 0.85f, cw - 2.0f * kMargin);
            ty += kit::lineH(title.size) + 1;
        }
    }
    for (size_t i = 0; i < title.lines.size(); ++i) y += kit::lineH(title.size) + 1;
    if (!creator_.empty()) {
        const kit::Opacity op(inChip);
        constexpr float kChipH = 12, kChipText = 7;
        const std::string by = kit::fit(cleanForFont(creator_), kChipText, cw * 0.6f, kit::Weight::Bold);
        const float tw = kit::textW(by, kChipText, kit::Weight::Bold);
        const kit::FRect chip{std::round(cw / 2 - (tw + 20) / 2), std::round(y + 3), tw + 20, kChipH};
        kit::roundFill(r, chip, kChipH / 2, 0xC8101018);
        kit::icon(r, kit::Icon::Char, chip.x + 8, chip.cy(), 8, 0xFFFFFFFF, true);
        kit::textMid(r, by, chip.x + 14, chip.y, chip.h, kChipText, 0xFFFFFFFF, kit::Align::Left, kit::Weight::Bold);
        y = chip.y + chip.h;
    }

    // Where the cartridge row starts (its names under it on a big screen): the hero row sits in the middle of the space above it.
    const bool cardsShown = !cards_.frames.empty() && !abilities::cardsForFlags(abilities_).empty();
    const int cardH = abilities::cartridgeSize().h;
    const int labelH = cv.pixel ? 0 : 16;  // two lines of 5.5 u names (row 39: full names, never "...")
    const int cardTop = H - kBotH - kZigTeeth - 4 - labelH - cardH;
    // The row's right end (the same rule as the row below: 44 u apart while that fits, else fanned).
    int cardsRight = 0;
    if (cardsShown) {
        const int n = static_cast<int>(abilities::cardsForFlags(abilities_).size()), cardW = abilities::cartridgeSize().w;
        const int step = n <= 1 ? 44 : std::clamp((std::max(cardW, W - 16) - cardW) / (n - 1), 14, 44);
        cardsRight = W / 2 - ((n - 1) * step + cardW) / 2 + (n - 1) * step + cardW;
    }
    // The clear conditions go beside the row when there is room, else above it (and the hero row moves up for them).
    const float clearW = clearConds_.empty() ? 0.0f : clearui::introCardWidth(clearConds_);
    const float clearRoom = cw - 12.0f - static_cast<float>(cardsRight) - 10.0f;
    const bool clearBeside = !clearConds_.empty() && cardsShown && clearRoom >= clearW;
    const int clearAbove = clearConds_.empty() || clearBeside ? 0 : static_cast<int>(std::ceil(clearui::introCardHeight(clearConds_))) + 6;
    const int spaceBottom = (cardsShown ? cardTop : H - kBotH - kZigTeeth - 4) - clearAbove;
    // The hero being played, alone and a bit bigger (a whole-number scale: small sheets x2, big / HD ones x1), centred above the lives.
    // A change slides the new hero in from the side it was picked from while the old one slides out (kSlideFrames).
    auto heroSheet = [&](int pos, TextureCache*& cache) -> const SpriteSheet& {
        const int ci = roster_[static_cast<size_t>(std::clamp(pos, 0, static_cast<int>(roster_.size()) - 1))];
        const bool own = headTex_ && !styleHeads_[ci].frames.empty();  // the playing style's own sheet (NSMBU's Mario...)
        cache = own ? headTex_ : &tex;
        return own ? styleHeads_[ci] : heads_[ci].frames.empty() ? character_ : heads_[ci];
    };
    int heroH = 16, heroW = 12;
    {
        TextureCache* cache = nullptr;
        const SpriteSheet& sh = heroSheet(selected_, cache);
        if (!sh.frames.empty()) { heroH = sh.frames[0].h; heroW = sh.frames[0].w; }
    }
    // Beta 6 item 21 (Anthony: "Mario/Luigi drawn large, Toads small"): every hero on the row is drawn in the same form (the
    // small sheet's frame 0) at ONE scale, picked from the tallest hero on the row, so switching never jumps between x2 and x1
    // (NSMB: Mario 21 px, Luigi 20, Toad 23 used to be x1 / x2 / x1). The original draws every hero as an in-game sprite at the
    // same 1:1 scale [I]; the x2 for small sheets is ours.
    std::vector<int> rosterHeights{heroH};
    for (int pos = 0; pos < static_cast<int>(roster_.size()); ++pos) {
        TextureCache* cache = nullptr;
        const SpriteSheet& sh = heroSheet(pos, cache);
        if (!sh.frames.empty()) rosterHeights.push_back(sh.frames[0].h);
    }
    const int heroScale = heroScaleFor(rosterHeights);
    const int heroPxH = heroH * heroScale;
    // The hero stands in a box of one size for every style (b65, Anthony: the grey pill changed size per style): 24 x 26 sprite
    // pixels, the size of nearly every small sheet; only a taller sheet (Yoshi's Island, SML1: 32-34 px) makes it taller.
    const int tallest = *std::max_element(rosterHeights.begin(), rosterHeights.end());
    const int heroPxW = std::max(24, heroW) * heroScale, boxPxH = std::max(26, tallest) * heroScale;
    // The row: hero, then "x 5" (or "x" and an infinity mark), centred as one group; its middle halfway down the free space.
    constexpr float kLivesSize = 12;
    const float livesW = infinite_ ? kit::textW("x", kLivesSize, kit::Weight::Display) + 3 + 11
                                   : kit::textW("x" + std::to_string(lives_), kLivesSize, kit::Weight::Display);
    const int groupW = heroPxW + 6 + static_cast<int>(std::ceil(livesW));
    const int heroX = W / 2 - groupW / 2 + heroPxW / 2;  // the hero's centre
    const int midY = (static_cast<int>(y) + spaceBottom) / 2;
    const int rowY = midY + heroPxH / 2;  // his feet
    const float slide = slideT_ > 0 ? static_cast<float>(slideT_) / kSlideFrames : 0.0f;  // 1 -> 0
    const int slideDist = std::max(24, heroPxW + 8);
    const int heroLift = static_cast<int>(std::lround((1.0f - inHero) * 6.0f));  // rises into place with the fade
    auto drawHero = [&](int pos, int dx, float alpha) {
        TextureCache* cache = nullptr;
        const SpriteSheet& sh = heroSheet(pos, cache);
        SDL_Texture* t = sh.frames.empty() ? nullptr : cache->get(sh.image);
        if (t) SDL_SetTextureAlphaMod(t, static_cast<Uint8>(std::clamp(alpha * inHero, 0.0f, 1.0f) * 255.0f));
        drawSprite(r, *cache, sh, 0, heroX + dx, rowY + heroLift, hd_, heroScale);
        if (t) SDL_SetTextureAlphaMod(t, 255);
    };
    // A soft dark pad under the row so it reads on any level (wide enough for Left / Right prompts inside the pill).
    const bool padPrompt = PadPrompts::active;
    const std::string lkPrompt = padPrompt ? padButtonLabel(PadButton::DpadLeft, PadPrompts::style) : std::string("Left");
    const std::string rkPrompt = padPrompt ? padButtonLabel(PadButton::DpadRight, PadPrompts::style) : std::string("Right");
    const float promptSize = 5.5f;
    const bool arrows = selecting_;  // only the 2.1 select switches (b6-inputlock: the timed card takes no input)
    const float sidePromptW = arrows
        ? std::max(18.0f, std::max(kit::textW(lkPrompt, promptSize, kit::Weight::Bold), kit::textW(rkPrompt, promptSize, kit::Weight::Bold)))
        : 0.0f;
    {
        const kit::Opacity op(inHero * 0.55f);
        const float padW = static_cast<float>(groupW) + (arrows ? 2.0f * (sidePromptW + 24.0f) : 24.0f);
        const float padH = static_cast<float>(boxPxH + 14);
        kit::roundFill(r, {std::round(cw / 2 - padW / 2), std::round(midY - padH / 2.0f), padW, padH}, padH / 2, 0xA0000000);
    }
    if (slideT_ > 0 && slidePrev_ >= 0)
        drawHero(slidePrev_, static_cast<int>(std::lround(-slideDir_ * slideDist * (1.0f - slide))), slide);
    drawHero(selected_, static_cast<int>(std::lround(slideDir_ * slideDist * slide)), 1.0f);
    {
        const kit::Opacity op(inHero);
        const float lx = static_cast<float>(heroX + heroPxW / 2 + 6), lcy = static_cast<float>(midY + heroLift);
        if (infinite_) {
            const float xw = kit::textW("x", kLivesSize, kit::Weight::Display);
            kit::displayText(r, "x", lx, lcy - kLivesSize, 2 * kLivesSize, kLivesSize);
            drawInfinity(r, static_cast<int>(lx + xw + 3), static_cast<int>(lcy) - 2);
        } else {
            kit::displayText(r, "x" + std::to_string(lives_), lx, lcy - kLivesSize, 2 * kLivesSize, kLivesSize);
        }
    }
    arrowL_ = arrowR_ = startBtn_ = HitBox{};
    if (!styleLocked_.empty() && !styleLockedNote_.empty()) {
        // The style leaves these heroes out (SMB1 Reimagined: Mario only): a small greyed row of them under the hero, then the note.
        // It replaces the forced-hero note (same place; the style is the reason).
        const kit::Opacity op(inHero);
        int rowH = 0;
        std::vector<std::pair<const SpriteSheet*, TextureCache*>> sheets;
        for (const int ci : styleLocked_) {
            if (ci < 0 || ci >= 5) continue;
            const bool own = headTex_ && !styleHeads_[ci].frames.empty();
            const SpriteSheet& sh = own ? styleHeads_[ci] : heads_[ci];
            if (sh.frames.empty()) continue;
            sheets.push_back({&sh, own ? headTex_ : &tex});
            rowH = std::max(rowH, sh.frames[0].h);
        }
        constexpr int kGap = 22;
        const int top = midY + boxPxH / 2 + 9;
        const int feet = top + rowH;
        int hx = W / 2 - (static_cast<int>(sheets.size()) - 1) * kGap / 2;
        for (const auto& [sh, cache] : sheets) {
            SDL_Texture* t = cache->get(sh->image);
            if (t) { SDL_SetTextureColorMod(t, 70, 70, 70); SDL_SetTextureAlphaMod(t, static_cast<Uint8>(200 * std::clamp(inHero, 0.0f, 1.0f))); }
            drawSprite(r, *cache, *sh, 0, hx, feet, hd_, 1);
            if (t) { SDL_SetTextureColorMod(t, 255, 255, 255); SDL_SetTextureAlphaMod(t, 255); }
            hx += kGap;
        }
        kit::text(r, styleLockedNote_, static_cast<float>(W / 2), static_cast<float>(feet + 4), 8.0f, 0xFFFFE070, kit::Align::Center,
                  kit::Weight::Regular);
    } else if (roster_.size() == 1 && !forcedNote_.empty()) {  // the level forces this hero (Beta 5.1): say so under the row
        const kit::Opacity op(inHero);
        kit::text(r, forcedNote_, static_cast<float>(W / 2), static_cast<float>(midY + boxPxH / 2 + 8), 8.0f, 0xFFFFE070,
                  kit::Align::Center, kit::Weight::Regular);
    }
    if (arrows) {  // arrows at the ends of the row, key / pad words centred cleanly under them
        const kit::Opacity op(inHero);
        for (int side = -1; side <= 1; side += 2) {
            // 2.1's select wraps around (FUN_0065f6c0 [C]); the non-blocking card greys the arrow at an end.
            const bool can = selecting_ || (side < 0 ? selected_ > 0 : selected_ + 1 < static_cast<int>(roster_.size()));
            const int ax = W / 2 + side * (groupW / 2 + 12 + static_cast<int>(std::ceil(sidePromptW * 0.5f)));  // centre of the arrow + label
            SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(r, 0xFF, 0xFF, 0xFF, static_cast<Uint8>((can ? 255 : 80) * inHero));
            for (int c = 0; c < 5; ++c) {  // a 5 x 9 triangle, raised slightly so arrow + label centre vertically in the pill
                const SDL_Rect rc{side < 0 ? ax + 2 - c : ax - 2 + c, midY - 7 + c, 1, 9 - 2 * c};
                SDL_RenderFillRect(r, &rc);
            }
            kit::text(r, side < 0 ? lkPrompt : rkPrompt, static_cast<float>(ax), static_cast<float>(midY + 4.5f), promptSize,
                      can ? 0xFFEEEEEE : 0x80DDDDDD, kit::Align::Center, kit::Weight::Bold);
            HitBox& hb = side < 0 ? arrowL_ : arrowR_;  // generous: the arrow and its word (a finger on a phone / 3DS stylus)
            hb = HitBox{static_cast<float>(ax) - sidePromptW * 0.5f - 8.0f, static_cast<float>(midY - 12), sidePromptW + 16.0f, 28.0f};
        }
    }
    if (selecting_) {  // the pick: a primary kit pill "Play as <hero>" under the row (click / tap), its confirm key as a chip beside it
        const kit::Opacity op(inHero);
        const std::string who = character::displayName(character::kNames[static_cast<size_t>(roster_[static_cast<size_t>(selected_)])]);
        const std::string label = "Play as " + who;
        constexpr float kBtnH = 14.0f, kBtnText = 14.0f / 3;
        float widest = 0;  // one width for every hero (the longest name), so the button never resizes on a swap
        for (int h : roster_)
            widest = std::max(widest, kit::textW("Play as " + std::string(character::displayName(character::kNames[static_cast<size_t>(h)])), kBtnText, kit::Weight::Bold));
        const float bw = std::ceil(widest) + 26.0f;
        const float by = std::round(midY + (boxPxH + 14) / 2.0f + 5.0f);
        const kit::FRect br{std::round(cw / 2 - bw / 2), by, bw, kBtnH};
        const bool hov = br.contains(ptrX_, ptrY_);
        kit::button(r, anim::id("intro.pick"), br, label, true, {hov, false, true, false}, kit::Icon::Play, kBtnText);
        const std::string key = padPrompt ? padButtonLabel(PadButton::A, PadPrompts::style) : std::string("Enter");
        kit::chip(r, br.x + br.w + 4.0f, br.y + (kBtnH - 10.0f) / 2.0f, key);
        startBtn_ = HitBox{br.x, br.y, br.w, br.h};
    }
    // Ability cartridges: spin in, stand face-on, slide and click into place (abilities::cardInsertAnim), one after another from the middle.
    if (!cards_.frames.empty()) {
        SDL_Texture* t = tex.get(cards_.image);
        if (t) {
            SDL_SetTextureScaleMode(t, SDL_ScaleModeNearest);  // pixelated: crisp, never smoothed
            const std::vector<abilities::Card> cards = abilities::cardsForFlags(abilities_);
            const int n = static_cast<int>(cards.size());
            // The row always fits the screen: 44 u apart while that fits (the 40 u card + a 4 u gap), else the step shrinks so the cards overlap
            // like a fanned hand (never below 14 u; 14 cards on a 416 wide screen: 27 u, on 320: 19 u), centred, 8 u margins.
            const int cardW = abilities::cartridgeSize().w;
            const int avail = std::max(cardW, W - 16);
            const int step = n <= 1 ? 44 : std::clamp((avail - cardW) / (n - 1), 14, 44);
            const int x0 = W / 2 - ((n - 1) * step + cardW) / 2;
            const bool names = labelH > 0 && step >= cardW;  // each card's name under it, when the cards don't overlap
            int maxDim = 1;
            for (const SpriteFrame& f : cards_.frames) maxDim = std::max(maxDim, std::max(f.w, f.h));
            // a whole-number scale only (about 36 px tall): 1/k for big art, x k for small art, so every pixel stays square
            const float artScale = maxDim >= 36 ? 1.0f / static_cast<float>(std::max(1, static_cast<int>(std::lround(maxDim / 36.0)))) : static_cast<float>(36 / maxDim);
            for (int i = 0; i < n; ++i) {
                const int cx = x0 + i * step;
                const int age = frame_ - kCardStart - std::abs(W / 2 - (cx + 20)) / 0x14;
                if (age < 0) continue;
                const abilities::InsertPose pose = abilities::cardInsertAnim(age);
                SDL_SetTextureAlphaMod(t, static_cast<Uint8>(pose.alpha * 255.0f));
                const float turn = pose.done || age >= abilities::kSpin ? 0.0f : pose.turn;
                SDL_Rect drawn{cx, cardTop, cardW, cardH};
                abilities::drawImprovedCard(r, t, cards_, cards[static_cast<size_t>(i)], cx, cardTop - static_cast<int>(std::lround(pose.dy)), 1.0f, artScale, turn, &drawn);
                if (names && pose.done) {
                    // The full name (Anthony row 39: never "..."): two lines, smaller only when a word still does not fit.
                    const kit::TitleFit nm = kit::fitLabel(cards[static_cast<size_t>(i)].name, static_cast<float>(std::min(step, drawn.w) - 10), 5.5f, kit::Weight::Bold, 2, 0.7f);
                    float ly = static_cast<float>(cardTop + cardH + 2);
                    // ONE solid kit pill per label holding all its lines (light and dark: the kit's own text colour on the kit's
                    // window colour, so it reads over any background; Anthony: pale pills, white text, two stacked pills).
                    float tw = 0.0f;
                    for (const std::string& l : nm.lines) tw = std::max(tw, kit::textW(l, nm.size, kit::Weight::Bold));
                    const float lh = kit::lineH(nm.size), ph = lh * 2.0f + 1.0f;  // every pill the same height (two lines), text centred in it
                    ly += (2.0f - static_cast<float>(nm.lines.size())) * lh * 0.5f;
                    const float pw = std::min(tw + 8.0f, static_cast<float>(drawn.w)), pcx = static_cast<float>(drawn.x) + static_cast<float>(drawn.w) / 2.0f;  // centre = the drawn card centre
                    kit::captionBand(r, {pcx - pw / 2, static_cast<float>(cardTop + cardH + 2) - 0.5f, pw, ph}, 0.97f);
                    for (const std::string& l : nm.lines) {
                        kit::text(r, l, pcx, ly, nm.size, kit::look().text, kit::Align::Center, kit::Weight::Bold);
                        ly += lh;
                    }
                }
            }
            SDL_SetTextureAlphaMod(t, 0xFF);
        }
    }
    // The clear conditions (ours, MM2 "Collect 50 coins!"): beside the cartridges when the screen has room, else above them; fading
    // in with them.
    if (!clearConds_.empty()) {
        const float a = std::clamp(static_cast<float>(frame_ - kCardStart) / 16.0f, 0.0f, 1.0f);
        if (clearBeside)
            clearui::drawIntroCard(r, clearConds_, static_cast<float>(cardsRight) + 10.0f + clearRoom / 2, static_cast<float>(cardTop + cardH), a);
        else
            clearui::drawIntroCard(r, clearConds_, cw / 2, static_cast<float>((cardsShown ? cardTop : H - kBotH - kZigTeeth - 4) - 6), a);
    }
    kit::end(r);
}

// --- ResultBanner ---

void ResultBanner::open(Kind k, std::string exitLabel, std::string menuLabel) {
    kind_ = k;
    frame_ = 0;
    done_ = false;
    pendingClick_ = pendingMove_ = false;
    exitLabel_ = k == Kind::GameOver ? std::move(exitLabel) : std::string();
    menuLabel_ = exitLabel_.empty() ? std::string() : std::move(menuLabel);
    focus_ = 0;
    ptrX_ = ptrY_ = -1;
    px_ = py_ = -1;
    hit_.clear();
    rim_.hide();
    sound_.clear();
}

void ResultBanner::pointer(int x, int y, bool click) {
    const bool moved = ptrX_ >= 0 && (x != ptrX_ || y != ptrY_);
    ptrX_ = x;
    ptrY_ = y;
    pane::toKit(x, y, px_, py_);
    if (!choicesShown()) { if (click) pendingClick_ = true; return; }  // a click first shows the choice, as confirm does
    if (!moved && !click) return;
    for (size_t i = 0; i < hit_.size(); ++i) {
        if (!hit_[i].contains(px_, py_)) continue;
        if (static_cast<int>(i) != focus_) { focus_ = static_cast<int>(i); pendingMove_ = true; }
        if (click) pendingClick_ = true;
    }
}

ResultBanner::Action ResultBanner::update(const UiInput& in) {
    if (choices()) {  // single-stage GAME OVER: wait for Continue / the exit (no time-out)
        const bool click = pendingClick_, moved = pendingMove_;
        pendingClick_ = pendingMove_ = false;
        sound_.clear();
        if (moved) sound_ = MenuSound::Move;
        if (!choicesShown()) {
            if (in.confirm || click) frame_ = kHintAfter;  // the skip: the choice at once
            else ++frame_;
            return Action::None;
        }
        if (frame_ < kHintAfter + 20) ++frame_;  // the pills' fade-in
        if (in.cancel) { sound_ = MenuSound::Confirm; return Action::Exit; }
        const int n = buttonCount();
        if (in.left || in.up) { focus_ = (focus_ + n - 1) % n; sound_ = MenuSound::Move; }
        if (in.right || in.down) { focus_ = (focus_ + 1) % n; sound_ = MenuSound::Move; }
        if (in.confirm || click) {
            sound_ = MenuSound::Confirm;
            return focus_ == 0 ? Action::Continue : focus_ == 1 ? Action::Exit : Action::MainMenu;
        }
        return Action::None;
    }
    if (done_) return Action::Done;
    // GameStateTimeUp / GameStateGameOver::vfunction4: a jump or confirm press skips to the end (a click / tap too, ours).
    const bool click = pendingClick_;
    pendingClick_ = false;
    if (in.confirm || click) frame_ = holdFrames();
    else ++frame_;
    if (frame_ >= holdFrames()) done_ = true;
    return done_ ? Action::Done : Action::None;
}

void ResultBanner::draw(SDL_Renderer* r, const UiSkin& skin, const Hud& hud, bool ownBanner) const {
    fillBlack(r);
    // Hud::drawBanner centres on cy; the banners are 12 px tall, so cy = bottom - 6.
    if (ownBanner)
        hud.drawBanner(r, skin.textures(), kind_ == Kind::GameOver ? Hud::Banner::GameOver : Hud::Banner::TimeUp,
                       kW / 2, kBottomY - 6);
    kit::loadFonts(r);
    kit::setPixelFont(&skin);
    if (!ownBanner) {  // the style has no banner picture: its own letters, big (kit::headline), where the banner sits
        const kit::Canvas hc = kit::begin(r);
        const float k = static_cast<float>(screenLayout().uiScale) / hc.scale;  // menu-area UI units -> kit units
        kit::headline(r, kind_ == Kind::GameOver ? "GAME OVER" : "TIME UP", hc.w / 2,
                      (static_cast<float>(screenLayout().menuY) + kBottomY - 6) * k, 14.0f * k, hc.w - 16);
        kit::end(r);
    }
    if (frame_ < kHintAfter) return;
    // The "Continue" pill (ours): kit canvas over the whole output, centred under the banner.
    const kit::Canvas cv = kit::begin(r);
    if (choices()) {  // single-stage GAME OVER: Continue | <exit>, labelled pills in a row (stacked on a narrow screen)
        const kit::Opacity op(anim::reduceMotion() ? 1.0f : std::clamp((frame_ - kHintAfter) / 20.0f, 0.0f, 1.0f));
        const bool pixel = cv.pixel;
        const float bh = pixel ? 20.0f : 17.0f, W = std::min(cv.w - (pixel ? 12.0f : 32.0f), pixel ? 300.0f : 280.0f);
        std::vector<pane::Btn> bs{{"Continue", kit::Icon::Reset, false},
                                  {exitLabel_, menuLabel_.empty() ? kit::Icon::Home : kit::Icon::Exit, false}};
        if (!menuLabel_.empty()) bs.push_back({menuLabel_, kit::Icon::Home, false});
        const kit::FRect area{std::round((cv.w - W) / 2), std::round(cv.h * 0.58f), W, pane::buttonsHeight(bs, W, bh, 6)};
        const auto rects = pane::layoutButtons(bs, area, bh, 6, false);
        float total = 0;
        for (const kit::FRect& rc : rects) total = std::max(total, rc.r() - area.x);
        const float shift = rects.size() > 1 && rects[0].y == rects.back().y ? (W - total) / 2 : 0.0f;  // one row: centred
        hit_.clear();
        for (size_t i = 0; i < rects.size(); ++i) {
            kit::FRect rc = rects[i];
            rc.x += shift;
            hit_.push_back(rc);
            const bool hov = rc.contains(px_, py_);
            kit::button(r, anim::id("go.b", static_cast<uint32_t>(i) + 1), rc, bs[i].label, static_cast<int>(i) == focus_,
                        {hov, hov && pane::mouseHeld(), false, false}, bs[i].icon);
        }
        if (focus_ < static_cast<int>(hit_.size())) {
            rim_.to(hit_[static_cast<size_t>(focus_)], !rim_.shown());
            rim_.draw(r, kit::pressR(hit_[static_cast<size_t>(focus_)]), pixel);
        }
        const kit::Look& L = kit::look();
        kit::textMid(r, Prompt::fmt(pixel ? "{OK} select  {BACK} exit" : "{MOVE}  choose      {OK}  select      {BACK}  exit"), cv.w / 2,
                     cv.h - (pixel ? 14.0f : 18.0f), 9, pane::kSmall, L.textDim, kit::Align::Center, kit::Weight::Bold);
    } else {
        const kit::Look& L = kit::look();
        const kit::Opacity op(std::clamp((frame_ - kHintAfter) / 20.0f, 0.0f, 1.0f));
        const float h = cv.pixel ? 16.0f : 14.0f, ic = cv.pixel ? 10.0f : 7.0f, ts = pane::kSmall;
        const char* label = "Continue";
        const float w = 6 + ic + 4 + kit::textW(label, ts, kit::Weight::Bold) + 8;
        const kit::FRect pill{std::round(cv.w / 2 - w / 2), std::round(cv.h * 0.62f), w, h};
        kit::roundFill(r, pill, h / 2, kit::withAlpha(L.panelAlt, 0.9f));
        kit::roundFrame(r, pill, h / 2, cv.pixel ? 1.0f : 0.5f, L.rim);
        kit::icon(r, kit::Icon::Play, pill.x + 6 + ic / 2, pill.cy(), ic, L.accent, true);
        kit::textMid(r, label, pill.x + 6 + ic + 4, pill.y, pill.h, ts, L.text, kit::Align::Left, kit::Weight::Bold);
    }
    kit::end(r);
}

}  // namespace mvr
