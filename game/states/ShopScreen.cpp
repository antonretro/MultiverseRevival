#include "game/states/ShopScreen.h"
#include "engine/platform/GamePad.h"
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include "engine/assets/Sprite.h"
#include "engine/platform/Screen.h"
#include "engine/platform/Vfs.h"
#include "game/player/Costume.h"
#include "game/profile/Stats.h"

namespace mvr {

namespace {
using kit::FRect;
using kit::Icon;
constexpr float kM = 12, kGap = 6, kSmall = 13.0f / 3, kBody = 14.0f / 3, kPad = 3;

float paragraph(SDL_Renderer* r, const std::string& text, float x, float y, float maxW, float size, kit::Argb color) {
    std::string line, word;
    float yy = y;
    auto flush = [&] {
        if (line.empty()) return;
        kit::text(r, line, x, yy, size, color);
        yy += kit::lineH(size) + 1;
        line.clear();
    };
    for (size_t i = 0; i <= text.size(); ++i) {
        if (i == text.size() || text[i] == ' ') {
            if (!word.empty()) {
                const std::string trial = line.empty() ? word : line + " " + word;
                if (kit::textW(trial, size) > maxW && !line.empty()) { flush(); line = word; }
                else line = trial;
                word.clear();
            }
        } else word.push_back(text[i]);
    }
    flush();
    return yy;
}
}  // namespace

void ShopScreen::open(const std::vector<std::string>& dataDirs, const std::string& note) {
    dataDirs_ = dataDirs;
    items_ = shop::catalogue(costume::oursAvailable());  // the original's costumes are free, only ours are sold
    active_ = true;
    pendingBack_ = false;
    tab_ = kShop;
    sel_[0] = sel_[1] = 0;
    scroll_[0] = scroll_[1] = 0;
    msg_ = note;
    msgT_ = note.empty() ? 0 : 6.0f;
    anim::cue(UiSfx::Pop);
}

void ShopScreen::close() {
    active_ = false;
    for (auto& kv : thumbs_)
        if (kv.second.tex) SDL_DestroyTexture(kv.second.tex);
    thumbs_.clear();
}

uint64_t ShopScreen::coins() const { return coinsFixed_ ? coins_ : stats::get(stats::Coins); }

std::vector<const shop::Item*> ShopScreen::rows() const {
    std::vector<const shop::Item*> out;
    for (const auto& it : items_)
        if (tab_ == kShop || shop::owns(it)) out.push_back(&it);
    return out;
}

void ShopScreen::setTab(int t) {
    t = std::clamp(t, 0, static_cast<int>(kTabCount) - 1);
    if (t == tab_) return;
    tab_ = t;
    sel_[tab_] = std::clamp(sel_[tab_], 0, std::max(0, rowCount() - 1));
    msg_.clear();
    anim::cue(UiSfx::Tab);
}

void ShopScreen::setViewHeight(float h) {
    view_ = std::max(kRowH, h);
    scroll_[tab_] = std::clamp(scroll_[tab_], 0.0f, maxScroll());
}

void ShopScreen::scrollBy(float dy) { scroll_[tab_] = std::clamp(scroll_[tab_] + dy, 0.0f, maxScroll()); }

bool ShopScreen::rowFullyVisible(int index) const {
    if (index < 0 || index >= rowCount()) return false;
    const float top = index * kRowH - scroll_[tab_];
    return top >= -0.001f && top + kRowH <= view_ + 0.001f;
}

void ShopScreen::select(int index) {
    if (rowCount() == 0) return;
    index = std::clamp(index, 0, rowCount() - 1);
    if (index != sel_[tab_]) anim::cue(UiSfx::Move);
    sel_[tab_] = index;
    const float top = index * kRowH, bottom = top + kRowH;
    if (top < scroll_[tab_]) scroll_[tab_] = top;
    else if (bottom > scroll_[tab_] + view_) scroll_[tab_] = bottom - view_;
    scroll_[tab_] = std::clamp(scroll_[tab_], 0.0f, maxScroll());
}

shop::Buy ShopScreen::buySelected() {
    const auto r = rows();
    if (tab_ != kShop || r.empty()) return shop::Buy::NotEnough;
    const shop::Item& it = *r[static_cast<size_t>(std::clamp(sel_[kShop], 0, static_cast<int>(r.size()) - 1))];
    const shop::Buy b = shop::buy(it, coins());
    msgT_ = 2.5f;
    switch (b) {
        case shop::Buy::Ok: msg_ = "Bought " + it.name + "!"; anim::cue(UiSfx::Pop); break;
        case shop::Buy::NotEnough: msg_ = "Not enough coins."; anim::cue(UiSfx::Back); break;
        case shop::Buy::AlreadyOwned: msg_ = "You already own this."; anim::cue(UiSfx::Back); break;
    }
    return b;
}

ShopScreen::Action ShopScreen::update(const UiInput& in) {
    if (!active_) return Action::None;
    if (pendingBack_) { pendingBack_ = false; anim::cue(UiSfx::Back); return Action::Back; }
    if (buyClick_) { buyClick_ = false; buySelected(); }
    if (in.cancel) { anim::cue(UiSfx::Back); return Action::Back; }
    if (in.left || in.prevTab) setTab(tab_ - 1);
    if (in.right || in.nextTab) setTab(tab_ + 1);
    if (in.up) select(sel_[tab_] - 1);
    if (in.down) select(sel_[tab_] + 1);
    if (in.confirm) buySelected();
    return Action::None;
}

void ShopScreen::wheel(int dy) { scrollBy(-dy * kRowH * 2); }

void ShopScreen::pointer(int uiX, int uiY, bool click) {
    const float k = static_cast<float>(screenLayout().uiScale) / kit::scaleFor(screenLayout().outH);
    px_ = uiX * k;
    py_ = uiY * k;
    if (!click) return;
    if (back_.contains(px_, py_)) { pendingBack_ = true; return; }
    if (tab_ == kShop && buy_.w > 0 && buy_.contains(px_, py_)) { buyClick_ = true; return; }
    for (size_t i = 0; i < tabRects_.size(); ++i)
        if (tabRects_[i].contains(px_, py_)) { setTab(static_cast<int>(i)); return; }
    for (size_t i = 0; i < rowRects_.size(); ++i)
        if (rowRects_[i].contains(px_, py_)) { select(rowIdx_[i]); return; }
}

// Frame 0 of the costume's sheet, cut out once and kept as a texture.
SDL_Texture* ShopScreen::costumeThumb(SDL_Renderer* r, int id) {
    if (auto it = thumbs_.find(id); it != thumbs_.end()) return it->second.tex;
    Thumb th;
    costume::Sheet sheet;
    if (costume::load(dataDirs_, id, sheet) && !sheet.sheet.frames.empty())
        if (SDL_Surface* png = vfs::loadSurface(sheet.sheet.image + ".png")) {
            const SpriteFrame& f = sheet.sheet.frames[0];
            if (SDL_Surface* cut = SDL_CreateRGBSurfaceWithFormat(0, std::max(1, f.w), std::max(1, f.h), 32, SDL_PIXELFORMAT_ARGB8888)) {
                SDL_Rect src{f.x, f.y, f.w, f.h};
                SDL_SetSurfaceBlendMode(png, SDL_BLENDMODE_NONE);
                SDL_BlitSurface(png, &src, cut, nullptr);
                th.tex = SDL_CreateTextureFromSurface(r, cut);
                if (th.tex) SDL_SetTextureBlendMode(th.tex, SDL_BLENDMODE_BLEND);
                th.w = f.w;
                th.h = f.h;
                SDL_FreeSurface(cut);
            }
            SDL_FreeSurface(png);
        }
    thumbs_[id] = th;
    return th.tex;
}

void ShopScreen::draw(SDL_Renderer* r, const UiSkin& skin) {
    kit::loadFonts(r);
    kit::setPixelFont(&skin);
    const kit::Canvas cv = kit::begin(r);
    const kit::Look& L = kit::look();
    kit::fill(r, {0, 0, cv.w, cv.h}, kit::withAlpha(L.bg, 0.94f));
    if (msgT_ > 0) { msgT_ -= 1.0f / 60; if (msgT_ <= 0) msg_.clear(); }

    // header: title + balance
    const float hx = std::max(kM, kit::backRect().r() + 6);  // right of the shared Back (design pass)
    const FRect head{hx, 8, cv.w - hx - kM, 26};
    kit::panel(r, head);
    kit::icon(r, Icon::Shop, head.x + 14, head.cy(), 14, L.accent, true);
    kit::textMid(r, "Shop", head.x + 28, head.y, head.h, 9.0f, L.text, kit::Align::Left, kit::Weight::Heavy);
    const std::string bal = std::to_string(shop::balance(coins())) + " coins";
    kit::icon(r, Icon::Coin, head.r() - 14 - kit::textW(bal, kBody, kit::Weight::Bold) - 4, head.cy(), 11, L.accent, true);
    kit::textMid(r, bal, head.r() - 8, head.y, head.h, kBody, L.text, kit::Align::Right, kit::Weight::Bold);

    const std::vector<kit::TabItem> tabItems = {{"Shop", Icon::Shop}, {"Inventory", Icon::Star}};
    const bool iconsOnly = kit::tabsWidth(tabItems, kBody, false) > cv.w - 2 * kM - 8;
    const FRect track{kM, head.b() + kGap, std::min(cv.w - 2 * kM, kit::tabsWidth(tabItems, kBody, iconsOnly) + 6), 17};
    tabRects_.clear();
    kit::tabs(r, anim::id("shop.tabs"), track, tabItems, tab_, -1, &tabRects_, kBody, iconsOnly, true);

    const float footH = 24, top = track.b() + kGap, bottom = cv.h - footH - kGap;
    const float leftW = std::min(150.0f, cv.w * 0.38f);
    list_ = {kM, top, leftW, bottom - top};
    const FRect right{kM + leftW + kGap, top, cv.w - 2 * kM - leftW - kGap, bottom - top};
    kit::panel(r, list_);
    kit::panel(r, right);
    setViewHeight(list_.h - 2 * kPad);

    const auto list = rows();
    const int n = static_cast<int>(list.size());
    sel_[tab_] = std::clamp(sel_[tab_], 0, std::max(0, n - 1));
    rowRects_.clear();
    rowIdx_.clear();
    const float eased = std::clamp(anim::ease(anim::id("shop.scroll", static_cast<uint32_t>(tab_) + 1), scroll_[tab_], anim::kSnappy), 0.0f, maxScroll());
    {
        SDL_Rect old{};
        const bool had = SDL_RenderIsClipEnabled(r) == SDL_TRUE;
        if (had) SDL_RenderGetClipRect(r, &old);
        const SDL_Rect clip{static_cast<int>(std::floor(list_.x)), static_cast<int>(std::floor(list_.y + kPad)), static_cast<int>(std::ceil(list_.w)),
                            static_cast<int>(std::ceil(view_))};
        SDL_RenderSetClipRect(r, &clip);
        for (int i = 0; i < n; ++i) {
            const FRect row{list_.x + 3, list_.y + kPad + i * kRowH - eased, list_.w - 8, kRowH - 1};
            if (row.b() < list_.y || row.y > list_.b()) continue;
            const shop::Item& it = *list[static_cast<size_t>(i)];
            const bool on = i == sel_[tab_];
            if (on) kit::roundFill(r, row, kit::rSmall, kit::withAlpha(L.accent, 0.9f));
            else if (row.contains(px_, py_)) kit::roundFill(r, row, kit::rSmall, L.hover);
            const kit::Argb ink = on ? L.accentText : L.text;
            std::string tag;
            if (tab_ == kShop) tag = shop::owns(it) && it.kind == shop::Kind::Costume ? "owned" : std::to_string(it.price);
            else if (it.kind == shop::Kind::Coupon) tag = "x" + std::to_string(shop::owned(it));
            const float tagW = tag.empty() ? 0 : kit::textW(tag, kSmall, kit::Weight::Bold) + 4;
            kit::textMid(r, kit::fit(it.name, 5.0f, row.w - 10 - tagW), row.x + 5, row.y, row.h, 5.0f, ink, kit::Align::Left, kit::Weight::Bold);
            if (!tag.empty()) kit::textMid(r, tag, row.r() - 4, row.y, row.h, kSmall, on ? L.accentText : L.textDim, kit::Align::Right, kit::Weight::Bold);
            rowRects_.push_back({row.x, std::max(row.y, list_.y + kPad), row.w, std::min(row.b(), list_.y + kPad + view_) - std::max(row.y, list_.y + kPad)});
            rowIdx_.push_back(i);
        }
        if (had) SDL_RenderSetClipRect(r, &old);
        else SDL_RenderSetClipRect(r, nullptr);
        if (maxScroll() > 0) {
            const float th = std::max(10.0f, view_ * view_ / (view_ + maxScroll()));
            kit::roundFill(r, {list_.r() - 4, list_.y + kPad + (view_ - th) * (eased / maxScroll()), 1.5f, th}, 0.75f, kit::withAlpha(L.textDim, 0.6f));
        }
    }

    // detail
    buy_ = {};
    const float dx = right.x + 10;
    if (n == 0) {
        kit::icon(r, Icon::Info, right.cx(), right.cy() - 12, 20, L.textDim);
        paragraph(r, "You do not own anything yet. Buy something in the Shop.", right.x + 14, right.cy() + 2, right.w - 28, kBody, L.textDim);
    } else {
        const shop::Item& it = *list[static_cast<size_t>(sel_[tab_])];
        const float pic = std::min(44.0f, right.h - 50);
        const FRect box{dx, right.y + 8, pic, pic};
        kit::roundFill(r, box, kit::rCard, kit::withAlpha(L.bg, 0.55f));
        if (it.kind == shop::Kind::Costume) {
            if (SDL_Texture* tex = costumeThumb(r, it.costume)) {
                const Thumb& th = thumbs_[it.costume];
                const float sc = std::min((pic - 6) / th.w, (pic - 6) / th.h);
                const SDL_FRect dst{box.cx() - th.w * sc / 2, box.cy() - th.h * sc / 2, th.w * sc, th.h * sc};
                SDL_RenderCopyF(r, tex, nullptr, &dst);
            } else kit::icon(r, Icon::Char, box.cx(), box.cy(), pic * 0.6f, L.textDim);
        } else kit::icon(r, Icon::Pencil, box.cx(), box.cy(), pic * 0.6f, L.accent, true);
        const float tx = box.r() + 8, tw = right.r() - 10 - tx;
        kit::textMid(r, kit::fit(it.name, 8.0f, tw), tx, right.y + 8, 14, 8.0f, L.text, kit::Align::Left, kit::Weight::Heavy);
        const float y = paragraph(r, it.text, tx, right.y + 25, tw, kBody, L.textSoft);
        if (tab_ == kShop) {
            const bool own = it.kind == shop::Kind::Costume && shop::owns(it);
            const std::string line = own ? "Owned" : std::to_string(it.price) + " coins";
            const float ly = std::max(y + 2, right.y + 25 + 14);
            kit::text(r, line, tx, ly, kBody, own ? L.accent : L.text, kit::Align::Left, kit::Weight::Bold);
            if (it.kind == shop::Kind::Coupon && shop::owned(it) > 0)
                kit::text(r, "You have " + std::to_string(shop::owned(it)), tx, ly + 9, kSmall, L.textDim);
            buy_ = {right.r() - 10 - 56, right.b() - 10 - 17, 56, 17};
            const bool can = !own && shop::balance(coins()) >= it.price;
            kit::button(r, anim::id("shop.buy"), buy_, own ? "Owned" : "Buy", can, {buy_.contains(px_, py_), false, false, !can}, own ? Icon::Check : Icon::Coin);
        } else if (it.kind == shop::Kind::Coupon) {
            kit::text(r, "Spent when you change your name.", tx, y + 2, kSmall, L.textDim);
        }
    }
    if (!msg_.empty()) kit::textMid(r, kit::fit(msg_, kBody, right.w - 90), right.x + 10, right.b() - 24, 14, kBody, L.accent, kit::Align::Left, kit::Weight::Bold);

    // footer
    const FRect foot{0, cv.h - footH, cv.w, footH};
    kit::fill(r, foot, kit::withAlpha(L.panel, 0.92f));
    kit::fill(r, {0, foot.y, cv.w, 0.4f}, L.border);
    back_ = kit::backRect();  // the shared Back, top-left (design pass)
    kit::backButton(r, {back_.contains(px_, py_), false, false, false});
    if (cv.w >= 260)
        kit::textMid(r, kit::fit(cv.pixel ? "Left / Right tab" : "Left / Right: tab   Up / Down: choose   " + Prompt::label(Prompt::Confirm) + ": buy   " + Prompt::label(Prompt::Back) + ": back", kSmall, cv.w - 2 * kM - 56, kit::Weight::Bold),
                     cv.w - kM, foot.y, footH, kSmall, L.textDim, kit::Align::Right, kit::Weight::Bold);
    kit::end(r);
}

}  // namespace mvr
