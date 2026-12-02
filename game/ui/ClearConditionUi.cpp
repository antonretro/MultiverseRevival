#include "game/ui/ClearConditionUi.h"
#include <algorithm>
#include <cmath>

namespace mvr::clearui {

using clearcond::Condition;
using clearcond::Type;

kit::Icon iconFor(Type t) {
    switch (t) {
        case Type::Coins: case Type::KeyCoins: return kit::Icon::Coin;
        case Type::OneUps: return kit::Icon::Heart;
        case Type::Keys: return kit::Icon::Lock;
        case Type::Stars: return kit::Icon::Star;
        case Type::Enemies: case Type::DefeatType: return kit::Icon::Stomp;
        case Type::NoJump: return kit::Icon::Runner;
        case Type::NoDamage: return kit::Icon::Heart;
        case Type::NoLanding: return kit::Icon::ArrowsV;
        case Type::AsForm: return kit::Icon::Fire;
        case Type::Holding: return kit::Icon::Hand;
        case Type::Wearing: return kit::Icon::Trophy;
        case Type::Riding: return kit::Icon::Egg;
        case Type::TimeLeft: return kit::Icon::Goal;
        default: return kit::Icon::Flag;
    }
}

State state(const Condition& c, const clearcond::Progress& p, const clearcond::Live& live) {
    if (clearcond::failed(c, p)) return State::Failed;
    if (clearcond::keepsUp(c.type)) return State::Going;  // holds so far: decided at the goal
    return clearcond::met(c, p, live) ? State::Met : State::Going;
}

std::string counterText(const Condition& c, const clearcond::Progress& p, const clearcond::Live& live) {
    if (clearcond::counts(c.type)) return std::to_string(std::min(clearcond::current(c, p), 999)) + "/" + std::to_string(c.target);
    if (c.type == Type::TimeLeft) return std::to_string(c.target) + "s" + (live.timeLeft >= 0 && live.timeLeft < c.target ? "!" : "");
    return {};
}

void drawHud(SDL_Renderer* r, const std::vector<Condition>& list, const clearcond::Progress& p, const clearcond::Live& live,
             float cx, float y) {
    if (list.empty()) return;
    const kit::Look& L = kit::look();
    constexpr float h = 11, iconSize = 8, textSize = 6, gap = 3;
    struct Pill { kit::Icon icon; std::string text; State st; float w; };
    std::vector<Pill> pills;
    float total = 0;
    for (const Condition& c : list) {
        Pill pl{iconFor(c.type), counterText(c, p, live), state(c, p, live), 0};
        pl.w = 4 + iconSize + (pl.text.empty() ? 0 : 2 + kit::textW(pl.text, textSize, kit::Weight::Heavy)) + 2 + iconSize + 4;
        total += pl.w + (pills.empty() ? 0 : gap);
        pills.push_back(std::move(pl));
    }
    float x = std::round(cx - total / 2);
    for (const Pill& pl : pills) {
        const kit::FRect rc{x, y, pl.w, h};
        const kit::Argb fill = pl.st == State::Met ? kit::mix(L.panel, L.ok, 0.35f) : pl.st == State::Failed ? kit::mix(L.panel, L.danger, 0.45f) : L.panel;
        kit::roundFill(r, rc, h / 2, kit::withAlpha(fill, 0.9f));
        kit::roundFrame(r, rc, h / 2, 0.5f, kit::withAlpha(L.rim, 0.8f));
        float ix = x + 4 + iconSize / 2;
        kit::icon(r, pl.icon, ix, y + h / 2, iconSize, L.icon, true);
        ix += iconSize / 2 + 2;
        if (!pl.text.empty()) {
            kit::textMid(r, pl.text, ix, y, h, textSize, L.textBright, kit::Align::Left, kit::Weight::Heavy);
            ix += kit::textW(pl.text, textSize, kit::Weight::Heavy) + 2;
        }
        // The state mark: a check when met, an X the moment a keep-up goal breaks, a dim check while it still holds.
        const kit::Icon mark = pl.st == State::Failed ? kit::Icon::Close : kit::Icon::Check;
        const kit::Argb mc = pl.st == State::Met ? L.ok : pl.st == State::Failed ? L.danger : L.iconOff;
        kit::icon(r, mark, ix + iconSize / 2, y + h / 2, iconSize, mc, pl.st != State::Going);
        x += pl.w + gap;
    }
}

namespace {
constexpr float kIntroRowH = 12, kIntroSize = 7, kIntroIcon = 9, kIntroPad = 6, kIntroHeadH = 11;
}

float introCardWidth(const std::vector<Condition>& list) {
    float w = kit::textW("CLEAR CONDITION", 6, kit::Weight::Heavy);
    for (const Condition& c : list) w = std::max(w, kIntroIcon + 4 + kit::textW(clearcond::describe(c) + "!", kIntroSize, kit::Weight::Bold));
    return w + 2 * kIntroPad;
}

float introCardHeight(const std::vector<Condition>& list) {
    return kIntroHeadH + kIntroRowH * static_cast<float>(list.size()) + kIntroPad;
}

void drawIntroCard(SDL_Renderer* r, const std::vector<Condition>& list, float cx, float bottom, float alpha) {
    if (list.empty() || alpha <= 0) return;
    const kit::Look& L = kit::look();
    kit::Opacity op(alpha);
    constexpr float rowH = kIntroRowH, size = kIntroSize, iconSize = kIntroIcon, pad = kIntroPad, headH = kIntroHeadH;
    const float w = introCardWidth(list);
    const float h = introCardHeight(list);
    const kit::FRect card{std::round(cx - w / 2), std::round(bottom - h), w, h};
    kit::shadow(r, card, kit::rCard, 2);
    kit::roundFill(r, card, kit::rCard, kit::mix(L.window, L.accent, 0.18f));
    kit::roundFill(r, {card.x, card.y, w, headH}, kit::rCard, L.accent);
    kit::textMid(r, "CLEAR CONDITION", card.cx(), card.y, headH, 6, L.accentText, kit::Align::Center, kit::Weight::Heavy);
    float y = card.y + headH + 2;
    for (const Condition& c : list) {
        kit::icon(r, iconFor(c.type), card.x + pad + iconSize / 2, y + rowH / 2, iconSize, L.icon, true);
        kit::textMid(r, clearcond::describe(c) + "!", card.x + pad + iconSize + 4, y, rowH, size, L.textBright, kit::Align::Left,
                     kit::Weight::Bold);
        y += rowH;
    }
}

void drawNotMet(SDL_Renderer* r, const std::string& text, float cx, float cy, float alpha) {
    if (text.empty() || alpha <= 0) return;
    const kit::Look& L = kit::look();
    kit::Opacity op(alpha);
    constexpr float size = 7, h = 16, iconSize = 10;
    const float w = kit::textW(text, size, kit::Weight::Bold) + iconSize + 18;
    const kit::FRect rc{std::round(cx - w / 2), std::round(cy - h / 2), w, h};
    kit::shadow(r, rc, h / 2, 2);
    kit::roundFill(r, rc, h / 2, L.danger);
    kit::icon(r, kit::Icon::Close, rc.x + 6 + iconSize / 2, rc.cy(), iconSize, L.inkLight, true);
    kit::textMid(r, text, rc.x + 10 + iconSize, rc.y, h, size, L.inkLight, kit::Align::Left, kit::Weight::Bold);
}

ResultRow resultRow(const Condition& c, const clearcond::Progress& p, const clearcond::Live& live) {
    ResultRow row;
    row.label = clearcond::describe(c);
    row.met = clearcond::met(c, p, live);
    if (clearcond::counts(c.type)) row.value = std::to_string(clearcond::current(c, p)) + " / " + std::to_string(c.target);
    else if (c.type == Type::TimeLeft && live.timeLeft >= 0) row.value = std::to_string(live.timeLeft) + "s left";
    else row.value = row.met ? "Done" : "Missed";
    return row;
}

}  // namespace mvr::clearui
