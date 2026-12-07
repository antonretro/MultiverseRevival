#include "game/states/AdventureScreens.h"
#include "engine/platform/GamePad.h"
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include "engine/platform/Screen.h"
#include "engine/ui/Anim.h"
#include "game/levels/LevelLibrary.h"
#include "game/ui/Hud.h"
#include "engine/ui/Kit.h"
#include "engine/ui/Lang.h"

namespace mvr {

namespace {
using kit::FRect;
using kit::Icon;
constexpr float kSmall = 14.0f / 3, kBody = 17.0f / 3, kName = 7.5f;  // body ~17 px at 720p, small ~14 (b55: secondary text a little bigger)

// Clips drawing to a box (kit units: SDL scales the clip by the render scale) for as long as it lives.
struct ClipTo {
    SDL_Renderer* r;
    SDL_Rect old{0, 0, 0, 0};
    bool had = false;
    ClipTo(SDL_Renderer* rr, FRect b) : r(rr) {
        had = SDL_RenderIsClipEnabled(r) == SDL_TRUE;
        if (had) SDL_RenderGetClipRect(r, &old);
        const SDL_Rect c{static_cast<int>(std::ceil(b.x)), static_cast<int>(std::ceil(b.y)), static_cast<int>(std::floor(b.w)),
                         static_cast<int>(std::floor(b.h))};
        SDL_RenderSetClipRect(r, &c);
    }
    ~ClipTo() { SDL_RenderSetClipRect(r, had ? &old : nullptr); }
};

bool held() { return (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_LMASK) != 0; }

// The painted 16 x 16 icon inside a circle: a background disc, the pixels whose centre is inside it, a ring.
void circleAvatar(SDL_Renderer* r, const pixelart::Bitmap& b, uint32_t bg, float cx, float cy, float rad, kit::Argb ring) {
    const kit::Look& L = kit::look();
    kit::circle(r, cx, cy, rad + 1.6f, ring);
    kit::circle(r, cx, cy, rad + 0.6f, kit::argb(0xFFFFFF));
    kit::circle(r, cx, cy, rad, bg ? bg : L.panelAlt);
    if (b.w == 0) return;
    const float cell = rad * 2 / std::max(b.w, b.h) * 0.94f;
    const float ox = cx - cell * b.w / 2, oy = cy - cell * b.h / 2;
    for (int py = 0; py < b.h; ++py)
        for (int px = 0; px < b.w; ++px) {
            const pixelart::Colour c = b.get(px, py);
            if (pixelart::channel(c, 3) == 0) continue;
            const float mx = ox + (px + 0.5f) * cell - cx, my = oy + (py + 0.5f) * cell - cy;
            if (mx * mx + my * my > rad * rad) continue;
            const uint32_t rgb = (pixelart::channel(c, 0) << 16) | (pixelart::channel(c, 1) << 8) | pixelart::channel(c, 2);
            kit::fill(r, {ox + px * cell, oy + py * cell, cell + 0.02f, cell + 0.02f}, kit::argb(rgb));
        }
}

bool blank(const pixelart::Bitmap& b) {
    for (int y = 0; y < b.h; ++y)
        for (int x = 0; x < b.w; ++x)
            if (pixelart::channel(b.get(x, y), 3) != 0) return false;
    return true;
}

// Pop-in of the n-th thing after a screen opens (mockup popIn: 40 ms stagger, bouncy): alpha and a small rise.
struct Pop {
    float alpha = 1, dy = 0;
};
Pop popIn(float since, int n) {
    if (anim::reduceMotion()) return {};
    const float t = since - anim::stagger(n, 0.05f, 8);
    return {std::clamp(t / 0.14f, 0.0f, 1.0f), (1 - anim::kBack.at(std::clamp(t / 0.38f, 0.0f, 1.0f))) * 5};
}

// Shortens a hint to what fits: the long form, else the short one.
std::string hintFor(const std::string& longForm, const std::string& shortForm, float size, float maxW) {
    return kit::textW(longForm, size, kit::Weight::Bold) <= maxW ? longForm : kit::fit(shortForm, size, maxW, kit::Weight::Bold);
}
}  // namespace

// ================================================================ shared pieces

namespace advui {

void toKit(int x, int y, float& kx, float& ky) {
    const ScreenLayout& sl = screenLayout();
    const float k = static_cast<float>(sl.uiScale) / kit::scaleFor(sl.outH);
    kx = static_cast<float>(x + sl.menuX) * k;
    ky = static_cast<float>(y + sl.menuY) * k;
}

std::vector<std::string> wrapKit(std::string_view text, float size, float maxW, kit::Weight w) {
    std::vector<std::string> lines;
    std::string line, word;
    auto flushWord = [&] {
        if (word.empty()) return;
        const std::string trial = line.empty() ? word : line + " " + word;
        if (!line.empty() && kit::textW(trial, size, w) > maxW) {
            lines.push_back(line);
            line = word;
        } else {
            line = trial;
        }
        word.clear();
    };
    for (char c : text) {
        if (c == '\n') { flushWord(); lines.push_back(line); line.clear(); continue; }
        if (c == ' ') { flushWord(); continue; }
        word += c;
    }
    flushWord();
    if (!line.empty() || lines.empty()) lines.push_back(line);
    return lines;
}

std::string withCommas(long long v) {
    const bool neg = v < 0;
    const std::string s = std::to_string(neg ? -v : v);
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (i && (s.size() - i) % 3 == 0) out.push_back(',');
        out.push_back(s[i]);
    }
    return neg ? "-" + out : out;
}

struct Shell::Impl {
    float openAt = 0;
    kit::Layer layer;
    bool layered = false;
    FRect win;
    float pOpen = 1;
    bool backHover = false;
    bool compact = false;
};

Shell::Shell() : d_(std::make_unique<Impl>()) {}
Shell::~Shell() = default;
Shell::Shell(Shell&&) noexcept = default;
Shell& Shell::operator=(Shell&&) noexcept = default;

void Shell::open() { d_->openAt = anim::now(); }
float Shell::since() const { return anim::now() - d_->openAt; }

Frame Shell::begin(SDL_Renderer* r, const kit::Canvas& cv, std::string_view title, Icon icon, std::string_view chip, float maxW,
                   float maxH, bool backHover) {
    const kit::Look& L = kit::look();
    const float px1 = 1.0f / cv.scale;
    const float now = anim::now();
    d_->pOpen = anim::openProgress(now - d_->openAt);
    kit::scrim(r, 0.45f * anim::kOut.at(std::clamp((now - d_->openAt) / anim::tMove, 0.0f, 1.0f)));
    // The shared Back (kit::backButton, design pass sheet c) sits top-left; the window stays below it.
    const FRect backR = kit::backRect(cv.pixel);  // compact (the circle) on the 3DS canvas, as pane::Chrome
    const float topMin = backR.b() + 3;
    const float W = std::min(maxW, cv.w - 24), H = std::min(maxH, cv.h - topMin - 6);
    const float topH = 22, footH = 22;
    Frame f;
    f.win = {std::round((cv.w - W) / 2), std::round(std::max(topMin, (cv.h - H) / 2)), W, H};
    d_->win = f.win;
    // The open motion draws through an offscreen layer; not on the 3DS (a full-size target costs too much there) or under
    // Reduce motion: then the window is drawn directly (review fix).
#ifdef __3DS__
    d_->layered = false;
#else
    d_->layered = d_->pOpen < 1 && !anim::reduceMotion() && d_->layer.begin(r);
#endif
    kit::window(r, f.win);
    kit::roundFill(r, {f.win.x, f.win.b() - footH - kit::rWindow, W, footH + kit::rWindow}, kit::rWindow, L.panelAlt);
    kit::roundFill(r, {f.win.x, f.win.y, W, topH + kit::rWindow}, kit::rWindow, L.panelAlt);
    f.head = {f.win.x, f.win.y, W, topH};
    kit::stripedHeader(r, f.head, L.accent, kit::rWindow);  // solid accent + slow darker diagonal stripes (b55), like every menu
    kit::fill(r, {f.head.x, f.head.b() - 2.0f, W, 2.0f}, kit::mix(L.accent, kit::argb(0x000000), 0.55f));
    f.foot = {f.win.x, f.win.b() - footH, W, footH};
    f.body = {f.win.x, f.win.y + topH, W, H - topH - footH};
    kit::fill(r, {f.win.x, f.body.y - px1, W, px1}, L.border);
    kit::fill(r, {f.win.x, f.body.b(), W, px1}, L.border);
    kit::fill(r, f.body, L.window);
    // header: icon, title, label (Back is the shared pill top-left, drawn by end())
    const float cy = f.head.cy();
    f.back = backR;
    d_->backHover = backHover;
    d_->compact = cv.pixel;
    float x = f.win.x + 9;
    kit::icon(r, icon, x + 4.5f, cy, 9, kit::argb(0xFFFFFF), true);
    x += 9 + 4;
    kit::textMid(r, title, x, f.head.y, topH, 20.0f / 3, kit::argb(0xFFFFFF), kit::Align::Left, kit::Weight::Heavy);
    if (!chip.empty()) {
        const float cw = kit::textW(chip, kSmall, kit::Weight::Bold) + 8;
        const float cx = f.win.r() - 8 - cw;
        const float titleEnd = x + kit::textW(title, 20.0f / 3, kit::Weight::Heavy) + 8;
        if (cx > titleEnd) kit::chip(r, cx, cy - 5, chip, 0, kSmall);
    }
    return f;
}

void Shell::end(SDL_Renderer* r) {
    kit::roundFrame(r, d_->win, kit::rWindow, 1.0f / kit::canvas().scale, kit::look().rim);  // the glass rim over the strips
    if (d_->layered) d_->layer.end(r, anim::kOut.at(d_->pOpen), 0.94f + 0.06f * anim::kSnap.at(d_->pOpen), 0);
    kit::backButton(r, {d_->backHover, d_->backHover && (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_LMASK) != 0, false, false}, d_->compact);  // outside the open motion: Back never moves
}

}  // namespace advui

