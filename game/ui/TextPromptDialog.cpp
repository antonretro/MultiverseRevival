#include "game/ui/TextPromptDialog.h"
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include "engine/platform/GamePad.h"
#include "engine/ui/Anim.h"

namespace mvr::textprompt {

namespace {
constexpr float kHead = 18, kPad = 8, kFieldH = 18, kBtnH = 16, kGap = 4;
constexpr float kTitle = 7, kTxt = 6, kLabel = 6, kBadgeText = 11.0f / 3;
constexpr float kIcon = 6.0f * 1.15f;

float badgeW(const std::string& key) { return kit::textW(key, kBadgeText, kit::Weight::Heavy) + 6; }
// One pill's width: icon, label, badge, padding.
float pillW(std::string_view label, const std::string& key) {
    return 7 + kIcon + 3 + kit::textW(label, kLabel, kit::Weight::Bold) + 4 + badgeW(key) + 5;
}
}  // namespace

std::string okBadge() { return Prompt::label(Prompt::Confirm); }
std::string cancelBadge() { return Prompt::label(Prompt::Back); }

Layout layout(float cw, float ch) {
    Layout l;
    const float w = std::clamp(cw - 24, 170.0f, 280.0f);
    const float h = kHead + kPad + kFieldH + kPad + kBtnH + kPad;
    l.win = {std::round((cw - w) / 2), std::round((ch - h) / 2), w, h};
    l.head = {l.win.x, l.win.y, w, kHead};
    l.field = {l.win.x + kPad, l.head.b() + kPad, w - 2 * kPad, kFieldH};
    const float okW = pillW("OK", okBadge()), cancelW = pillW("Cancel", cancelBadge());
    const float by = l.win.b() - kPad - kBtnH;
    l.ok = {l.win.r() - kPad - okW, by, okW, kBtnH};
    l.cancel = {l.ok.x - kGap - cancelW, by, cancelW, kBtnH};
    return l;
}

Hit hit(const Layout& l, float x, float y) {
    if (l.ok.contains(x, y)) return Hit::Ok;
    if (l.cancel.contains(x, y)) return Hit::Cancel;
    if (l.field.contains(x, y)) return Hit::Field;
    if (!l.win.contains(x, y)) return Hit::Outside;
    return Hit::None;
}

namespace {
// A pill button with its icon, label and a small key badge (the key is only a badge: the button is what you press).
void pill(SDL_Renderer* r, uint32_t id, kit::FRect rc, std::string_view label, kit::Icon ic, const std::string& key, bool primary,
          kit::Interact st) {
    const kit::Look& K = kit::look();
    kit::button(r, id, rc, "", primary, st);  // the shape: hover, press squash, focus ring (the shared kit button)
    const kit::Argb tc = primary ? K.accentText : K.text;
    const float dy = st.pressed ? 1.0f / 3 : (primary ? -0.5f : 0.0f);  // follow the button's press / lip
    float x = rc.x + 7;
    kit::icon(r, ic, x + kIcon / 2, rc.cy() + dy, kIcon, tc);
    x += kIcon + 3;
    kit::textMid(r, label, x, rc.y + dy, rc.h, kLabel, tc, kit::Align::Left, kit::Weight::Bold);
    x += kit::textW(label, kLabel, kit::Weight::Bold) + 4;
    const float bh = rc.h - 6;
    kit::badge(r, {x, rc.y + 3 + dy, badgeW(key), bh}, key, primary ? kit::argb(0x000000, 70) : kit::withAlpha(K.textBright, 0.16f),
               primary ? K.accentText : K.textDim);
}
}  // namespace

void draw(SDL_Renderer* r, const Layout& l, const View& v) {
    const kit::Look& K = kit::look();
    kit::window(r, l.win);
    kit::headerStrip(r, l.head);
    kit::icon(r, kit::Icon::Pencil, l.head.x + 10, l.head.cy(), 8, K.accent, true);
    kit::textMid(r, kit::fit(v.label, kTitle, l.head.w - 24, kit::Weight::Bold), l.head.x + 18, l.head.y, l.head.h, kTitle, K.text,
                 kit::Align::Left, kit::Weight::Bold);

    // The text field: a pill well with an accent rim (it always has the typing focus), the typed text and a blinking caret.
    const kit::FRect f = l.field;
    const float rad = kit::pressR(f);
    kit::roundFill(r, f, rad, K.bg);
    kit::roundFrame(r, f, rad, std::max(1.0f / kit::canvas().scale, 2.0f / 3), K.accent);
    const float tx = f.x + 7, maxW = f.w - 14;
    std::string shown = v.text;
    if (kit::textW(shown, kTxt) > maxW) {  // a long value: show its end, where the typing is
        const float room = maxW - kit::textW("...", kTxt);
        size_t cut = 0;
        while (cut < shown.size() && kit::textW(std::string_view(shown).substr(cut), kTxt) > room) {
            ++cut;
            while (cut < shown.size() && (static_cast<unsigned char>(shown[cut]) & 0xC0) == 0x80) ++cut;  // whole UTF-8 characters
        }
        shown = "..." + shown.substr(cut);
    }
    if (shown.empty()) kit::textMid(r, "Type here", tx, f.y, f.h, kTxt, K.textDim);
    else kit::textMid(r, shown, tx, f.y, f.h, kTxt, K.text);
    if (anim::reduceMotion() || std::fmod(anim::now(), 1.0f) < 0.6f) {
        const float cx = tx + (shown.empty() ? 0.0f : kit::textW(shown, kTxt)) + 0.5f;
        kit::fill(r, {cx, f.cy() - kTxt * 0.6f, std::max(1.0f / kit::canvas().scale * 1.5f, 0.75f), kTxt * 1.2f}, K.accent);
    }

    const bool hc = l.cancel.contains(v.mouseX, v.mouseY), ho = l.ok.contains(v.mouseX, v.mouseY);
    pill(r, anim::id("tprompt.cancel"), l.cancel, "Cancel", kit::Icon::Close, cancelBadge(), false, {hc, hc && v.down == Hit::Cancel, false, false});
    pill(r, anim::id("tprompt.ok"), l.ok, "OK", kit::Icon::Check, okBadge(), true, {ho, ho && v.down == Hit::Ok, false, false});
}

}  // namespace mvr::textprompt
