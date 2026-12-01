#include "game/states/GalleryScreen.h"
#include "engine/platform/GamePad.h"
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include "engine/platform/Screen.h"
#include "engine/platform/Vfs.h"

namespace mvr {

namespace {
using kit::FRect;
using kit::Icon;
constexpr float kM = 12, kGap = 6, kSmall = 13.0f / 3, kBody = 14.0f / 3, kPad = 3;

std::string joinNames(const std::vector<std::string>& v, size_t maxShown) {
    std::string s;
    for (size_t i = 0; i < v.size() && i < maxShown; ++i) s += (i ? ", " : "") + v[i];
    if (v.size() > maxShown) s += " ... and " + std::to_string(v.size() - maxShown) + " more";
    return s;
}

// Word-wraps into lines that fit maxW and draws them from y; returns the y below.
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

void GalleryScreen::open(const std::vector<std::string>& dataDirs, const std::string& myStagesDir, const std::string& shotsDir) {
    styles_ = gallery::scanStyles(dataDirs);
    packs_ = gallery::scanPacks(dataDirs, myStagesDir);
    shots_ = gallery::scanShots(shotsDir);
    active_ = true;
    pendingBack_ = false;
    tab_ = kStyles;
    for (int i = 0; i < kTabCount; ++i) sel_[i] = 0;
    for (int i = 0; i < kTabCount; ++i) scroll_[i] = 0;
    anim::cue(UiSfx::Pop);
}

void GalleryScreen::close() {
    active_ = false;
    if (shotTex_) { SDL_DestroyTexture(shotTex_); shotTex_ = nullptr; }
    shotTexPath_.clear();
}

int GalleryScreen::rowCount() const {
    switch (tab_) {
        case kStyles: return static_cast<int>(styles_.size());
        case kPacks: return static_cast<int>(packs_.size());
        default: return static_cast<int>(shots_.size());
    }
}

std::string GalleryScreen::rowTitle(int i) const {
    if (i < 0 || i >= rowCount()) return {};
    switch (tab_) {
        case kStyles: return styles_[static_cast<size_t>(i)].name;
        case kPacks: return packs_[static_cast<size_t>(i)].name;
        default: return shots_[static_cast<size_t>(i)].file;
    }
}

void GalleryScreen::setTab(int t) {
    t = std::clamp(t, 0, static_cast<int>(kTabCount) - 1);
    if (t == tab_) return;
    tab_ = t;
    anim::cue(UiSfx::Tab);
}

void GalleryScreen::setViewHeight(float h) {
    view_ = std::max(kRowH, h);
    for (int i = 0; i < kTabCount; ++i) {
        const int n = i == kStyles ? static_cast<int>(styles_.size()) : i == kPacks ? static_cast<int>(packs_.size()) : static_cast<int>(shots_.size());
        scroll_[i] = std::clamp(scroll_[i], 0.0f, std::max(0.0f, n * kRowH - view_));
    }
}

void GalleryScreen::scrollBy(float dy) { scroll_[tab_] = std::clamp(scroll_[tab_] + dy, 0.0f, maxScroll()); }

bool GalleryScreen::rowFullyVisible(int index) const {
    if (index < 0 || index >= rowCount()) return false;
    const float top = index * kRowH - scroll_[tab_];
    return top >= -0.001f && top + kRowH <= view_ + 0.001f;
}

void GalleryScreen::select(int index) {
    if (rowCount() == 0) return;
    index = std::clamp(index, 0, rowCount() - 1);
    if (index != sel_[tab_]) anim::cue(UiSfx::Move);
    sel_[tab_] = index;
    const float top = index * kRowH, bottom = top + kRowH;
    if (top < scroll_[tab_]) scroll_[tab_] = top;
    else if (bottom > scroll_[tab_] + view_) scroll_[tab_] = bottom - view_;
    scroll_[tab_] = std::clamp(scroll_[tab_], 0.0f, maxScroll());
}

GalleryScreen::Action GalleryScreen::update(const UiInput& in) {
    if (!active_) return Action::None;
    if (pendingBack_) { pendingBack_ = false; anim::cue(UiSfx::Back); return Action::Back; }
    if (in.cancel) { anim::cue(UiSfx::Back); return Action::Back; }
    if (in.left || in.prevTab) setTab(tab_ - 1);
    if (in.right || in.nextTab) setTab(tab_ + 1);
    if (in.up) select(sel_[tab_] - 1);
    if (in.down) select(sel_[tab_] + 1);
    return Action::None;
}

void GalleryScreen::wheel(int dy) { scrollBy(-dy * kRowH * 2); }

void GalleryScreen::pointer(int uiX, int uiY, bool click) {
    const float k = static_cast<float>(screenLayout().uiScale) / kit::scaleFor(screenLayout().outH);
    px_ = uiX * k;
    py_ = uiY * k;
    if (!click) return;
    if (back_.contains(px_, py_)) { pendingBack_ = true; return; }
    for (size_t i = 0; i < tabRects_.size(); ++i)
        if (tabRects_[i].contains(px_, py_)) { setTab(static_cast<int>(i)); return; }
    for (size_t i = 0; i < rowRects_.size(); ++i)
        if (rowRects_[i].contains(px_, py_)) { select(rowIdx_[i]); return; }
}

void GalleryScreen::draw(SDL_Renderer* r, const UiSkin& skin) {
    kit::loadFonts(r);
    kit::setPixelFont(&skin);
    const kit::Canvas cv = kit::begin(r);
    const kit::Look& L = kit::look();
    kit::fill(r, {0, 0, cv.w, cv.h}, kit::withAlpha(L.bg, 0.94f));

    // header + tabs
    const FRect head{kM, 8, cv.w - 2 * kM, 26};
    kit::panel(r, head);
    kit::icon(r, Icon::Gallery, head.x + 14, head.cy(), 14, L.accent, true);
    kit::textMid(r, "Gallery", head.x + 28, head.y, head.h, 9.0f, L.text, kit::Align::Left, kit::Weight::Heavy);
    const std::string sub = std::to_string(styles_.size()) + " styles, " + std::to_string(packs_.size()) + " stage packs, " + std::to_string(shots_.size()) +
                            (shots_.size() == 1 ? " screenshot" : " screenshots");
    kit::textMid(r, kit::fit(sub, kSmall, cv.w - 2 * kM - 120), head.r() - 8, head.y, head.h, kSmall, L.textDim, kit::Align::Right);
    const std::vector<kit::TabItem> items = {{"Styles", Icon::Picture}, {"Stage packs", Icon::Flag}, {"Screenshots", Icon::Gallery}};
    const bool iconsOnly = kit::tabsWidth(items, kBody, false) > cv.w - 2 * kM - 8;
    const FRect track{kM, head.b() + kGap, std::min(cv.w - 2 * kM, kit::tabsWidth(items, kBody, iconsOnly) + 6), 17};
    tabRects_.clear();
    kit::tabs(r, anim::id("gallery.tabs"), track, items, tab_, -1, &tabRects_, kBody, iconsOnly, true);

    // panes
    const float footH = 24, top = track.b() + kGap, bottom = cv.h - footH - kGap;
    const float leftW = std::min(150.0f, cv.w * 0.38f);
    list_ = {kM, top, leftW, bottom - top};
    const FRect right{kM + leftW + kGap, top, cv.w - 2 * kM - leftW - kGap, bottom - top};
    kit::panel(r, list_);
    kit::panel(r, right);
    setViewHeight(list_.h - 2 * kPad);

    // list
    rowRects_.clear();
    rowIdx_.clear();
    const int n = rowCount();
    const float eased = std::clamp(anim::ease(anim::id("gallery.scroll", static_cast<uint32_t>(tab_) + 1), scroll_[tab_], anim::kSnappy), 0.0f, maxScroll());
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
            const bool on = i == sel_[tab_];
            if (on) kit::roundFill(r, row, kit::rSmall, kit::withAlpha(L.accent, 0.9f));
            else if (row.contains(px_, py_)) kit::roundFill(r, row, kit::rSmall, L.hover);
            const kit::Argb ink = on ? L.accentText : L.text;
            float tx = row.x + 5;
            if (tab_ == kStyles) {  // the style's accent as a dot
                const uint32_t seed = kit::styleSeed(styles_[static_cast<size_t>(i)].name);
                kit::circle(r, row.x + 7, row.cy(), 2.6f, seed ? kit::argb(kit::clampAccent(seed)) : kit::withAlpha(L.textDim, 0.7f));
                tx = row.x + 14;
            }
            kit::textMid(r, kit::fit(rowTitle(i), 5.0f, row.r() - tx - 4), tx, row.y, row.h, 5.0f, ink, kit::Align::Left, kit::Weight::Bold);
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
    const float dx = right.x + 10, dw = right.w - 20;
    if (n == 0) {
        kit::icon(r, tab_ == kShots ? Icon::Gallery : Icon::Info, right.cx(), right.cy() - 12, 20, L.textDim);
        const char* msg = tab_ == kShots ? (PadPrompts::active ? "No screenshots yet." : "No screenshots yet. Press F12 in the game to take one.")
                          : tab_ == kPacks ? "No stage packs found in the game data."
                                           : "No styles found in the game data.";
        paragraph(r, msg, right.x + 14, right.cy() + 2, right.w - 28, kBody, L.textDim);
    } else if (tab_ == kStyles) {
        const gallery::StyleEntry& s = styles_[static_cast<size_t>(sel_[kStyles])];
        const uint32_t seed = kit::styleSeed(s.name);
        const kit::Argb acc = seed ? kit::argb(kit::clampAccent(seed)) : L.accent;
        kit::circle(r, dx + 8, right.y + 16, 8, acc);
        kit::textMid(r, kit::fit(s.name, 9.0f, dw - 24), dx + 22, right.y + 8, 16, 9.0f, L.text, kit::Align::Left, kit::Weight::Heavy);
        float y = right.y + 32;
        auto row = [&](const std::string& k, const std::string& v) {
            kit::text(r, k, dx, y, kSmall, L.textDim, kit::Align::Left, kit::Weight::Bold);
            kit::text(r, kit::fit(v, kBody, dw - 70), dx + 70, y - 0.5f, kBody, L.text);
            y += 13;
        };
        row("Music", std::to_string(s.bgmTracks) + (s.bgmTracks == 1 ? " track" : " tracks"));
        row("Sprites", std::to_string(s.spriteFiles) + (s.spriteFiles == 1 ? " file" : " files"));
        std::string in;
        for (size_t i = 0; i < s.foundIn.size(); ++i) in += (i ? ", " : "") + s.foundIn[i];
        row("Found in", in);
    } else if (tab_ == kPacks) {
        const gallery::PackEntry& p = packs_[static_cast<size_t>(sel_[kPacks])];
        kit::icon(r, p.mine ? Icon::Build : Icon::Flag, dx + 8, right.y + 16, 14, L.accent, true);
        kit::textMid(r, kit::fit(p.name, 9.0f, dw - 24), dx + 22, right.y + 8, 16, 9.0f, L.text, kit::Align::Left, kit::Weight::Heavy);
        kit::text(r, std::to_string(p.stages.size()) + (p.stages.size() == 1 ? " stage" : " stages"), dx, right.y + 28, kSmall, L.textDim, kit::Align::Left, kit::Weight::Bold);
        paragraph(r, joinNames(p.stages, 80), dx, right.y + 40, dw, kBody, L.textSoft);
    } else {
        const gallery::ShotEntry& s = shots_[static_cast<size_t>(sel_[kShots])];
        if (shotTexPath_ != s.path) {  // load the selected picture (and drop the previous one)
            if (shotTex_) { SDL_DestroyTexture(shotTex_); shotTex_ = nullptr; }
            shotTexPath_ = s.path;
            shotTex_ = vfs::loadTexture(r, s.path);
            shotW_ = shotH_ = 0;
            if (shotTex_) SDL_QueryTexture(shotTex_, nullptr, nullptr, &shotW_, &shotH_);
        }
        const FRect pic{dx, right.y + 8, dw, right.h - 30};
        if (shotTex_ && shotW_ > 0 && shotH_ > 0) {
            const float sc = std::min(pic.w / shotW_, pic.h / shotH_);
            const float w = shotW_ * sc, h = shotH_ * sc;
            const SDL_FRect dst{pic.cx() - w / 2, pic.y, w, h};
            kit::shadow(r, {dst.x, dst.y, dst.w, dst.h}, kit::rCard, 2);
            SDL_RenderCopyF(r, shotTex_, nullptr, &dst);
        } else {
            kit::textMid(r, "Could not open this picture.", pic.x, pic.y, 14, kBody, L.warn);
        }
        kit::textMid(r, kit::fit(s.file + "   " + std::to_string(shotW_) + " x " + std::to_string(shotH_) + "   " + std::to_string(s.size / 1024) + " KB", kSmall, dw),
                     dx, right.b() - 18, 12, kSmall, L.textDim);
    }

    // footer
    const FRect foot{0, cv.h - footH, cv.w, footH};
    kit::fill(r, foot, kit::withAlpha(L.panel, 0.92f));
    kit::fill(r, {0, foot.y, cv.w, 0.4f}, L.border);
    back_ = {kM, foot.y + 3, 44, footH - 6};
    kit::button(r, anim::id("gallery.back"), back_, "Back", false, {back_.contains(px_, py_), false, false, false}, Icon::Left);
    if (cv.w >= 260)
        kit::textMid(r, kit::fit(cv.pixel ? "Left / Right tab" : "Left / Right: tab   Up / Down: choose   " + Prompt::label(Prompt::Back) + ": back", kSmall, cv.w - 2 * kM - 56, kit::Weight::Bold),
                     cv.w - kM, foot.y, footH, kSmall, L.textDim, kit::Align::Right, kit::Weight::Bold);
    kit::end(r);
}

}  // namespace mvr