std::vector<std::string> wrapText(const std::string& text, size_t maxChars) {
    std::vector<std::string> lines;
    std::string line, word;
    auto flushWord = [&] {
        if (word.empty()) return;
        if (!line.empty() && line.size() + 1 + word.size() > maxChars) {
            lines.push_back(line);
            line.clear();
        }
        line += (line.empty() ? "" : " ") + word;
        word.clear();
    };
    for (char c : text) {
        if (c == '\n') { flushWord(); lines.push_back(line); line.clear(); continue; }
        if (c == ' ') { flushWord(); continue; }
        word += c;
    }
    flushWord();
    if (!line.empty()) lines.push_back(line);
    return lines;
}

void drawAvatarAt(SDL_Renderer* r, const pixelart::Bitmap& b, int x, int y, int scale) {
    bool painted = false;
    for (int py = 0; py < b.h; ++py)
        for (int px = 0; px < b.w; ++px) {
            const pixelart::Colour c = b.get(px, py);
            if (pixelart::channel(c, 3) == 0) continue;
            painted = true;
            SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
            SDL_SetRenderDrawColor(r, static_cast<Uint8>(pixelart::channel(c, 0)), static_cast<Uint8>(pixelart::channel(c, 1)),
                                   static_cast<Uint8>(pixelart::channel(c, 2)), 0xFF);
            SDL_Rect cell{x + px * scale, y + py * scale, scale, scale};
            SDL_RenderFillRect(r, &cell);
        }
    if (!painted) {
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(r, 0xFF, 0xFF, 0xFF, 0x60);
        SDL_Rect box{x, y, 16 * scale, 16 * scale};
        SDL_RenderDrawRect(r, &box);
    }
}

// The tip pop-up: a kit window near the top of the menu area (callers pass `y` in menu-area units).
void drawTipBox(SDL_Renderer* r, const UiSkin& skin, const std::string& title, const std::string& text, const std::string& hint,
                int y) {
    kit::loadFonts(r);
    kit::setPixelFont(&skin);
    const ScreenLayout& sl = screenLayout();
    const float k = static_cast<float>(sl.uiScale) / kit::scaleFor(sl.outH);
    const kit::Canvas cv = kit::begin(r);
    const kit::Look& L = kit::look();
    const float W = std::min(300.0f, cv.w - 24);
    const float icoW = 22, pad = 8, textW = W - icoW - pad - 8;
    const std::vector<std::string> lines = advui::wrapKit(text, kBody, textW);
    const float lh = kit::lineH(kBody) + 1;
    const float h = std::max(30.0f, pad + kit::lineH(kSmall) + 2 + lh * static_cast<float>(lines.size()) + (hint.empty() ? pad : kit::lineH(kSmall) + pad + 2));
    const FRect box{std::round((static_cast<float>(sl.menuX) + 208) * k - W / 2), std::round((static_cast<float>(sl.menuY) + static_cast<float>(y)) * k), W, h};
    kit::window(r, box);
    kit::roundFill(r, {box.x, box.y + 4, 2.5f, box.h - 8}, 1.2f, L.accent);
    const FRect ico{box.x + 9, box.y + pad, 14, 14};
    kit::circle(r, ico.cx(), ico.cy(), 7.5f, kit::withAlpha(L.accent, 0.22f));
    kit::icon(r, Icon::Info, ico.cx(), ico.cy(), 9, L.accent, true);
    const float tx = box.x + icoW + pad;
    kit::text(r, kit::fit(title, kSmall, textW, kit::Weight::Bold), tx, box.y + pad - 1, kSmall, L.accent, kit::Align::Left, kit::Weight::Bold);
    float ty = box.y + pad + kit::lineH(kSmall) + 1;
    for (const std::string& ln : lines) {
        kit::text(r, ln, tx, ty, kBody, L.text);
        ty += lh;
    }
    if (!hint.empty()) kit::text(r, kit::fit(hint, kSmall, textW, kit::Weight::Bold), box.r() - 8, box.b() - kit::lineH(kSmall) - 5, kSmall, L.textDim, kit::Align::Right, kit::Weight::Bold);
    kit::end(r);
}

// ================================================================ AdventureSlotScreen
// Layout (ours, D13): three file cards in a column over a kit window; the selected one shows its actions at the right.
// Up / down picks a file, left / right an action. Empty files read "New game".

void AdventureSlotScreen::open(const adventure::SaveStore& store, const adventure::Path& path, int focusSlot) {
    store_ = &store;
    path_ = &path;
    menu_ = UiMenu{};
    menu_.wrap = true;
    for (int s = 0; s < adventure::kSlots; ++s) {
        const bool used = store.slot(s).used;
        menu_.add(used ? "Continue" : "New game");
        menu_.add("Worlds", -1, used);
        menu_.add("Delete", -1, used);
    }
    menu_.add("Back");
    menu_.setFocus(std::clamp(focusSlot, 0, adventure::kSlots - 1) * kColumns);
    clicked_ = -1;
    sound_.clear();
    shell_.open();
    rim_.hide();
    hits_.valid = false;
}

int AdventureSlotScreen::slot() const {
    const int f = menu_.focus();
    return f < adventure::kSlots * kColumns ? f / kColumns : -1;
}

AdventureSlotScreen::Action AdventureSlotScreen::actionOf(int item) const {
    if (item >= adventure::kSlots * kColumns) return Action::Back;
    const int s = item / kColumns, c = item % kColumns;
    if (c == kWorlds) return Action::Worlds;
    if (c == kDelete) return Action::Delete;
    return store_ && store_->slot(s).used ? Action::Continue : Action::NewGame;
}

