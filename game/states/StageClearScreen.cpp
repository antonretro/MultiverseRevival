#include "game/states/StageClearScreen.h"
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include "engine/platform/GamePad.h"
#include "game/ui/MenuPane.h"

namespace mvr {

void StageClearScreen::open(std::string title, int64_t clearMs, int score, const StageRecords::Result& rec, std::string backLabel,
                            bool canEdit) {
    title_ = std::move(title);
    backLabel_ = std::move(backLabel);
    clearMs_ = clearMs;
    score_ = score;
    rec_ = rec;
    buttons_.clear();
    buttons_.push_back({backLabel_, kit::Icon::Home, Action::Back});
    buttons_.push_back({"Retry", kit::Icon::Reset, Action::Retry});
    if (canEdit) buttons_.push_back({"Edit level", kit::Icon::Pencil, Action::Edit});
    focus_ = 0;  // the original's one action, Back to the title
    frame_ = 0;
    condRows_.clear();  // setConditionRows after open, for a level with clear conditions
    pendingClick_ = pendingMove_ = false;
    ptrX_ = ptrY_ = -1;
    px_ = py_ = -1;
    hit_.clear();
    rim_.hide();
    chrome_.open();
    sound_.clear();
}

void StageClearScreen::pointer(int x, int y, bool click) {
    const bool moved = ptrX_ >= 0 && (x != ptrX_ || y != ptrY_);
    ptrX_ = x;
    ptrY_ = y;
    pane::toKit(x, y, px_, py_);
    if (!moved && !click) return;
    if (click && !allShown()) { pendingClick_ = true; return; }  // a click first shows every row
    for (size_t i = 0; i < hit_.size(); ++i) {
        if (!hit_[i].contains(px_, py_)) continue;
        if (static_cast<int>(i) != focus_) { focus_ = static_cast<int>(i); pendingMove_ = true; }
        if (click) pendingClick_ = true;
    }
}

StageClearScreen::Action StageClearScreen::update(const UiInput& input) {
    UiInput in = input;
    if (pendingClick_) in.confirm = true;
    const bool moved = pendingMove_;
    pendingClick_ = pendingMove_ = false;
    sound_.clear();
    if (moved) sound_ = MenuSound::Move;
    if (frame_ < lastRowAt() + kRowFade) ++frame_;  // runs until the last row (clear conditions included) has faded fully in
    if (in.cancel) { sound_ = MenuSound::Confirm; return Action::Back; }
    if (!allShown()) {
        if (in.confirm) frame_ = lastRowAt() + kRowFade;  // the skip: every row at once, fully shown (the original's skip key [C])
        return Action::None;
    }
    const int n = static_cast<int>(buttons_.size());
    if (in.left && n > 0) { focus_ = (focus_ + n - 1) % n; sound_ = MenuSound::Move; }
    if (in.right && n > 0) { focus_ = (focus_ + 1) % n; sound_ = MenuSound::Move; }
    if (in.confirm && focus_ < n) {
        sound_ = MenuSound::Confirm;
        return buttons_[static_cast<size_t>(focus_)].act;
    }
    return Action::None;
}

void StageClearScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    const kit::Canvas cv = chrome_.start(r, skin);
    const kit::Look& L = kit::look();
    const bool pixel = cv.pixel;
    const float px1 = 1.0f / cv.scale;
    const float since = chrome_.openedFor();
    const float fadeIn = anim::reduceMotion() ? 1.0f : std::clamp(since / 0.25f, 0.0f, 1.0f);
    kit::scrim(r, 0.6f * fadeIn);
    kit::Opacity op(fadeIn);

    // The shared Back (a click on it is the app's cancel = Back).
    {
        const kit::FRect br = kit::backRect(pixel);
        const bool hov = br.contains(px_, py_);
        kit::backButton(r, {hov, hov && pane::mouseHeld(), false, false}, pixel);
    }

