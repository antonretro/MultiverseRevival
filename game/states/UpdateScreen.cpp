#include "game/states/UpdateScreen.h"
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include "game/ui/Hud.h"

namespace mvr {

void UpdateScreen::open(const update::Info& info, const std::string& link, bool canOpenLink) {
    info_ = info;
    link_ = link;
    canOpen_ = canOpenLink && !link.empty();
    menu_ = UiMenu{};
    if (canOpen_) menu_.add("Open download page");
    menu_.add("Later");  // a choice (ask again next time); leaving is the shared Back (design pass: Back is never a footer row)
    menu_.add("Turn off update checks");
    menu_.setFocus(0);
    ptrX_ = ptrY_ = -1;
    pendingMove_ = pendingClick_ = dragBar_ = false;
    pendingWheel_ = 0;
    top_ = 0;
    sv_.s = anim::kGentle;
    sv_.snap(0);
    rim_.hide();
    chrome_.open();
    hits_.valid = false;
    sound_.clear();
}

void UpdateScreen::wheel(int dy) {
    pendingWheel_ += dy;
}

void UpdateScreen::pointer(int x, int y, bool click) {
    const bool moved = ptrX_ >= 0 && (x != ptrX_ || y != ptrY_);
    ptrX_ = x;
    ptrY_ = y;
    pane::toKit(x, y, px_, py_);
    if (!hits_.valid) return;
    if (dragBar_) {
        if (!pane::mouseHeld() && !click) dragBar_ = false;
        else {
            const float frac = std::clamp((py_ - hits_.track.y) / std::max(1.0f, hits_.track.h), 0.0f, 1.0f);
            top_ = frac * maxTop_;
            sv_.snap(top_);
            return;
        }
    }
    if (click && maxTop_ > 0 && hits_.track.inset(-6, 0).contains(px_, py_)) { dragBar_ = true; return; }
    if (!moved && !click) return;
    for (size_t i = 0; i < hits_.btn.size(); ++i) {
        if (!hits_.btn[i].contains(px_, py_)) continue;
        if (static_cast<int>(i) != menu_.focus()) { menu_.setFocus(static_cast<int>(i)); pendingMove_ = true; }
        if (click) pendingClick_ = true;
    }
}

UpdateScreen::Action UpdateScreen::update(const UiInput& input) {
    UiInput in = input;
    if (pendingClick_) in.confirm = true;
    if (in.left) in.up = true;  // the buttons sit in a row: Left / Right step through them like Up / Down
    if (in.right) in.down = true;
    if (pendingWheel_ != 0) top_ = std::clamp(top_ - 24.0f * static_cast<float>(pendingWheel_), 0.0f, std::max(0.0f, maxTop_));
    const bool moved = pendingMove_;
    pendingClick_ = pendingMove_ = false;
    pendingWheel_ = 0;
    sound_.clear();
    if (moved) sound_ = MenuSound::Move;
    const int item = menu_.focus();
    const UiMenu::Event e = menu_.update(in);
    if (e == UiMenu::Event::Cancelled) return Action::Back;
    cue(e);
    if (e != UiMenu::Event::Activated) return Action::None;
    if (canOpen_ && item == 0) return Action::OpenLink;
    return item == menu_.items.size() - 1 ? Action::TurnOff : Action::Back;
}

void UpdateScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    const kit::Canvas cv = chrome_.start(r, skin);
    const kit::Look& L = kit::look();
    const bool pixel = cv.pixel;
    const float headH = pixel ? 20.0f : 64.0f / 3, bh = pane::buttonH(), gap = 4;
    std::vector<pane::Btn> btns;
    for (size_t i = 0; i < menu_.items.size(); ++i) {
        const bool first = i == 0, last = i + 1 == menu_.items.size();
        const bool open = canOpen_ && first;
        btns.push_back({menu_.items[i].label, open ? kit::Icon::Cloud : last ? kit::Icon::None : kit::Icon::Left, first});
    }
    const float W = pixel ? cv.w - 16 : 300;
    const float footInner = pane::buttonsHeight(btns, W - 16, bh, gap);
    const float footH = footInner + 12;
    chrome_.setBack(true);  // the shared Back, top-left (design pass)
    const pane::Frame f = chrome_.shell(r, W, pixel ? cv.h - 8 : 208.0f, headH, footH);
    chrome_.title(r, f, kit::Icon::Cloud, "Update available");
    {
        const kit::FRect br = kit::backRect(f.compact);
        const bool bh2 = hits_.valid && br.contains(px_, py_);
        chrome_.backState({bh2, bh2 && pane::mouseHeld(), false, false});
    }