void AdventureSlotScreen::pointer(int x, int y, bool click) {
    if (classic_) { pointerClassic(x, y, click); return; }  // Options > Menu look: Classic
    const bool moved = x != lastX_ || y != lastY_;
    lastX_ = x;
    lastY_ = y;
    advui::toKit(x, y, ptrX_, ptrY_);
    if ((!moved && !click) || !hits_.valid) return;
    // A visible action button (the selected card's, or Back) is hit first; elsewhere on a card selects that file.
    const int sel = slot(), back = adventure::kSlots * kColumns;
    auto hitItem = [&](int i, const FRect& rc) {
        if (rc.w <= 0 || !rc.contains(ptrX_, ptrY_) || !menu_.items[static_cast<size_t>(i)].enabled) return false;
        if (i != menu_.focus()) { menu_.setFocus(i); hoverSound_ = MenuSound::Move; }
        if (click) clicked_ = i;
        return true;
    };
    if (hitItem(back, hits_.back)) return;
    for (int s = 0; s < adventure::kSlots; ++s)
        if (s == sel)
            for (int k = 0; k < kColumns; ++k)
                if (hitItem(s * kColumns + k, hits_.act[s][k])) return;
    for (int s = 0; s < adventure::kSlots; ++s)
        if (hits_.card[s].contains(ptrX_, ptrY_) && s != sel) {
            menu_.setFocus(s * kColumns);
            hoverSound_ = MenuSound::Move;
            return;
        }
}

AdventureSlotScreen::Action AdventureSlotScreen::update(const UiInput& in) {
    const int clicked = clicked_;
    clicked_ = -1;
    // A hover / click cue from pointer() plays once (the last frame's sound_ is never carried over: it would repeat).
    const std::string hover = hoverSound_;
    hoverSound_.clear();
    sound_.clear();
    if (clicked >= 0) {
        sound_ = MenuSound::Confirm;
        return actionOf(clicked);
    }
    sound_ = hover;
    const int f = menu_.focus(), back = adventure::kSlots * kColumns;
    const int s = f < back ? f / kColumns : adventure::kSlots, col = f < back ? f % kColumns : 0;
    auto enabled = [&](int i) { return i >= 0 && i < static_cast<int>(menu_.items.size()) && menu_.items[static_cast<size_t>(i)].enabled; };
    if (in.up || in.down) {  // files (and Back) top to bottom, keeping the column when that action exists
        const int ns = (s + (in.down ? 1 : -1) + adventure::kSlots + 1) % (adventure::kSlots + 1);
        int to = ns == adventure::kSlots ? back : ns * kColumns + col;
        if (!enabled(to)) to = ns == adventure::kSlots ? back : ns * kColumns;
        menu_.setFocus(to);
        sound_ = MenuSound::Move;
        return Action::None;
    }
    if ((in.left || in.right) && f < back) {  // actions of this file
        int c = col;
        for (int k = 0; k < kColumns; ++k) {
            c = (c + (in.right ? 1 : -1) + kColumns) % kColumns;
            if (enabled(s * kColumns + c)) break;
        }
        if (s * kColumns + c != f) { menu_.setFocus(s * kColumns + c); sound_ = MenuSound::Move; }
        return Action::None;
    }
    if (in.cancel) return Action::Back;
    if (in.confirm) {
        sound_ = MenuSound::Confirm;
        return actionOf(f);
    }
    return Action::None;
}

void AdventureSlotScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    kit::loadFonts(r);
    kit::setPixelFont(&skin);
    const kit::Canvas cv = kit::begin(r);
    const kit::Look& L = kit::look();
    const float px1 = 1.0f / cv.scale;
    int usedFiles = 0;
    if (store_)
        for (int s = 0; s < adventure::kSlots; ++s) usedFiles += store_->slot(s).used ? 1 : 0;
    const std::string chip = std::to_string(usedFiles) + " of " + std::to_string(adventure::kSlots) + " files used";
    const advui::Frame fr = shell_.begin(r, cv, "Classic Adventure", Icon::Flag, chip, 380, 216, hits_.back.contains(ptrX_, ptrY_));
    Hits h;
    h.back = fr.back;
    const float since = shell_.since();

    if (store_ && path_) {
        const int sel = slot(), n = adventure::kSlots;
        const float pad = 6, gap = 4;
        const float cardH = std::clamp((fr.body.h - 2 * pad - (n - 1) * gap) / n, 38.0f, 58.0f);
        const float y0 = fr.body.y + (fr.body.h - (n * cardH + (n - 1) * gap)) / 2;
        const int worlds = std::max(1, static_cast<int>(path_->worlds.size()));
        for (int s = 0; s < n; ++s) {
            const adventure::Slot& sl = store_->slot(s);
            const FRect c{fr.body.x + pad, y0 + s * (cardH + gap), fr.body.w - 2 * pad, cardH};
            h.card[s] = c;
            const Pop pop = popIn(since, s);
            kit::Opacity op(pop.alpha);
            const FRect cr = c.moved(0, pop.dy);
            const bool focused = sel == s, hov = c.contains(ptrX_, ptrY_);
            kit::shadow(r, cr, kit::rCard, focused ? 2 : 1);
            kit::roundFill(r, cr, kit::rCard, focused ? kit::mix(L.panel, L.accent, 0.13f) : L.panel);
            if (hov && !focused) kit::roundFill(r, cr, kit::rCard, kit::withAlpha(L.hover, 0.5f));
            kit::roundFrame(r, cr, kit::rCard, px1, focused ? kit::withAlpha(L.accent, 0.6f) : L.rim);
            if (focused) kit::roundFill(r, {cr.x, cr.y + 4, 2.5f, cr.h - 8}, 1.2f, L.accent);
            // File picture: the painted icon (or the character's face) in a circle, the file number on its corner.
            const float rad = std::min(17.0f, cr.h / 2 - 5), avx = cr.x + 11 + rad, avy = cr.cy();
            if (sl.used) {
                const pixelart::Bitmap& face = !blank(sl.avatar) ? sl.avatar : fallback_;
                circleAvatar(r, face, profile::avatarBgArgb(sl.avatarBg), avx, avy, rad, focused ? L.accent : kit::withAlpha(L.rim, 0.5f));
                if (face.w == 0) kit::textMid(r, sl.name.substr(0, 1), avx, avy - rad, rad * 2, 9, L.accent, kit::Align::Center, kit::Weight::Heavy);
            } else {
                kit::circle(r, avx, avy, rad + 0.6f, focused ? L.accent : kit::withAlpha(L.rim, 0.5f));
                kit::circle(r, avx, avy, rad, L.panelAlt);
                kit::icon(r, Icon::Plus, avx, avy, rad * 1.1f, focused ? L.accent : L.textDim);
            }
            {  // the file number on a ?-block (design pass Mario touch): gold square, dark rim, white number; a little hop on focus
                const float bs = 10.5f, hop = focused ? 1.0f : 0.0f;
                const FRect qb{avx - rad * 0.72f - bs / 2, avy - rad * 0.78f - bs / 2 - hop, bs, bs};
                kit::roundFill(r, qb.inset(-0.8f), 2.2f, kit::argb(0x8A4B00));
                kit::roundFill(r, qb, 1.6f, kit::argb(0xF8B818));
                for (float dx : {1.6f, bs - 1.6f})
                    for (float dy : {1.6f, bs - 1.6f}) kit::circle(r, qb.x + dx, qb.y + dy, 0.55f, kit::argb(0x8A4B00));  // rivets
                kit::textMid(r, std::to_string(s + 1), qb.cx(), qb.y, qb.h, 6.0f, kit::argb(0xFFFFFF), kit::Align::Center, kit::Weight::Heavy);
            }

            const float actW = 58;
            const float tx = avx + rad + 10, textR = cr.r() - 8 - (focused ? actW + 14 : 0);  // 14: the New game button is 4 wider and needs a gap
            // The actions of the selected file.
            const float aX = cr.r() - 8 - actW;
            if (focused) {
                if (sl.used) {
                    const float bh = std::clamp((cr.h - 8 - 2 * 2.5f) / 3, 11.0f, 15.0f);
                    const float ay = cr.cy() - (3 * bh + 5) / 2;
                    struct Act { const char* label; Icon g; };
                    const Act acts[kColumns] = {{"Continue", Icon::Play}, {"Worlds", Icon::Goal}, {"Delete", Icon::Trash}};
                    for (int k = 0; k < kColumns; ++k) {
                        const FRect b{aX, ay + k * (bh + 2.5f), actW, bh};
                        h.act[s][k] = b;
                        kit::button(r, anim::id("adv.act", static_cast<uint32_t>(s * kColumns + k) + 1), b, acts[k].label, k == kPlay,
                                    {b.contains(ptrX_, ptrY_), false, false, false}, acts[k].g, kSmall);
                        // Delete's danger edge follows the button's own shape (pill / rounded: pressR), on its edge, not
                        // a square box (Anthony, ship 64: "why is delete like this").
                        if (k == kDelete) kit::roundFrame(r, b, kit::pressR(b), px1, kit::withAlpha(L.danger, 0.55f));
                    }
                } else {
                    const FRect b{aX - 4, cr.cy() - 8, actW + 4, 16};
                    h.act[s][kPlay] = b;
                    kit::button(r, anim::id("adv.act", static_cast<uint32_t>(s * kColumns) + 1), b, "New game", true,
                                {b.contains(ptrX_, ptrY_), false, false, false}, Icon::Plus, kSmall);
                }
            }
            const float contentH = kit::lineH(kName) + 1 + kit::lineH(kBody) + 2 + kit::lineH(kBody) + 3 + 4;
            float ty = cr.cy() - contentH / 2;
            if (!sl.used) {
                kit::text(r, "Empty file", tx, ty, kName, focused ? L.text : L.textSoft, kit::Align::Left, kit::Weight::Heavy);
                // The whole sentence when it fits, else a shorter one (never cut off mid-word at 400x240).
                std::string hint = "Start a new adventure at World 1-1";
                for (const char* alt : {"New adventure: World 1-1", "Start at World 1-1", "World 1-1"})
                    if (kit::textW(hint, kBody) > textR - tx) hint = alt;
                kit::text(r, kit::fit(hint, kBody, textR - tx), tx, ty + kit::lineH(kName) + 2, kBody, L.textDim);
                continue;
            }
            // Name (+ All clear badge), where the file stands, lives / coins / score, the world bar with time and date.
            const std::string nm = kit::fit(sl.name, kName, textR - tx - (sl.finished ? 52.0f : 0.0f), kit::Weight::Heavy);
            kit::text(r, nm, tx, ty, kName, L.text, kit::Align::Left, kit::Weight::Heavy);
            if (sl.finished) {
                const float bx = tx + kit::textW(nm, kName, kit::Weight::Heavy) + 5, bw = kit::textW("ALL CLEAR", 11.0f / 3, kit::Weight::Heavy) + 8;
                kit::badge(r, {bx, ty + (kit::lineH(kName) - 9) / 2, bw, 9}, "ALL CLEAR", L.ok, L.inkDark);
            }
            ty += kit::lineH(kName) + 1;
            kit::text(r, kit::fit(sl.finished ? "Every world cleared" : sl.progressText(*path_), kBody, textR - tx), tx, ty, kBody, L.textSoft);
            ty += kit::lineH(kBody) + 2;
            {
                float x = tx;
                struct Stat { Icon g; std::string v; kit::Argb c; };
                const Stat stats[3] = {{Icon::Heart, std::to_string(sl.lives), L.danger}, {Icon::Coin, std::to_string(sl.coins), L.warn},
                                       {Icon::Star, advui::withCommas(sl.score), L.accent}};
                for (const Stat& st : stats) {
                    const float w = 6 + 3 + kit::textW(st.v, kBody, kit::Weight::Bold);
                    if (x + w > textR) break;
                    kit::icon(r, st.g, x + 3, ty + kit::lineH(kBody) / 2, 6.5f, st.c, true);
                    kit::text(r, st.v, x + 9, ty, kBody, L.text, kit::Align::Left, kit::Weight::Bold);
                    x += w + 8;
                }
            }
            ty += kit::lineH(kBody) + 3;
            // World progress: one segment per world, filled when every course in it is cleared, accent for the current one.
            const int at = std::max(0, path_->indexOf(sl.course));
            const int shown = std::min(worlds, 12);
            const float segW = std::min(9.0f, 72.0f / static_cast<float>(shown));
            for (int w = 0; w < shown; ++w) {
                bool all = !path_->worlds[static_cast<size_t>(w)].courses.empty(), here = false;
                for (int ci : path_->worlds[static_cast<size_t>(w)].courses) {
                    all = all && sl.hasCleared(path_->courses[static_cast<size_t>(ci)].stem);
                    here = here || ci == at;
                }
                const kit::Argb col = all ? L.ok : (here && !sl.finished) ? L.accent : kit::mix(L.border, L.textDim, 0.35f);
                kit::roundFill(r, {tx + w * (segW + 2), ty, segW, 4}, 2, col);
            }
            std::string when = adventure::formatPlayTime(sl.playSeconds);
            if (sl.lastPlayed > 0) when += "   " + formatDate(sl.lastPlayed);
            const float wx = tx + shown * (segW + 2) + 6;
            kit::text(r, kit::fit(when, kSmall, textR - wx), wx, ty - (kit::lineH(kSmall) - 4) / 2, kSmall, L.textDim);
        }
    }
    // The one focus rim glides to the focused button (or Back).
    {
        const int f = menu_.focus(), back = adventure::kSlots * kColumns;
        const FRect target = f >= back ? h.back : h.act[f / kColumns][f % kColumns];
        if (target.w > 0) {
            rim_.to(target, !rim_.shown());
            rim_.draw(r, f >= back ? h.back.h / 2 : kit::rSmall, cv.pixel);  // Back is a pill
        } else {
            rim_.hide();
        }
    }
    {  // footer: key hints
        const float avail = fr.foot.w - 16;
        kit::textMid(r, hintFor(Prompt::fmt("{MOVE}  file / action      {OK}  choose      {BACK}  back"), Prompt::fmt("{MOVE} file  {OK} choose  {BACK} back"), kSmall, avail),
                     fr.foot.x + 8, fr.foot.y, fr.foot.h, kSmall, L.textDim, kit::Align::Left, kit::Weight::Bold);
    }
    shell_.end(r);
    h.valid = true;
    hits_ = h;
    kit::end(r);
}

// ================================================================ WorldSelectScreen
// World cards (number or lock, name, progress bar, cleared / total) on the left, the focused world's courses on the right.

void WorldSelectScreen::open(const adventure::Slot& slot, const adventure::Path& path) {
    slot_ = &slot;
    path_ = &path;
    unlocked_ = std::max(1, adventure::unlockedWorlds(slot, path));
    list_ = ListView{};
    list_.visible = 12;
    list_.rows.clear();
    list_.colours.clear();
    int focus = 0;
    for (size_t w = 0; w < path.worlds.size(); ++w) {
        const adventure::World& wd = path.worlds[w];
        const bool open = static_cast<int>(w) < unlocked_;
        int done = 0;
        for (int c : wd.courses) done += slot.hasCleared(path.courses[static_cast<size_t>(c)].stem) ? 1 : 0;
        std::string row = wd.name + "   " + std::to_string(done) + " / " + std::to_string(wd.courses.size());
        if (!open) row = wd.name + "   (locked)";
        list_.rows.push_back(row);
        list_.colours.push_back(open ? 0u : 0xFF707070u);
        if (open) focus = static_cast<int>(w);
    }
    list_.setFocus(focus);
    clicked_ = backClicked_ = false;
    scroll_ = 0;
    scrolledFor_ = -1;
    sound_.clear();
    shell_.open();
    rim_.hide();
    hits_.valid = false;
}

int WorldSelectScreen::course() const {
    if (!path_ || path_->worlds.empty()) return 0;
    const adventure::World& w = path_->worlds[static_cast<size_t>(std::clamp(list_.focus(), 0, static_cast<int>(path_->worlds.size()) - 1))];
    const int at = slot_ ? path_->indexOf(slot_->course) : -1;
    for (int c : w.courses)
        if (c == at) return c;
    return w.courses.empty() ? 0 : w.courses.front();
}

