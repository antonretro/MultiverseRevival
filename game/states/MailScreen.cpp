#include "game/states/MailScreen.h"
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include "engine/platform/Screen.h"

namespace mvr {

namespace {
using kit::FRect;
using kit::Icon;
constexpr float kM = 12, kGap = 6, kRowH = 22, kSmall = 13.0f / 3, kBody = 14.0f / 3;

// Word-wraps `text` into lines that fit maxW at `size`.
std::vector<std::string> wrapLines(const std::string& text, float size, float maxW) {
    std::vector<std::string> out;
    if (text.empty()) { out.push_back(""); return out; }
    std::string line, word;
    const std::string indent = text.size() > 1 && text[0] == '-' && text[1] == ' ' ? "  " : "";
    auto flush = [&] { out.push_back(line); line = indent; };
    line.clear();
    for (size_t i = 0; i <= text.size(); ++i) {
        if (i == text.size() || text[i] == ' ') {
            if (!word.empty()) {
                const std::string trial = line.empty() || line == indent ? line + word : line + " " + word;
                if (kit::textW(trial, size) > maxW && !line.empty() && line != indent) { flush(); line += word; }
                else line = trial;
                word.clear();
            }
        } else word.push_back(text[i]);
    }
    if (!line.empty()) out.push_back(line);
    return out;
}
}  // namespace

void MailScreen::open(std::vector<mail::Mail> all) {
    all_ = std::move(all);
    active_ = true;
    pendingBack_ = false;
    column_ = kList;
    scroll_[0] = scroll_[1] = 0;
    rim_.hide();
    refresh();
    int first = 0;  // open on the newest unread mail, else the newest
    for (int i = 0; i < count(); ++i)
        if (!mail::isRead(vis_[static_cast<size_t>(i)].id)) { first = i; break; }
    sel_ = first;
    if (count() > 0) show(sel_);
    anim::cue(UiSfx::Pop);
}

void MailScreen::refresh() {
    vis_ = mail::visible(all_);
    sel_ = std::clamp(sel_, 0, std::max(0, count() - 1));
}

void MailScreen::show(int index) {
    if (index < 0 || index >= count()) return;
    if (index != sel_) scroll_[kReader] = 0;
    sel_ = index;
    mail::markRead(vis_[static_cast<size_t>(sel_)].id);
}

void MailScreen::removeCurrent() {
    if (!current()) return;
    mail::remove(current()->id);
    refresh();
    scroll_[kReader] = 0;
    if (count() > 0) show(sel_);
    anim::cue(UiSfx::Delete);
}

MailScreen::Action MailScreen::update(const UiInput& in) {
    if (!active_) return Action::None;
    if (pendingBack_) { pendingBack_ = false; anim::cue(UiSfx::Back); return Action::Back; }
    if (in.cancel) {
        anim::cue(UiSfx::Back);
        if (column_ == kReader) { column_ = kList; return Action::None; }
        return Action::Back;
    }
    if (column_ == kList) {
        if (in.up && sel_ > 0) { show(sel_ - 1); anim::cue(UiSfx::Move); }
        if (in.down && sel_ + 1 < count()) { show(sel_ + 1); anim::cue(UiSfx::Move); }
        if ((in.confirm || in.right) && count() > 0) { column_ = kReader; anim::cue(UiSfx::Ok); }
    } else {
        if (in.up) scroll_[kReader] = std::max(0.0f, scroll_[kReader] - 14);
        if (in.down) scroll_[kReader] += 14;
        if (in.left) column_ = kList;
    }
    return Action::None;
}

void MailScreen::key(SDL_Keycode k) {
    if (!active_) return;
    if (k == SDLK_DELETE) removeCurrent();  // (Backspace stays Back)
    else if (k == SDLK_u && current()) { mail::markUnread(current()->id); anim::cue(UiSfx::Tick); }
    else if (k == SDLK_a) { mail::markAllRead(vis_); anim::cue(UiSfx::Tick); }
    else if (k == SDLK_y) { mail::restoreAll(); refresh(); anim::cue(UiSfx::Pop); }
}

void MailScreen::wheel(int dy) {
    scroll_[column_] = std::max(0.0f, scroll_[column_] - dy * 20.0f);
}

void MailScreen::pointer(int uiX, int uiY, bool click) {
    const float k = static_cast<float>(screenLayout().uiScale) / kit::scaleFor(screenLayout().outH);
    px_ = uiX * k;
    py_ = uiY * k;
    if (!click) return;
    if (hit_.back.contains(px_, py_)) { pendingBack_ = true; return; }
    if (hit_.markAll.contains(px_, py_)) { mail::markAllRead(vis_); anim::cue(UiSfx::Tick); return; }
    if (hit_.del.contains(px_, py_)) { removeCurrent(); return; }
    if (hit_.restore.contains(px_, py_)) { mail::restoreAll(); refresh(); anim::cue(UiSfx::Pop); return; }
    for (size_t i = 0; i < hit_.rows.size(); ++i)
        if (hit_.rows[i].contains(px_, py_)) {
            column_ = kList;
            if (hit_.idx[i] != sel_) anim::cue(UiSfx::Move);
            show(hit_.idx[i]);
            return;
        }
}

void MailScreen::draw(SDL_Renderer* r, const UiSkin& skin) {
    kit::loadFonts(r);
    kit::setPixelFont(&skin);
    const kit::Canvas cv = kit::begin(r);
    const kit::Look& L = kit::look();
    kit::fill(r, {0, 0, cv.w, cv.h}, kit::withAlpha(L.bg, 0.94f));
    hit_ = {};

    const float hx = std::max(kM, kit::backRect().r() + 6);  // right of the shared Back (design pass)
    const FRect head{hx, 8, cv.w - hx - kM, 26};
    kit::panel(r, head);
    kit::icon(r, Icon::Mail, head.x + 14, head.cy(), 14, L.accent, true);
    kit::textMid(r, "Mail", head.x + 28, head.y, head.h, 9.0f, L.text, kit::Align::Left, kit::Weight::Heavy);
    const int un = mail::unread(vis_);
    kit::textMid(r, std::to_string(count()) + (count() == 1 ? " mail, " : " mails, ") + std::to_string(un) + " unread", head.r() - 8, head.y, head.h,
                 kSmall, L.textDim, kit::Align::Right);

    const float footH = 26, top = head.b() + kGap, bottom = cv.h - footH - kGap;
    const float leftW = std::min(150.0f, cv.w * 0.38f);
    const FRect left{kM, top, leftW, bottom - top}, right{kM + leftW + kGap, top, cv.w - 2 * kM - leftW - kGap, bottom - top};
    kit::panel(r, left);
    kit::panel(r, right);

    if (count() == 0) {
        kit::icon(r, Icon::Mail, right.cx(), right.cy() - 8, 22, L.textDim);
        kit::textMid(r, "No mail", right.cx(), right.cy() + 6, 12, 7.0f, L.textDim, kit::Align::Center, kit::Weight::Bold);
    }

    // list
    {
        float& sc = scroll_[kList];
        const float viewH = left.h - 6, maxScroll = std::max(0.0f, count() * kRowH - viewH);
        const float selTop = sel_ * kRowH, selBot = selTop + kRowH;
        if (selTop < sc) sc = selTop;
        else if (selBot > sc + viewH) sc = selBot - viewH;
        sc = std::clamp(sc, 0.0f, maxScroll);
        const float eased = anim::ease(anim::id("mail.scroll", 1), sc, anim::kSnappy);
        SDL_Rect old{};
        const bool had = SDL_RenderIsClipEnabled(r) == SDL_TRUE;
        if (had) SDL_RenderGetClipRect(r, &old);
        const SDL_Rect clip{static_cast<int>(std::floor(left.x)), static_cast<int>(std::floor(left.y + 3)), static_cast<int>(std::ceil(left.w)),
                            static_cast<int>(viewH)};
        SDL_RenderSetClipRect(r, &clip);
        bool rimTarget = false;  // the focused row is on screen this frame
        for (int i = 0; i < count(); ++i) {
            const FRect row{left.x + 3, left.y + 3 + i * kRowH - eased, left.w - 6, kRowH - 1};
            if (row.b() < left.y || row.y > left.b()) continue;
            const mail::Mail& m = vis_[static_cast<size_t>(i)];
            const bool on = i == sel_, unreadMail = !mail::isRead(m.id), focused = column_ == kList;
            if (on) {
                kit::roundFill(r, row, kit::rSmall, focused ? kit::withAlpha(L.accent, 0.9f) : kit::withAlpha(L.accent, 0.28f));
                if (focused) {
                    rim_.to(row);
                    rimTarget = true;
                }
            } else if (row.contains(px_, py_)) {
                kit::roundFill(r, row, kit::rSmall, L.hover);
            }
            const kit::Argb ink = on && focused ? L.accentText : L.text, dim = on && focused ? kit::withAlpha(L.accentText, 0.75f) : L.textDim;
            if (unreadMail) kit::circle(r, row.x + 5, row.cy(), 1.8f, on && focused ? L.accentText : L.accent);
            kit::text(r, kit::fit(m.subject, 5.0f, row.w - 16), row.x + 11, row.y + 2.5f, 5.0f, ink, kit::Align::Left, unreadMail ? kit::Weight::Heavy : kit::Weight::Bold);
            kit::text(r, kit::fit(m.from + (m.date.empty() ? "" : "  " + m.date), kSmall, row.w - 16), row.x + 11, row.y + 12, kSmall, dim);
            hit_.rows.push_back(row);
            hit_.idx.push_back(i);
        }
        if (had) SDL_RenderSetClipRect(r, &old);
        else SDL_RenderSetClipRect(r, nullptr);
        if (maxScroll > 0) {
            const float th = std::max(10.0f, viewH * viewH / (viewH + maxScroll));
            kit::roundFill(r, {left.r() - 3, left.y + 3 + (viewH - th) * (eased / maxScroll), 1.5f, th}, 0.75f, kit::withAlpha(L.textDim, 0.6f));
        }
        // The gliding rim only exists while its row is on screen, and is clipped to the list (same fix as the Music screen).
        if (!rimTarget) rim_.hide();
        if (rim_.shown()) {
            SDL_RenderSetClipRect(r, &clip);
            rim_.draw(r, kit::rSmall + 1, false);
            if (had) SDL_RenderSetClipRect(r, &old);
            else SDL_RenderSetClipRect(r, nullptr);
        }
    }

    // reader
    if (const mail::Mail* m = current()) {
        const float pad = 10, w = right.w - 2 * pad;
        kit::textMid(r, kit::fit(m->subject, 7.0f, w), right.x + pad, right.y + 4, 14, 7.0f, L.text, kit::Align::Left, kit::Weight::Heavy);
        kit::textMid(r, "From " + m->from + (m->date.empty() ? "" : " - " + m->date), right.x + pad, right.y + 17, 9, kSmall, L.textDim);
        kit::fill(r, {right.x + pad, right.y + 29, w, 0.4f}, L.border);
        const FRect body{right.x + pad, right.y + 32, w, right.h - 36};
        std::vector<std::string> lines;
        for (const std::string& b : m->body)
            for (const std::string& l : wrapLines(b, kBody, w - 6)) lines.push_back(l);
        const float lh = kit::lineH(kBody) + 1.5f, total = lines.size() * lh, maxScroll = std::max(0.0f, total - body.h);
        float& sc = scroll_[kReader];
        sc = std::clamp(sc, 0.0f, maxScroll);
        SDL_Rect old{};
        const bool had = SDL_RenderIsClipEnabled(r) == SDL_TRUE;
        if (had) SDL_RenderGetClipRect(r, &old);
        const SDL_Rect clip{static_cast<int>(std::floor(body.x)), static_cast<int>(std::floor(body.y)), static_cast<int>(std::ceil(body.w)),
                            static_cast<int>(body.h)};
        SDL_RenderSetClipRect(r, &clip);
        for (size_t i = 0; i < lines.size(); ++i) {
            const float y = body.y + i * lh - sc;
            if (y + lh < body.y || y > body.b()) continue;
            kit::text(r, lines[i], body.x, y, kBody, L.textSoft);
        }
        if (had) SDL_RenderSetClipRect(r, &old);
        else SDL_RenderSetClipRect(r, nullptr);
        if (maxScroll > 0) {
            const float th = std::max(10.0f, body.h * body.h / (body.h + maxScroll));
            kit::roundFill(r, {right.r() - 4, body.y + (body.h - th) * (sc / maxScroll), 1.5f, th}, 0.75f, kit::withAlpha(L.textDim, 0.6f));
        }
    }

    // footer
    const FRect foot{0, cv.h - footH, cv.w, footH};
    kit::fill(r, foot, kit::withAlpha(L.panel, 0.92f));
    kit::fill(r, {0, foot.y, cv.w, 0.4f}, L.border);
    hit_.back = kit::backRect();  // the shared Back, top-left (design pass)
    kit::backButton(r, {hit_.back.contains(px_, py_), false, false, false});
    float x = kM + 52;
    // button widths follow the label (the pixel font at 400x240 is wider than the old fixed 66 / 44 / 58 u)
    auto widthOf = [](const char* label) { return kit::textW(label, 14.0f / 3, kit::Weight::Bold) + 14.0f / 3 * 1.15f + 2.67f + 12.0f; };
    const float wAll = std::max(66.0f, widthOf("Mark all read")), wDel = std::max(44.0f, widthOf("Delete")), wRes = std::max(58.0f, widthOf("Restore all"));
    hit_.markAll = {x, foot.y + 4, wAll, footH - 8};
    kit::button(r, anim::id("mail.all"), hit_.markAll, "Mark all read", false, {hit_.markAll.contains(px_, py_), false, false, un == 0}, Icon::Check);
    x += wAll + 4;
    hit_.del = {x, foot.y + 4, wDel, footH - 8};
    kit::button(r, anim::id("mail.del"), hit_.del, "Delete", false, {hit_.del.contains(px_, py_), false, false, count() == 0}, Icon::Trash);
    x += wDel + 4;
    if (!mail::state().deleted.empty()) {
        hit_.restore = {x, foot.y + 4, wRes, footH - 8};
        kit::button(r, anim::id("mail.restore"), hit_.restore, "Restore all", false, {hit_.restore.contains(px_, py_), false, false, false}, Icon::Undo);
    }
    kit::end(r);
}

}  // namespace mvr