    // the version line: big version, date chip, the release title
    float y = f.body.y + 8;
    const float x0 = f.body.x + 10, w0 = f.body.w - 20;
    const float vsz = pixel ? 8.0f : 13.0f;
    kit::text(r, info_.version, x0, y, vsz, L.accent, kit::Align::Left, kit::Weight::Heavy);
    if (!info_.date.empty()) {
        const float cw = kit::textW(info_.date, pane::kSmall, kit::Weight::Bold) + 10;
        const kit::FRect chip{f.body.r() - 10 - cw, y + (kit::lineH(vsz) - 11) / 2, cw, 11};
        kit::roundFill(r, chip, 5.5f, L.panelAlt);
        kit::roundFrame(r, chip, 5.5f, 0.5f, L.rim);
        kit::textMid(r, info_.date, chip.cx(), chip.y, chip.h, pane::kSmall, L.textDim, kit::Align::Center, kit::Weight::Bold);
    }
    y += kit::lineH(vsz) + 1;
    if (!info_.title.empty()) {
        kit::text(r, kit::fit(info_.title, pane::kBody, w0), x0, y, pane::kBody, L.text, kit::Align::Left, kit::Weight::Bold);
        y += kit::lineH(pane::kBody) + 3;
    }
    y += 3;
    kit::textSpaced(r, "WHAT'S NEW", x0, y, 3.8f, L.textDim, 0.1f);
    y += kit::lineH(3.8f) + 4;

    // the changes: a scrolling list in a panel
    const float linkH = !canOpen_ && !link_.empty() ? 26.0f : 0.0f;
    kit::FRect list{f.body.x + 8, y, f.body.w - 16, f.body.b() - y - 8 - linkH};
    if (linkH > 0) list.h -= 4;
    kit::panel(r, list);
    const kit::FRect inner = list.inset(6, 4);
    const float textW = inner.w - 6;
    const float lh = kit::lineH(pane::kBody) + 1.5f;
    struct Row { std::string text; bool first; };
    std::vector<Row> rows;
    for (const std::string& line : info_.changes) {
        const auto ws = pane::wrap(line, pane::kBody, textW - 8);
        for (size_t i = 0; i < ws.size(); ++i) rows.push_back({ws[i], i == 0});
    }
    const float total = static_cast<float>(rows.size()) * lh + (rows.empty() ? 0.0f : 0.0f);
    maxTop_ = std::max(0.0f, total - inner.h);
    top_ = std::clamp(top_, 0.0f, maxTop_);
    sv_.s = anim::kGentle;
    if (!dragBar_) sv_.set(top_);
    sv_.step(anim::lastDt());
    const float sc = sv_.value;
    const SDL_Rect clip{static_cast<int>(std::floor(inner.x)), static_cast<int>(std::floor(inner.y)), static_cast<int>(std::ceil(inner.w)),
                        static_cast<int>(std::ceil(inner.h))};
    SDL_RenderSetClipRect(r, &clip);
    if (rows.empty()) {
        kit::textMid(r, "See the download page for details.", inner.x, inner.y, 12, pane::kBody, L.textDim);
    }
    for (size_t i = 0; i < rows.size(); ++i) {
        const float ry = inner.y + static_cast<float>(i) * lh - sc;
        if (ry > inner.b() || ry + lh < inner.y) continue;
        if (rows[i].first) kit::circle(r, inner.x + 2, ry + lh / 2 - 0.3f, 1.2f, L.accent);
        kit::text(r, rows[i].text, inner.x + 8, ry, pane::kBody, L.text);
    }
    SDL_RenderSetClipRect(r, nullptr);
    Hits h;
    h.win = f.win;
    h.list = list;
    h.track = {list.r() - 5, list.y + 4, 2.5f, list.h - 8};
    pane::scrollbar(r, h.track, sc, inner.h, total, dragBar_);
    if (linkH > 0) {  // no browser here: the link as text
        const kit::FRect lr{list.x, list.b() + 4, list.w, linkH};
        kit::panel(r, lr);
        kit::icon(r, kit::Icon::Cloud, lr.x + 10, lr.cy(), 9, L.accent);
        const auto lines = pane::wrap(link_, pane::kSmall, lr.w - 28, 2);
        float ly = lr.cy() - lines.size() * kit::lineH(pane::kSmall) / 2;
        for (const std::string& s : lines) {
            kit::text(r, s, lr.x + 20, ly, pane::kSmall, L.text);
            ly += kit::lineH(pane::kSmall);
        }
    }

    // footer buttons
    const kit::FRect fa{f.foot.x + 8, f.foot.y + 6, f.foot.w - 16, footInner};
    const auto rects = pane::layoutButtons(btns, fa, bh, gap, true);
    h.btn = rects;
    for (size_t i = 0; i < rects.size(); ++i) {
        const bool hov = hits_.valid && rects[i].contains(px_, py_);
        kit::button(r, anim::id("upd.b", static_cast<uint32_t>(i) + 1), rects[i], btns[i].label, btns[i].primary, {hov, hov && pane::mouseHeld(), false, false}, btns[i].icon);
    }
    if (menu_.focus() < static_cast<int>(rects.size())) {
        rim_.to(rects[static_cast<size_t>(menu_.focus())], !rim_.shown());
        rim_.draw(r, kit::rSmall, pixel);
    }
    h.valid = true;
    hits_ = h;
    chrome_.finish(r, f);
}

}  // namespace mvr