void WorldSelectScreen::pointer(int x, int y, bool click) {
    if (classic_) { pointerClassic(x, y, click); return; }  // Options > Menu look: Classic
    const bool moved = x != lastX_ || y != lastY_;
    lastX_ = x;
    lastY_ = y;
    advui::toKit(x, y, ptrX_, ptrY_);
    if (!hits_.valid || (!moved && !click)) return;
    if (click && hits_.back.contains(ptrX_, ptrY_)) { backClicked_ = true; return; }
    if (click && hits_.edit.w > 0 && hits_.edit.contains(ptrX_, ptrY_)) { editRequested_ = true; return; }  // Open in Editor
    if (hits_.play.w > 0 && hits_.play.contains(ptrX_, ptrY_)) {
        if (click) clicked_ = true;
        return;
    }
    if (!hits_.list.contains(ptrX_, ptrY_) || list_.rows.empty()) return;
    for (size_t i = 0; i < hits_.rows.size(); ++i)
        if (hits_.rows[i].contains(ptrX_, ptrY_)) {
            if (static_cast<int>(i) != list_.focus()) {
                list_.setFocus(static_cast<int>(i));
                hoverSound_ = MenuSound::Move;
            }
            if (click) clicked_ = true;
            return;
        }
}

void WorldSelectScreen::wheel(int dy) {
    if (!hits_.valid) return;
    scroll_ -= static_cast<float>(dy) * 21;
    scroll_ = std::max(0.0f, scroll_);  // the upper bound is applied by draw(), which knows the content height
}

WorldSelectScreen::Action WorldSelectScreen::update(const UiInput& in) {
    const bool clicked = clicked_, backClicked = backClicked_;
    clicked_ = backClicked_ = false;
    // A hover / click cue from pointer() plays once (the last frame's sound_ is never carried over: it would repeat).
    const std::string hover = hoverSound_;
    hoverSound_.clear();
    sound_.clear();
    if (in.cancel || backClicked) return Action::Back;
    if (editRequested_) {  // Open in Editor: an unlocked world's course (a locked world stays a surprise)
        editRequested_ = false;
        if (list_.rows.empty() || list_.focus() >= unlocked_) {
            sound_ = "Bump";
            return Action::None;
        }
        sound_ = MenuSound::Confirm;
        return Action::Edit;
    }
    if ((in.confirm || clicked) && !list_.rows.empty()) {
        if (list_.focus() >= unlocked_) {
            sound_ = "Bump";  // a locked world (ours: the block bump sound)
            return Action::None;
        }
        sound_ = MenuSound::Confirm;
        return Action::Play;
    }
    sound_ = list_.update(in) ? std::string(MenuSound::Move) : hover;
    return Action::None;
}

void WorldSelectScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    kit::loadFonts(r);
    kit::setPixelFont(&skin);
    const kit::Canvas cv = kit::begin(r);
    const kit::Look& L = kit::look();
    const float px1 = 1.0f / cv.scale;
    std::string chip;
    if (path_ && slot_) {
        int done = 0, all = 0;
        for (const adventure::Course& c : path_->courses) { ++all; done += slot_->hasCleared(c.stem) ? 1 : 0; }
        chip = std::to_string(done) + " of " + std::to_string(all) + " courses cleared";
    }
    const advui::Frame fr = shell_.begin(r, cv, "Select World", Icon::Goal, chip, 380, 216, hits_.back.contains(ptrX_, ptrY_));
    Hits h;
    h.back = fr.back;
    const float since = shell_.since();
    if (path_ && slot_ && !path_->worlds.empty()) {
        const int n = static_cast<int>(path_->worlds.size()), focus = list_.focus();
        const float pad = 6, gap = 2.5f;
        const FRect list{fr.body.x + pad, fr.body.y + pad, std::clamp(fr.body.w * 0.42f, 124.0f, 164.0f), fr.body.h - 2 * pad};
        h.list = list;
        const float rowH = n <= 8 ? std::min(21.0f, (list.h - (n - 1) * gap) / static_cast<float>(n)) : 19.0f;
        const float contentH = static_cast<float>(n) * (rowH + gap) - gap, maxScroll = std::max(0.0f, contentH - list.h);
        // keep the focused world in view, only when the focus moved (the wheel scrolls freely past it, review fix)
        if (focus != scrolledFor_) {
            scrolledFor_ = focus;
            const float top = static_cast<float>(focus) * (rowH + gap), bottom = top + rowH;
            if (top < scroll_) scroll_ = top;
            if (bottom > scroll_ + list.h) scroll_ = bottom - list.h;
        }
        scroll_ = std::clamp(scroll_, 0.0f, maxScroll);
        const float sc = anim::ease(anim::id("adv.wscroll"), scroll_, anim::kGentle);
        h.rows.assign(static_cast<size_t>(n), FRect{});
        {
            ClipTo clip(r, list.inset(-3, 0));
            for (int i = 0; i < n; ++i) {
                const adventure::World& wd = path_->worlds[static_cast<size_t>(i)];
                const FRect rc{list.x, list.y + static_cast<float>(i) * (rowH + gap) - sc, list.w, rowH};
                h.rows[static_cast<size_t>(i)] = rc;
                if (rc.b() < list.y - 2 || rc.y > list.b() + 2) continue;
                const Pop pop = popIn(since, i);
                kit::Opacity op(pop.alpha);
                const FRect cr = rc.moved(0, pop.dy);
                const bool open = i < unlocked_, foc = i == focus, hov = rc.contains(ptrX_, ptrY_) && list.contains(ptrX_, ptrY_);
                int done = 0;
                for (int c : wd.courses) done += slot_->hasCleared(path_->courses[static_cast<size_t>(c)].stem) ? 1 : 0;
                const int total = static_cast<int>(wd.courses.size());
                const bool complete = total > 0 && done == total;
                kit::roundFill(r, cr, kit::rCard, foc ? kit::mix(L.panel, L.accent, 0.13f) : L.panel);
                if (hov && !foc) kit::roundFill(r, cr, kit::rCard, kit::withAlpha(L.hover, 0.5f));
                kit::roundFrame(r, cr, kit::rCard, px1, foc ? kit::withAlpha(L.accent, 0.6f) : L.rim);
                if (foc) kit::roundFill(r, {cr.x, cr.y + 3, 2.5f, cr.h - 6}, 1.2f, L.accent);
                // number disc / tick / lock
                const float dr = std::min(7.5f, cr.h / 2 - 3), dx = cr.x + 6 + dr;
                kit::circle(r, dx, cr.cy(), dr, complete ? L.ok : L.panelAlt);
                if (!open) kit::icon(r, Icon::Lock, dx, cr.cy(), dr * 1.25f, L.iconOff, true);
                else if (complete) kit::icon(r, Icon::Check, dx, cr.cy(), dr * 1.3f, L.inkDark, true);
                else kit::textMid(r, std::to_string(wd.number), dx, cr.cy() - dr, dr * 2, 5.6f, foc ? L.accent : L.text, kit::Align::Center, kit::Weight::Heavy);
                const float tx = dx + dr + 6;
                const std::string right = open ? std::to_string(done) + " / " + std::to_string(total) : "Locked";
                const float rw = kit::textW(right, kSmall, kit::Weight::Bold);
                const float barW = cr.r() - 8 - tx;
                const float blockH = kit::lineH(5.2f) + 2.5f + 2.4f;
                const float by = cr.cy() - blockH / 2;
                kit::text(r, kit::fit(wd.name, 5.2f, barW - rw - 6, kit::Weight::Bold), tx, by, 5.2f, open ? L.text : L.textDim, kit::Align::Left, kit::Weight::Bold);
                kit::text(r, right, cr.r() - 8, by + (kit::lineH(5.2f) - kit::lineH(kSmall)) / 2, kSmall, open ? L.textSoft : L.textDim, kit::Align::Right, kit::Weight::Bold);
                const float barY = by + kit::lineH(5.2f) + 2.5f;
                kit::roundFill(r, {tx, barY, barW, 2.4f}, 1.2f, L.border);
                if (open && total > 0 && done > 0) kit::roundFill(r, {tx, barY, std::max(2.4f, barW * static_cast<float>(done) / static_cast<float>(total)), 2.4f}, 1.2f, complete ? L.ok : L.accent);
            }
        }
        if (maxScroll > 0) {  // thin scroll thumb on the list's edge
            const float th = std::max(12.0f, list.h * list.h / contentH);
            const float ty = list.y + (list.h - th) * (sc / maxScroll);
            kit::roundFill(r, {list.r() + 1.5f, ty, 1.6f, th}, 0.8f, kit::withAlpha(L.textDim, 0.7f));
        }
        // ---- the focused world
        const FRect pn{list.r() + 8, fr.body.y + pad, fr.body.r() - pad - (list.r() + 8), fr.body.h - 2 * pad};
        kit::panel(r, pn);
        const adventure::World& w = path_->worlds[static_cast<size_t>(std::clamp(focus, 0, n - 1))];
        const bool open = focus < unlocked_;
        int done = 0;
        for (int c : w.courses) done += slot_->hasCleared(path_->courses[static_cast<size_t>(c)].stem) ? 1 : 0;
        const FRect head{pn.x, pn.y, pn.w, 22};
        kit::headerStrip(r, {head.x + px1, head.y + px1, head.w - 2 * px1, head.h});
        kit::text(r, kit::fit(w.name, 8, pn.w - 100, kit::Weight::Heavy), pn.x + 9, head.cy() - kit::lineH(8) / 2, 8, L.text, kit::Align::Left, kit::Weight::Heavy);
        {
            const std::string c = open ? std::to_string(done) + " of " + std::to_string(w.courses.size()) + " cleared" : "Locked";
            const float cw = kit::textW(c, kSmall, kit::Weight::Bold) + 8;
            kit::chip(r, pn.r() - 8 - cw, head.cy() - 5, c, open && done == static_cast<int>(w.courses.size()) && done > 0 ? L.ok : kit::Argb(0), kSmall);
        }
        // courses: as many rows as fit, the next course kept in view
        const float footH = 28;
        const FRect rowsArea{pn.x + 6, head.b() + 4, pn.w - 12, pn.h - head.h - footH - 8};
        const float cRow = 15;
        const int cn = static_cast<int>(w.courses.size()), fit = std::max(1, static_cast<int>(rowsArea.h / cRow));
        int nextAt = -1;
        for (int k = 0; k < cn; ++k)
            if (path_->courses[static_cast<size_t>(w.courses[static_cast<size_t>(k)])].stem == slot_->course && !slot_->finished) nextAt = k;
        int first = 0;
        if (cn > fit) first = std::clamp(nextAt < 0 ? 0 : nextAt - fit / 2, 0, cn - fit);
        {
            ClipTo clip(r, rowsArea);
            for (int k = first; k < std::min(cn, first + fit); ++k) {
                const adventure::Course& co = path_->courses[static_cast<size_t>(w.courses[static_cast<size_t>(k)])];
                const bool cleared = slot_->hasCleared(co.stem), next = k == nextAt;
                const FRect rc{rowsArea.x, rowsArea.y + static_cast<float>(k - first) * cRow, rowsArea.w, cRow - 1.5f};
                if (next && open) kit::roundFill(r, rc, kit::rSmall, kit::withAlpha(L.accent, 0.16f));
                const kit::Argb tc = !open ? L.textDim : cleared ? L.text : next ? L.text : L.textSoft;
                if (!open) kit::icon(r, Icon::Lock, rc.x + 7, rc.cy(), 7, L.iconOff);
                else if (cleared) kit::icon(r, Icon::Check, rc.x + 7, rc.cy(), 8, L.ok, true);
                else if (next) kit::icon(r, Icon::Play, rc.x + 7, rc.cy(), 8, L.accent, true);
                else kit::circle(r, rc.x + 7, rc.cy(), 1.5f, L.textDim);
                kit::textMid(r, kit::fit(co.label, kBody, rc.w - 80), rc.x + 17, rc.y, rc.h, kBody, tc, kit::Align::Left, kit::Weight::Bold);
                if (open && (cleared || next)) {
                    const char* tag = cleared ? "CLEARED" : "NEXT";
                    const float bw = kit::textW(tag, 11.0f / 3, kit::Weight::Heavy) + 8;
                    kit::badge(r, {rc.r() - 4 - bw, rc.cy() - 4.5f, bw, 9}, tag, cleared ? kit::withAlpha(L.ok, 0.9f) : L.accent, cleared ? L.inkDark : L.accentText);
                }
            }
        }
        if (cn > fit) kit::text(r, "+" + std::to_string(cn - fit) + " more courses", rowsArea.cx(), rowsArea.b() - kit::lineH(kSmall) + 1, kSmall, L.textDim, kit::Align::Center, kit::Weight::Bold);
        // play
        const FRect foot{pn.x, pn.b() - footH, pn.w, footH};
        kit::divider(r, foot.x, foot.y, foot.w);
        const std::string note = open ? "Starts at " + path_->courses[static_cast<size_t>(course())].label
                                      : (focus > 0 ? "Clear " + path_->worlds[static_cast<size_t>(focus - 1)].name + " first" : "Locked");
        kit::textMid(r, kit::fit(note, kBody, pn.w - 160), foot.x + 9, foot.y, foot.h, kBody, L.textSoft, kit::Align::Left, kit::Weight::Bold);
        const FRect pb{pn.r() - 8 - 68, foot.cy() - 8, 68, 16};
        kit::button(r, anim::id("adv.play"), pb, open ? "Play" : "Locked", open, {pb.contains(ptrX_, ptrY_), false, false, !open}, open ? Icon::Play : Icon::Lock, kBody);
        h.play = pb;
        // Edit (Open in Editor, ours): the world's course in the editor as a MyLevels copy; also key E / pad X.
        const FRect eb{pb.x - 4 - 56, pb.y, 56, 16};
        kit::button(r, anim::id("adv.edit"), eb, "Edit", false, {open && eb.contains(ptrX_, ptrY_), false, false, !open}, Icon::Pencil, kBody);
        h.edit = eb;
        // the rim marks the focused world
        if (focus >= 0 && static_cast<size_t>(focus) < h.rows.size()) {
            rim_.to(h.rows[static_cast<size_t>(focus)], !rim_.shown());
            ClipTo clip(r, list.inset(-3, 0));
            rim_.draw(r, kit::rCard, cv.pixel);
        }
    }
    kit::textMid(r, hintFor(Prompt::fmt("{MOVE}  world      {OK}  play      {X:E}  edit      {BACK}  back"), Prompt::fmt("{MOVE} world  {OK} play  {X:E} edit  {BACK} back"), kSmall, fr.foot.w - 16),
                 fr.foot.x + 8, fr.foot.y, fr.foot.h, kSmall, L.textDim, kit::Align::Left, kit::Weight::Bold);
    shell_.end(r);
    h.valid = true;
    hits_ = h;
    kit::end(r);
}

// ================================================================ ChangelogScreen (kept from D13a, the version that shipped)
namespace {
constexpr int kW = Hud::kScreenW;  // textArea(): the old bitmap window's width
}  // namespace

// --- ChangelogScreen ---