    // The card: solid, in the area colour, under the Back.
    const float top = pixel ? 6.0f : kit::kBackY + kit::kBackH + 4;
    const float W = std::min(cv.w - (pixel ? 12.0f : 32.0f), pixel ? 300.0f : 320.0f);
    const float pad = pixel ? 8.0f : 12.0f;
    const float headH = pixel ? 22.0f : 26.0f, headSize = pixel ? 10.0f : 13.0f;
    const float titleMax = pixel ? 9.0f : 8.0f, rowH = pixel ? 13.0f : 14.0f, bh = pixel ? 20.0f : 17.0f;
    const kit::TitleFit tf = kit::fitTitle(title_, W - 2 * pad, titleMax, kit::Weight::Heavy, 2);
    const float titleH = static_cast<float>(tf.lines.size()) * (kit::lineH(tf.size) + 1);
    std::vector<pane::Btn> bs;
    for (const Btn& b : buttons_) bs.push_back({b.label, b.icon, false});
    const float btnsH = pane::buttonsHeight(bs, W - 2 * pad, bh, 5);  // one row, or stacked on a narrow screen
    // The 2nd and 3rd best times under the best one, as long as the card still fits (many clear conditions: they go first).
    int more = std::clamp(static_cast<int>(rec_.best.top.size()) - 1, 0, 2);
    const float room = cv.h - top - (headH + pad + titleH + 6 + 3 * rowH + 8 + btnsH + pad + 10.0f) - 4 - rowH * static_cast<float>(condRows_.size());
    more = std::min(more, std::max(0, static_cast<int>(room / rowH)));
    const float condH = condRows_.empty() ? 0.0f : 4 + rowH * static_cast<float>(condRows_.size());
    // The last term is the key-hint line at the bottom (card.b() - 11): on the pixel canvas too, where it overlapped the buttons.
    const float H = headH + pad + titleH + 6 + static_cast<float>(3 + more) * rowH + condH + 8 + btnsH + pad + (pixel ? 6.0f : 10.0f);
    const kit::FRect card{std::round((cv.w - W) / 2), std::round(std::max(top, (cv.h - H) / 2)), W, H};
    kit::shadow(r, card, kit::windowR(), 3);
    kit::roundFill(r, card, kit::windowR(), kit::mix(L.window, L.accent, 0.16f));
    // The header: the same moving diagonal stripes as the Pause window and the other kit modals (pane::Chrome::shell), closed
    // by the darker 2 u rule, so every in-level window reads as one family.
    const kit::FRect head{card.x, card.y, W, headH};
    kit::stripedHeader(r, head, L.accent, kit::windowR());
    kit::fill(r, {head.x, head.b() - 2.0f, head.w, 2.0f}, kit::mix(L.accent, kit::argb(0x000000), 0.55f));
    // A faint light edge under the rule: the body reads as a raised card, not a flat block.
    kit::fill(r, {card.x + 1, head.b(), W - 2, px1}, kit::withAlpha(kit::argb(0xFFFFFF), 0.06f));
    kit::roundFrame(r, card, kit::windowR(), px1, kit::withAlpha(L.accent, 0.8f));
    // Heading (a little bounce in, then still): the game's own Mario letters, big, outlined, in the style's colours
    // (kit::headline; Anthony: "for stage clear, that should be like a Mario looking font"), centred in the striped band.
    {
        const float pop = anim::reduceMotion() ? 1.0f : anim::kBack.at(std::clamp(since / 0.35f, 0.0f, 1.0f));
        kit::headline(r, "STAGE CLEAR!", card.cx(), head.y + (headH - 2.0f) / 2, headH * 0.76f * (0.7f + 0.3f * pop), W - 12);
        (void)headSize;
    }
    // The stage title: shrunk to fit, then two centred lines; never clipped.
    float y = card.y + headH + pad;
    for (const std::string& line : tf.lines) {
        kit::text(r, line, card.cx(), y, tf.size, L.textBright, kit::Align::Center, kit::Weight::Heavy);
        y += kit::lineH(tf.size) + 1;
    }
    y += 6;
    // CLEAR TIME / BEST TIME / BEST SCORE, one after the other (7.8's frames 63 / 87 / 111 [C]).
    struct Row { const char* label; std::string value; const char* badge; int at; std::string who; };
    const auto who = [&](size_t i) {  // "Luigi  2026-12-24"
        if (i >= rec_.best.top.size()) return std::string();
        const StageRecords::Record::Time& t = rec_.best.top[i];
        return t.hero + (t.hero.empty() || t.date.empty() ? "" : "  ") + t.date;
    };
    std::vector<Row> rows = {{"CLEAR TIME", formatClearTime(clearMs_), nullptr, kTimeAt, {}},
                             {"BEST TIME", formatClearTime(rec_.best.timeMs), rec_.newTime ? "NEW BEST!" : nullptr, kBestTimeAt, who(0)}};
    for (int i = 1; i <= more; ++i)
        rows.push_back({i == 1 ? "2ND BEST" : "3RD BEST", formatClearTime(rec_.best.top[static_cast<size_t>(i)].ms),
                        rec_.place == i + 1 ? "NEW!" : nullptr, kBestTimeAt + 8 * i, who(static_cast<size_t>(i))});
    rows.push_back({"BEST SCORE", rec_.best.score >= 0 ? std::to_string(rec_.best.score) : std::string("-"),
                    rec_.newScore ? "NEW BEST!" : nullptr, kBestScoreAt, {}});
    const float rx = card.x + pad + 4, rr = card.r() - pad - 4;
    const float labelSize = pixel ? pane::kBody : 16.0f / 3, valueSize = pixel ? pane::kBody : 7.0f;
    for (const Row& row : rows) {
        const float a = std::clamp(static_cast<float>(frame_ - row.at) / kRowFade, 0.0f, 1.0f);
        if (a > 0) {
            kit::Opacity rowOp(a);
            const float dy = anim::reduceMotion() ? 0.0f : (1 - a) * 4;
            kit::roundFill(r, {card.x + pad, y + dy, W - 2 * pad, rowH - 2}, kit::rSmall, kit::withAlpha(L.bg, 0.45f));
            kit::textMid(r, row.label, rx, y + dy, rowH - 2, labelSize, L.textSoft, kit::Align::Left, kit::Weight::Bold);
            float vx = rr;
            if (const char* nb = row.badge) {  // "NEW!" in yellow (0xFFFFFF00 in 7.8 [C]): a badge, as "New best!"
                const float bw = kit::textW(nb, 11.0f / 3, kit::Weight::Heavy) + 8;
                kit::badge(r, {vx - bw, y + dy + (rowH - 2 - 9) / 2, bw, 9}, nb, kit::argb(0xFFD800), L.inkDark);
                vx -= bw + 5;
            }
            kit::textMid(r, row.value, vx, y + dy, rowH - 2, valueSize, L.text, kit::Align::Right, kit::Weight::Heavy);
            if (!row.who.empty()) {  // who ran it and when, small, where there is room
                const float from = rx + kit::textW(row.label, labelSize, kit::Weight::Bold) + 8;
                const float width = vx - kit::textW(row.value, valueSize, kit::Weight::Heavy) - 8 - from;
                if (kit::textW(row.who, labelSize * 0.85f, kit::Weight::Bold) <= width)
                    kit::textMid(r, row.who, from, y + dy, rowH - 2, labelSize * 0.85f, L.textDim, kit::Align::Left, kit::Weight::Bold);
            }
        }
        y += rowH;
    }
    // The clear conditions (ours, MM2): "Collect 50 coins ... 50 / 50" with a check (met) or an X.
    if (!condRows_.empty()) y += 4;
    for (size_t i = 0; i < condRows_.size(); ++i) {
        const clearui::ResultRow& cr = condRows_[i];
        const float a = std::clamp(static_cast<float>(frame_ - kBestScoreAt - kCondStep * static_cast<int>(i + 1)) / kRowFade, 0.0f, 1.0f);
        if (a > 0) {
            kit::Opacity rowOp(a);
            const float dy = anim::reduceMotion() ? 0.0f : (1 - a) * 4;
            const kit::Argb tint = cr.met ? L.ok : L.danger;
            kit::roundFill(r, {card.x + pad, y + dy, W - 2 * pad, rowH - 2}, kit::rSmall, kit::withAlpha(kit::mix(L.bg, tint, 0.25f), 0.6f));
            const float iconSize = rowH - 4;
            kit::icon(r, cr.met ? kit::Icon::Check : kit::Icon::Close, rx + iconSize / 2, y + dy + (rowH - 2) / 2, iconSize, tint, true);
            const float labelW = rr - rx - iconSize - 4 - kit::textW(cr.value, valueSize, kit::Weight::Heavy) - 6;
            kit::textMid(r, kit::fit(cr.label, labelSize, labelW, kit::Weight::Bold), rx + iconSize + 4, y + dy, rowH - 2, labelSize,
                         L.textSoft, kit::Align::Left, kit::Weight::Bold);
            kit::textMid(r, cr.value, rr, y + dy, rowH - 2, valueSize, L.text, kit::Align::Right, kit::Weight::Heavy);
        }
        y += rowH;
    }
    y += 8;
    // Labelled pill buttons, centred; usable once every row is in.
    hit_.clear();
    if (allShown()) {
        const auto rects = pane::layoutButtons(bs, {card.x + pad, y, W - 2 * pad, btnsH}, bh, 5, false);
        float total = 0;
        for (const kit::FRect& rc : rects) total = std::max(total, rc.r() - card.x - pad);
        const float shift = rects.size() && rects[0].y == rects.back().y ? (W - 2 * pad - total) / 2 : 0.0f;  // one row: centred
        for (size_t i = 0; i < rects.size(); ++i) {
            kit::FRect rc = rects[i];
            rc.x += shift;
            hit_.push_back(rc);
            const bool hov = rc.contains(px_, py_);
            kit::button(r, anim::id("clr.b", static_cast<uint32_t>(i) + 1), rc, buttons_[i].label, static_cast<int>(i) == focus_,
                        {hov, hov && pane::mouseHeld(), false, false}, buttons_[i].icon);
        }
        if (focus_ < static_cast<int>(hit_.size())) {
            rim_.to(hit_[static_cast<size_t>(focus_)], !rim_.shown());
            rim_.draw(r, kit::pressR(hit_[static_cast<size_t>(focus_)]), pixel);
        }
    } else {
        kit::textMid(r, Prompt::fmt("{OK}  show all"), card.cx(), y, bh, pane::kSmall, L.textDim, kit::Align::Center, kit::Weight::Bold);
    }
    kit::textMid(r, Prompt::fmt(pixel ? "{OK} select  {BACK} back" : "{MOVE}  choose      {OK}  select      {BACK}  back"), card.cx(), card.b() - 11, 9,
                 pane::kSmall, L.textDim, kit::Align::Center, kit::Weight::Bold);  // the pixel canvas too (pad parity)
    kit::end(r);
}

}  // namespace mvr
