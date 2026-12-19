#include "game/states/HelpScreen.h"
#include "engine/platform/GamePad.h"
#include <SDL.h>
#include "game/states/WikiQR.h"
#include <algorithm>
#include <cmath>
#include "engine/platform/Screen.h"

namespace mvr {

namespace {
using kit::FRect;
using kit::Icon;
constexpr float kM = 12, kGap = 6, kSmall = 13.0f / 3, kBody = 14.0f / 3, kPad = 8;

std::vector<std::string> wrapLines(const std::string& text, float size, float maxW) {
    std::vector<std::string> out;
    std::string line, word;
    for (size_t i = 0; i <= text.size(); ++i) {
        if (i == text.size() || text[i] == ' ') {
            if (!word.empty()) {
                const std::string trial = line.empty() ? word : line + " " + word;
                if (kit::textW(trial, size) > maxW && !line.empty()) { out.push_back(line); line = word; }
                else line = trial;
                word.clear();
            }
        } else word.push_back(text[i]);
    }
    if (!line.empty()) out.push_back(line);
    if (out.empty()) out.push_back("");
    return out;
}
float capW(const std::string& s) { return kit::textW(s, kSmall, kit::Weight::Bold) + 7; }
}  // namespace

void HelpScreen::open(const GameConfig& cfg) {
    pages_ = help::pages(cfg);
    active_ = true;
    wikiOpen_ = pendingTour_ = false;
    pendingBack_ = pendingOptions_ = down_ = dragging_ = false;
    page_ = 0;
    focus_ = 0;
    scroll_ = 0;
    anim::cue(UiSfx::Pop);
}

void HelpScreen::setPage(int p) {
    p = std::clamp(p, 0, static_cast<int>(pages_.size()) - 1);
    if (p == page_) return;
    page_ = p;
    scroll_ = 0;  // every page starts at its top
    anim::cue(UiSfx::Tab);
}

void HelpScreen::setLayout(float contentH, float viewH) {
    contentH_ = contentH;
    viewH_ = std::max(1.0f, viewH);
    scroll_ = std::clamp(scroll_, 0.0f, maxScroll());
}

void HelpScreen::scrollBy(float dy) { scroll_ = std::clamp(scroll_ + dy, 0.0f, maxScroll()); }

HelpScreen::Action HelpScreen::update(const UiInput& in) {
    if (!active_) return Action::None;
    if (wikiOpen_) {
        if (in.cancel || in.confirm) { wikiOpen_ = false; anim::cue(UiSfx::Back); }
        return Action::None;
    }
    if (pendingBack_) { pendingBack_ = false; anim::cue(UiSfx::Back); return Action::Back; }
    if (pendingOptions_) { pendingOptions_ = false; anim::cue(UiSfx::Ok); return Action::Options; }
    if (pendingTour_) { pendingTour_ = false; anim::cue(UiSfx::Ok); return Action::Tour; }
    if (in.cancel) { anim::cue(UiSfx::Back); return Action::Back; }
    if (in.prevTab) setPage(page_ - 1);
    if (in.nextTab) setPage(page_ + 1);
    if (focus_ == 0) {
        if (in.left) setPage(page_ - 1);
        if (in.right) setPage(page_ + 1);
        if (in.up) scrollBy(-kBody * 3);
        if (in.down) {
            if (maxScroll() <= 0 || scroll_ >= maxScroll() - 0.01f) { focus_ = 1; anim::cue(UiSfx::Move); }  // past the end: the buttons
            else scrollBy(kBody * 3);
        }
    } else {
        if (in.up) { focus_ = 0; anim::cue(UiSfx::Move); }
        if (in.left && focus_ > 1) { --focus_; anim::cue(UiSfx::Move); }
        if (in.right && focus_ < 4) { ++focus_; anim::cue(UiSfx::Move); }
        if (in.confirm) {
            anim::cue(focus_ == 1 ? UiSfx::Back : UiSfx::Ok);
            if (focus_ == 4) { wikiOpen_ = true; return Action::None; }
            return focus_ == 1 ? Action::Back : focus_ == 3 ? Action::Tour : Action::Options;
        }
    }
    return Action::None;
}

void HelpScreen::wheel(int dy) { if (!wikiOpen_) scrollBy(-dy * 14.0f); }

void HelpScreen::pointer(int uiX, int uiY, bool click, bool held) {
    const float k = static_cast<float>(screenLayout().uiScale) / kit::scaleFor(screenLayout().outH);
    px_ = uiX * k;
    py_ = uiY * k;
    if (wikiOpen_) {
        if (click && back_.contains(px_, py_)) wikiOpen_ = false;
        return;
    }
    if (click && wiki_.contains(px_, py_)) {
        focus_ = 4;
        wikiOpen_ = true;
        down_ = dragging_ = false;
        return;
    }
    if (click) {
        down_ = true;
        dragging_ = false;
        pressY_ = py_;
        pressScroll_ = scroll_;
        if (back_.contains(px_, py_)) { pendingBack_ = true; down_ = false; return; }
        if (options_.contains(px_, py_)) { pendingOptions_ = true; down_ = false; return; }
        if (tour_.contains(px_, py_)) { pendingTour_ = true; down_ = false; return; }
        for (size_t i = 0; i < tabRects_.size(); ++i)
            if (tabRects_[i].contains(px_, py_)) { setPage(static_cast<int>(i)); focus_ = 0; down_ = false; return; }
        return;
    }
    if (down_ && held) {  // drag the body to scroll (touch)
        if (dragging_ || std::fabs(py_ - pressY_) > 4) {
            dragging_ = true;
            scroll_ = std::clamp(pressScroll_ - (py_ - pressY_), 0.0f, maxScroll());
        }
        return;
    }
    if (down_ && !held) down_ = dragging_ = false;
}

void HelpScreen::draw(SDL_Renderer* r, const UiSkin& skin) {
    kit::loadFonts(r);
    kit::setPixelFont(&skin);
    const kit::Canvas cv = kit::begin(r);
    const kit::Look& L = kit::look();
    kit::fill(r, {0, 0, cv.w, cv.h}, kit::withAlpha(L.bg, 0.94f));

    if (wikiOpen_) {
        back_ = kit::backRect();
        kit::backButton(r, {back_.contains(px_, py_), false, true, false});
        constexpr int n = sizeof(kWikiQR) / sizeof(kWikiQR[0]);
        const float unit = std::max(1.f, std::floor(std::min(cv.w - 24, cv.h - 76) / n));
        const float side = n * unit, x = std::floor((cv.w - side)/2), y = std::floor((cv.h - side)/2);
        kit::textMid(r, "Revival Wiki", cv.w/2, y-26, 20, 8, L.text, kit::Align::Center, kit::Weight::Heavy);
        kit::fill(r, {x,y,side,side}, kit::argb(0xffffff));
        for (int j=0; j<n; ++j) for (int i=0; i<n; ++i)
            if (kWikiQR[j][i]=='1') kit::fill(r,{x+i*unit,y+j*unit,unit,unit},kit::argb(0));
        kit::textMid(r, "antonretro.com/mmr-wiki/", cv.w/2, y+side+3, 13, 6, L.text, kit::Align::Center, kit::Weight::Bold);
        kit::textMid(r, "Scan with your phone", cv.w/2, y+side+16, 10, kBody, L.textDim, kit::Align::Center);
        kit::end(r);
        return;
    }

    // header
    const float hx = std::max(kM, kit::backRect().r() + 6);  // right of the shared Back (design pass)
    const FRect head{hx, 8, cv.w - hx - kM, 26};
    kit::panel(r, head);
    kit::icon(r, Icon::Help, head.x + 14, head.cy(), 14, L.accent, true);
    kit::textMid(r, "Help", head.x + 28, head.y, head.h, 9.0f, L.text, kit::Align::Left, kit::Weight::Heavy);

    // tabs
    std::vector<kit::TabItem> items;
    for (const help::Page& p : pages_) items.push_back({p.title, p.icon});
    const bool iconsOnly = kit::tabsWidth(items, kBody, false) > cv.w - 2 * kM - 8;
    const FRect track{kM, head.b() + kGap, std::min(cv.w - 2 * kM, kit::tabsWidth(items, kBody, iconsOnly) + 6), 17};
    tabRects_.clear();
    kit::tabs(r, anim::id("help.tabs"), track, items, page_, -1, &tabRects_, kBody, iconsOnly, focus_ == 0);

    // body
    const float footH = 26;
    body_ = {kM, track.b() + kGap, cv.w - 2 * kM, cv.h - footH - kGap - (track.b() + kGap)};
    kit::panel(r, body_);
    const FRect inner{body_.x + kPad, body_.y + kPad, body_.w - 2 * kPad - 5, body_.h - 2 * kPad};
    SDL_Rect old{};
    const bool had = SDL_RenderIsClipEnabled(r) == SDL_TRUE;
    if (had) SDL_RenderGetClipRect(r, &old);
    // lay the page out once to learn its height (wrapped text), then draw it at the clamped scroll offset
    const help::Page& pg = pages_[static_cast<size_t>(page_)];
    const float lh = kit::lineH(kBody) + 1;
    auto layout = [&](bool drawIt, float y0) {
        float y = y0;
        for (const help::Section& s : pg.sections) {
            if (drawIt) kit::textSpaced(r, s.heading, inner.x, y, 4.0f, L.accent, 0.1f);
            y += 10;
            if (drawIt) kit::fill(r, {inner.x, y - 1.5f, inner.w, 0.4f}, L.border);
            y += 2;
            float keyCol = 0;
            for (const help::Line& ln : s.lines) keyCol = std::max(keyCol, capW(ln.keys));
            keyCol = std::min(keyCol, inner.w * 0.42f);
            for (const help::Line& ln : s.lines) {
                const bool hasKeys = !ln.keys.empty();
                const float textX = inner.x + (hasKeys ? keyCol + 6 : 0), textW = inner.w - (hasKeys ? keyCol + 6 : 0);
                const std::vector<std::string> lines = wrapLines(ln.text, kBody, textW);
                const float h = std::max(10.0f, lines.size() * lh);
                if (drawIt && y + h >= body_.y && y <= body_.b()) {
                    if (hasKeys) {
                        const float w = std::min(capW(ln.keys), keyCol);
                        const FRect cap{inner.x, y, w, 9.5f};
                        kit::roundFill(r, cap, kit::rSmall, L.button);
                        kit::roundFrame(r, cap, kit::rSmall, 0.4f, L.rim);
                        kit::textMid(r, kit::fit(ln.keys, kSmall, w - 4, kit::Weight::Bold), cap.cx(), cap.y, cap.h, kSmall, L.text, kit::Align::Center, kit::Weight::Bold);
                    }
                    for (size_t i = 0; i < lines.size(); ++i) kit::text(r, lines[i], textX, y + 1.5f + i * lh, kBody, L.textSoft);
                }
                y += h + 3;
            }
            y += 5;
        }
        return y - y0;
    };
    const float contentH = layout(false, 0);
    setLayout(contentH, inner.h);
    const float eased = std::clamp(anim::ease(anim::id("help.scroll"), scroll_, anim::kSnappy), 0.0f, maxScroll());
    const SDL_Rect clip{static_cast<int>(std::floor(body_.x)), static_cast<int>(std::floor(inner.y)), static_cast<int>(std::ceil(body_.w)), static_cast<int>(std::ceil(inner.h))};
    SDL_RenderSetClipRect(r, &clip);
    layout(true, inner.y - eased);
    if (had) SDL_RenderSetClipRect(r, &old);
    else SDL_RenderSetClipRect(r, nullptr);
    if (maxScroll() > 0) {  // a thin scrollbar
        const float th = std::max(10.0f, inner.h * inner.h / (inner.h + maxScroll()));
        kit::roundFill(r, {body_.r() - 5, inner.y + (inner.h - th) * (eased / maxScroll()), 1.5f, th}, 0.75f, kit::withAlpha(L.textDim, 0.6f));
    }

    // footer: Back and Options
    const FRect foot{0, cv.h - footH, cv.w, footH};
    kit::fill(r, foot, kit::withAlpha(L.panel, 0.92f));
    kit::fill(r, {0, foot.y, cv.w, 0.4f}, L.border);
    options_ = {kM, foot.y + 4, 52, footH - 8};  // left edge: Back moved to the top-left (review)
    back_ = kit::backRect();  // the shared Back, top-left (design pass)
    kit::backButton(r, {back_.contains(px_, py_), false, focus_ == 1, false});
    kit::button(r, anim::id("help.options"), options_, "Options", false, {options_.contains(px_, py_), false, focus_ == 2, false}, Icon::Gear);
    tour_ = {options_.r() + 4, options_.y, 62, options_.h};  // Beta 7: the title's menu tour again
    kit::button(r, anim::id("help.tour"), tour_, "Menu tour", false, {tour_.contains(px_, py_), false, focus_ == 3, false}, Icon::Info);
    wiki_ = {tour_.r()+4, options_.y, 42, options_.h};
    kit::button(r, anim::id("help.wiki"), wiki_, "Wiki", false, {wiki_.contains(px_, py_), false, focus_ == 4, false}, Icon::Help);
    if (cv.w >= 280)
        kit::textMid(r, kit::fit(cv.pixel ? "Left / Right page" : "Left / Right: page   Up / Down: scroll   " + Prompt::label(Prompt::Back) + ": back", kSmall, cv.w - 2 * kM - 176, kit::Weight::Bold),
                     cv.w - kM, foot.y, footH, kSmall, L.textDim, kit::Align::Right, kit::Weight::Bold);
    kit::end(r);
}

}  // namespace mvr