void ChangelogScreen::open(Mode mode, const std::string& version, const std::vector<changelog::Entry>& entries) {
    mode_ = mode;
    std::vector<std::string> lines;
    size_t intro = 0;  // the welcome's own lines before the version entries
    if (mode == Mode::Welcome) {
        title_ = "Welcome!";
        lines = {"Welcome to Multiverse Revival " + version + ".",
                 "",
                 "ADVENTURE  1-1 to 8-4, with save files",
                 "LEVELS  600+ levels, yours and online",
                 "EDITOR  build and share your levels",
                 "OPTIONS  controls, profile, What's new",
                 "",
                 "HOW TO PLAY  walk and jump to the flag, stomp enemies from above, grab coins and power-ups",
                 "HOW TO MAKE A LEVEL  open EDITOR, pick things from the palette, place them, then Play to test it",
                 "TIP  the tutorial level is offered when you first press Play (and lives in Options > Tutorial); Options > Controls shows your buttons",
                 ""};
        intro = lines.size();
    } else {
        title_ = mode == Mode::WhatsNew ? "What's new in " + version : "What's new";
    }
    // One line per change here (a very wide width): draw() wraps them to the window with the real font.
    const auto rest = changelog::toLines(entries, 100000);
    lines.insert(lines.end(), rest.begin(), rest.end());
    if (lines.empty()) lines = {"No changelog found."};
    raw_ = lines;
    heading_.assign(lines.size(), false);
    for (size_t i = intro; i < lines.size(); ++i) heading_[i] = !lines[i].empty() && lines[i][0] != '-' && lines[i][0] != ' ';
    if (mode == Mode::Welcome && !lines.empty()) heading_[0] = true;
    intro_ = intro;
    laidW_ = -1;
    target_ = 0;
    pos_.s = anim::kGentle;
    pos_.snap(0);
    maxScroll_ = 100000;
    frame_ = 0;
    pendingWheel_ = 0;
    pendingDone_ = dragBar_ = false;
    hits_.valid = false;
    chrome_.open();
    sound_.clear();
}

std::vector<std::string> ChangelogScreen::wrapToWidth(const BitmapFont& font, const std::string& line, int width) {
    // Word wrap by measured width. A "- " bullet's later lines get a 2-space hanging indent; a word wider than the whole
    // line is cut by characters.
    std::vector<std::string> out;
    const bool bullet = line.rfind("- ", 0) == 0;
    const std::string indent = bullet ? "  " : "";
    std::string cur;
    size_t at = 0;
    auto push = [&] {
        out.push_back(cur);
        cur = indent;
    };
    while (at < line.size()) {
        size_t sp = line.find(' ', at);
        if (sp == at) { ++at; if (cur.empty()) cur = " "; continue; }
        std::string word = line.substr(at, sp == std::string::npos ? std::string::npos : sp - at);
        at = sp == std::string::npos ? line.size() : sp + 1;
        const std::string trial = cur.empty() || cur == indent ? cur + word : cur + " " + word;
        if (font.textWidth(trial) <= width) { cur = trial; continue; }
        if (!(cur.empty() || cur == indent)) push();
        while (font.textWidth(cur + word) > width && word.size() > 1) {  // a word too long for a line
            size_t n = word.size();
            while (n > 1 && font.textWidth(cur + word.substr(0, n)) > width) --n;
            cur += word.substr(0, n);
            word = word.substr(n);
            push();
        }
        cur += word;
    }
    if (!cur.empty() || out.empty()) out.push_back(cur);
    return out;
}

void ChangelogScreen::pointer(int x, int y, bool click) {
    pane::toKit(x, y, px_, py_);
    if (!hits_.valid) return;
    auto barTo = [&](float py) {
        const float frac = std::clamp((py - hits_.track.y) / std::max(1.0f, hits_.track.h), 0.0f, 1.0f);
        target_ = frac * std::max(0.0f, maxScroll_);
        pos_.snap(target_);
    };
    if (dragBar_) {
        if (!pane::mouseHeld() && !click) dragBar_ = false;
        else { barTo(py_); return; }
    }
    if (!click) return;
    if (mode_ == Mode::Welcome && hits_.lang.w > 0 && hits_.lang.contains(px_, py_)) { pendingLang_ = 1; return; }  // next language
    if (!hits_.win.contains(px_, py_) || hits_.done.contains(px_, py_)) { pendingDone_ = true; return; }
    if (maxScroll_ > 0 && hits_.track.inset(-6, 0).contains(px_, py_)) { dragBar_ = true; barTo(py_); }
}

void ChangelogScreen::wheel(int dy) { pendingWheel_ += dy; }

ChangelogScreen::Action ChangelogScreen::update(const UiInput& in) {
    sound_.clear();
    ++frame_;
    const bool click = pendingDone_;
    pendingDone_ = false;
    if (pendingWheel_ != 0) {
        target_ -= 36.0f * static_cast<float>(pendingWheel_);
        pendingWheel_ = 0;
    }
    // The first-launch welcome picks the language first: its button (click / tap), Left / Right or L / R step through
    // lang::available() and apply at once (lang::set). Elsewhere Left / Right page the text.
    int langStep = pendingLang_;
    pendingLang_ = 0;
    if (mode_ == Mode::Welcome && frame_ >= 20) {
        if (in.left || in.prevTab) langStep = -1;
        if (in.right || in.nextTab) langStep = 1;
    }
    if (mode_ == Mode::Welcome && langStep != 0) {
        const auto langs = lang::available();
        if (langs.size() > 1) {
            int cur = 0;
            for (size_t i = 0; i < langs.size(); ++i)
                if (langs[i].code == lang::current()) cur = static_cast<int>(i);
            const int n = static_cast<int>(langs.size());
            lang::set(langs[static_cast<size_t>(((cur + langStep) % n + n) % n)].code);
            laidW_ = -1;  // lay the text out again
            sound_ = MenuSound::Move;
            return Action::Language;
        }
    }
    if (frame_ < 20) return Action::None;  // a held key from the screen before does not close it
    if (in.confirm || in.cancel || click) {
        sound_ = MenuSound::Confirm;
        return Action::Done;
    }
    if (in.up) target_ -= 24;
    if (in.down) target_ += 24;
    if (in.left) target_ -= std::max(40.0f, viewH_ - 24);
    if (in.right) target_ += std::max(40.0f, viewH_ - 24);
    target_ = std::clamp(target_, 0.0f, std::max(0.0f, maxScroll_));
    return Action::None;
}

UiRect ChangelogScreen::textArea() const { return {kWinX + 10, kWinY + 22, kW - 2 * kWinX - 20 - 12, kVisible * kPitch}; }

namespace {
constexpr float kChSize = pane::kBody, kChLine = 1.6f;
}

// Lays the raw lines out as blocks for a content width: version headings (version, title, date), dotted changes, the
// welcome's feature lines. y / h are from the top of the scrolling content.
void ChangelogScreen::layout(float cw) const {
    blocks_.clear();
    float y = 4;
    auto push = [&](Block b) {
        b.y = y;
        y += b.h;
        blocks_.push_back(std::move(b));
    };
    const float lh = kit::lineH(kChSize) + kChLine;
    for (size_t i = 0; i < raw_.size(); ++i) {
        const std::string& s = raw_[i];
        Block b;
        if (s.empty()) {
            b.kind = Block::Gap;
            b.h = 6;
        } else if (i == 0 && mode_ == Mode::Welcome) {
            b.kind = Block::Intro;
            b.lines = pane::wrap(s, 6.0f, cw, 3, kit::Weight::Heavy);
            b.h = static_cast<float>(b.lines.size()) * (kit::lineH(6.0f) + 2) + 4;
        } else if (i < intro_) {  // "ADVENTURE  1-1 to 8-4, with save files"
            b.kind = Block::Feature;
            const size_t two = s.find("  ");
            b.lines = {two == std::string::npos ? std::string() : s.substr(0, two), two == std::string::npos ? s : s.substr(two + 2)};
            b.h = lh + 3;
        } else if (heading_[i]) {  // "1.0 Beta 4 - Classic Adventure (2026-11-24)"
            b.kind = Block::Version;
            std::string ver = s, title, date;
            if (const size_t p = ver.rfind(" ("); p != std::string::npos && ver.back() == ')') {
                date = ver.substr(p + 2, ver.size() - p - 3);
                ver = ver.substr(0, p);
            }
            if (const size_t p = ver.find(" - "); p != std::string::npos) {
                title = ver.substr(p + 3);
                ver = ver.substr(0, p);
            }
            b.lines = {ver, title, date};
            b.h = kit::lineH(7.0f) + (title.empty() ? 5.0f : kit::lineH(kChSize) + 6.0f);
        } else {  // "- a change"
            b.kind = Block::Bullet;
            const std::string txt = s.rfind("- ", 0) == 0 ? s.substr(2) : s;
            b.lines = pane::wrap(txt, kChSize, cw - 10);
            b.h = static_cast<float>(b.lines.size()) * lh + 1.5f;
        }
        push(std::move(b));
    }
    totalH_ = y + 6;
}

void ChangelogScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    const kit::Canvas cv = chrome_.start(r, skin);
    const kit::Look& L = kit::look();
    const bool pixel = cv.pixel;
    const float headH = pixel ? 20.0f : 64.0f / 3, bh = pane::buttonH(), footH = bh + 12;
    chrome_.setBack(mode_ != Mode::Welcome);  // What's new from Options / Help leaves through the shared Back (design pass)
    const pane::Frame f = chrome_.shell(r, pixel ? cv.w - 16 : 340, pixel ? cv.h - 8 : 216.0f, headH, footH);
    const kit::Icon ic = mode_ == Mode::Welcome ? kit::Icon::Star : kit::Icon::Info;
    chrome_.title(r, f, ic, title_);

    const kit::FRect view = f.body;
    const float cw = view.w - 28;
    if (laidW_ != cw || laidPixel_ != pixel) {
        layout(cw);
        laidW_ = cw;
        laidPixel_ = pixel;
    }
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
    const float x0 = view.x + 10, oy = view.y + 4 - scroll;
    const float lh = kit::lineH(kChSize) + kChLine;
    for (const Block& b : blocks_) {
        const float by = oy + b.y;
        if (by > view.b() + 2 || by + b.h < view.y - 2) continue;
        switch (b.kind) {
            case Block::Intro: {
                float y = by;
                for (const std::string& s : b.lines) {
                    kit::text(r, s, x0, y, 6.0f, L.text, kit::Align::Left, kit::Weight::Heavy);
                    y += kit::lineH(6.0f) + 2;
                }
                break;
            }
            case Block::Feature: {
                const float lw = std::max(kit::textW(b.lines[0], pane::kSmall, kit::Weight::Bold) + 10, 54.0f);
                kit::textMid(r, b.lines[0], x0, by, lh, pane::kSmall, L.accent, kit::Align::Left, kit::Weight::Bold);
                kit::textMid(r, kit::fit(b.lines[1], kChSize, cw - lw), x0 + lw, by, lh, kChSize, L.text);
                break;
            }
            case Block::Version: {
                // Each release is a card with an accent bar on its left (design pass, sheet e).
                const kit::FRect card{x0 - 4, by - 2, view.r() - 10 - (maxScroll_ > 0 ? 6.0f : 0.0f) - (x0 - 4), b.h + 1};
                kit::roundFill(r, card, kit::rCard, L.panelAlt);
                kit::roundFill(r, {card.x, card.y, 1.6f, card.h}, 0.8f, L.accent);
                kit::text(r, b.lines[0], x0, by + 1, 7.0f, L.accent, kit::Align::Left, kit::Weight::Heavy);
                if (!b.lines[2].empty()) {
                    const float dw = kit::textW(b.lines[2], pane::kSmall, kit::Weight::Bold) + 10;
                    const kit::FRect chip{view.r() - 10 - dw - (maxScroll_ > 0 ? 6.0f : 0.0f), by + 1 + (kit::lineH(7.0f) - 11) / 2, dw, 11};
                    kit::roundFill(r, chip, 5.5f, L.panelAlt);
                    kit::roundFrame(r, chip, 5.5f, 0.5f, L.rim);
                    kit::textMid(r, b.lines[2], chip.cx(), chip.y, chip.h, pane::kSmall, L.textDim, kit::Align::Center, kit::Weight::Bold);
                }
                if (!b.lines[1].empty())
                    kit::text(r, kit::fit(b.lines[1], kChSize, cw), x0, by + kit::lineH(7.0f) + 2, kChSize, L.text, kit::Align::Left, kit::Weight::Bold);
                break;
            }
            case Block::Bullet: {
                float y = by;
                {   // A tiny ?-block bullet (design pass): gold face, brown rim.
                    const float q = 3.6f, qx = x0 + 0.7f, qy = y + (lh - q) / 2 - 0.4f;
                    kit::roundFill(r, {qx, qy, q, q}, 0.5f, kit::argb(0x8A4B00));
                    kit::roundFill(r, {qx + 0.5f, qy + 0.5f, q - 1, q - 1}, 0.3f, kit::argb(0xF8B818));
                }
                for (const std::string& s : b.lines) {
                    kit::text(r, s, x0 + 8, y, kChSize, L.textSoft);
                    y += lh;
                }
                break;
            }
            case Block::Gap: break;
        }
    }
    pane::edgeFades(r, view, 10, scroll > 1, scroll < maxScroll_ - 1);
    SDL_RenderSetClipRect(r, nullptr);

    Hits h;
    h.win = f.win;
    h.view = view;
    h.track = {view.r() - 7, view.y + 6, pixel ? 4.0f : 3.0f, view.h - 12};
    pane::scrollbar(r, h.track, scroll, view.h, totalH_, dragBar_ || (hits_.valid && hits_.track.inset(-6, 0).contains(px_, py_)));
    // The first-boot welcome ends on one primary "Let's play"; from Options / Help the shared Back closes it (no "Done").
    const bool welcome = mode_ == Mode::Welcome;
    float hintR = f.foot.r() - 10;
    if (welcome) {
        // Language first (Anthony): a button left of "Let's play" steps through the languages (click / tap); Left / Right,
        // L / R do the same. The change applies at once and is saved (Changelog.cpp); Options > Game > Language has it too.
        std::string langName = "English";
        for (const lang::Language& l : lang::available())
            if (l.code == lang::current()) langName = l.name;
        const bool manyLangs = lang::available().size() > 1;
        const pane::Btn lb{"Language: " + langName, kit::Icon::Comment, false};
        const pane::Btn db{"Let's play", kit::Icon::Play, true};
        std::vector<pane::Btn> btns;
        if (manyLangs) btns.push_back(lb);
        btns.push_back(db);
        const auto rc = pane::layoutButtons(btns, {f.foot.x + 8, f.foot.y, f.foot.w - 16, f.foot.h}, bh, 4, true);
        h.done = rc.back();
        h.lang = manyLangs ? rc.front() : kit::FRect{};
        if (manyLangs) {
            const bool lhov = hits_.valid && h.lang.contains(px_, py_);
            kit::button(r, anim::id("chg.lang"), h.lang, lb.label, false, {lhov, lhov && pane::mouseHeld(), false, false}, lb.icon);
        }
        const bool hov = hits_.valid && h.done.contains(px_, py_);
        kit::button(r, anim::id("chg.done"), h.done, db.label, true, {hov, hov && pane::mouseHeld(), true, false}, db.icon);
        hintR = (manyLangs ? h.lang.x : h.done.x) - 8;
    } else {
        h.done = kit::backRect(f.compact);
        const bool hov = hits_.valid && h.done.contains(px_, py_);
        chrome_.backState({hov, hov && pane::mouseHeld(), false, false});
    }
    if (!pixel && hintR - f.foot.x > 170)
        kit::textMid(r, kit::fit(welcome && h.lang.w > 0 ? std::string("Left / Right: language   Up / Down: scroll")
                                 : PadPrompts::active ? "Scroll with the D-Pad   " + Prompt::label(Prompt::Back) + ": back" : std::string("Scroll with the wheel or arrow keys"),
                                 pane::kSmall, hintR - f.foot.x - 12, kit::Weight::Bold),
                     f.foot.x + 10, f.foot.y, f.foot.h, pane::kSmall, L.textDim, kit::Align::Left, kit::Weight::Bold);
    h.valid = true;
    hits_ = h;
    chrome_.finish(r, f);
}

}  // namespace mvr
