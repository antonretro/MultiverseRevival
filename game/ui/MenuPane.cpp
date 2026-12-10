#include "game/ui/MenuPane.h"
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include "engine/platform/Screen.h"
#include "engine/ui/TextShape.h"
#include "engine/ui/UiKit.h"

namespace mvr::pane {

const kit::Canvas& Chrome::start(SDL_Renderer* r, const UiSkin& skin) {
    kit::loadFonts(r);
    kit::setPixelFont(&skin);
    kit::begin(r);
    return kit::canvas();
}

Frame Chrome::shell(SDL_Renderer* r, float w, float h, float headH, float footH, float scrimAlpha) {
    const kit::Canvas& cv = kit::canvas();
    const kit::Look& L = kit::look();
    Frame f;
    f.px = 1.0f / cv.scale;
    f.compact = cv.pixel;
    const float now = anim::now();
    f.pOpen = anim::openProgress(now - openAt_);
    kit::scrim(r, scrimAlpha * anim::kOut.at(std::clamp((now - openAt_) / anim::tMove, 0.0f, 1.0f)));
    const float margin = cv.pixel ? 8.0f : 24.0f;
    f.back = back_;
    // With the shared Back, a full window starts under it (the pixel canvas: the title moves right of it instead).
    const float topMin = back_ && !cv.pixel ? kit::kBackY + kit::kBackH + 3 : margin / 2;
    const float W = std::min(w, cv.w - margin), H = std::min(h, cv.h - topMin - margin / 2);
    f.win = {std::round((cv.w - W) / 2), std::max(topMin, std::round((cv.h - H) / 2)), W, H};
    f.layered = f.pOpen < 1 && layer_.begin(r);
    f.head = {f.win.x, f.win.y, W, headH};
    f.foot = {f.win.x, f.win.b() - footH, W, footH};
    f.body = {f.win.x, f.win.y + headH, W, H - headH - footH};
    if (frameless_) return f;  // the caller's pixel-art window is the box (setFrameless)
    kit::window(r, f.win);
    if (footH > 0) kit::roundFill(r, {f.win.x, f.win.b() - footH - kit::windowR(), W, footH + kit::windowR()}, kit::windowR(), L.panelAlt);
    if (headH > 0) kit::roundFill(r, {f.win.x, f.win.y, W, headH + kit::windowR()}, kit::windowR(), L.panelAlt);
    f.head = {f.win.x, f.win.y, W, headH};
    f.foot = {f.win.x, f.win.b() - footH, W, footH};
    f.body = {f.win.x, f.win.y + headH, W, H - headH - footH};
    // No foot: stop the body fill one corner radius short of the window's bottom, so the window's own rounded bottom corners
    // stay (a plain rect over the whole body squared them off; Anthony #82, the Pause panel).
    kit::fill(r, footH > 0 ? f.body : FRect{f.body.x, f.body.y, f.body.w, std::max(0.0f, f.body.h - kit::windowR())}, L.window);
    if (headH > 0) {
        // Colored top strip matching LevelsHub's header (Anthony: give every menu the colored top strip).
        const kit::Argb acc = L.accent;
        const FRect hr = f.head;
        kit::stripedHeader(r, hr, acc, kit::windowR());  // solid area colour + slow darker diagonal stripes (b55)
        kit::fill(r, {hr.x, hr.b() - 2.0f, hr.w, 2.0f}, kit::mix(acc, kit::argb(0x000000), 0.55f));
    }
    if (footH > 0) kit::fill(r, {f.win.x, f.body.b(), W, f.px}, L.border);
    return f;
}

void Chrome::title(SDL_Renderer* r, const Frame& f, Icon icon, std::string_view text, std::string_view note) {
    const kit::Look& L = kit::look();
    const float cy = f.head.cy();
    float x = f.head.x + 6.0f;
    if (f.back && f.compact) x = std::max(x, kit::backRect(true).r() + 4);  // right of the compact shared Back
    if (icon != Icon::None) {
        kit::icon(r, icon, x + kit::kHeaderTitleIcon / 2, cy, kit::kHeaderTitleIcon, kit::argb(0xFFFFFF), true);
        x += kit::kHeaderTitleIcon + 10.0f / 3;
    }
    // Menu headers: the Display weight (Segoe UI Black / Mario / Mario Maker), outlined on the colored top strip.
    kit::displayText(r, text, x, f.head.y, f.head.h, kit::kHeaderTitle, kit::Align::Left, kit::argb(0xFFFFFF));
    if (!note.empty()) {
        const std::string n = kit::fit(note, kSmall, f.head.w * 0.5f, kit::Weight::Bold);
        kit::textMid(r, n, f.head.r() - 8, f.head.y, f.head.h, kSmall, kit::argb(0xFFFFFF, 0xD8), kit::Align::Right, kit::Weight::Bold);
    }
}

void pixelPanel(SDL_Renderer* r, const UiSkin& skin, FRect rc, int style, std::string_view plateText) {
    const float s = std::max(0.01f, kit::canvas().scale);
    const int k = std::max(1, static_cast<int>(std::floor(s + 0.01f)));
    // The rect's device pixels, then whole art pixels (k device pixels each) inside it.
    const int x0 = static_cast<int>(std::lround(rc.x * s)), y0 = static_cast<int>(std::lround(rc.y * s));
    const int x1 = static_cast<int>(std::lround(rc.r() * s)), y1 = static_cast<int>(std::lround(rc.b() * s));
    const UiRect u{(x0 + k - 1) / k, (y0 + k - 1) / k, std::max(1, x1 / k - (x0 + k - 1) / k), std::max(1, y1 / k - (y0 + k - 1) / k)};
    float sx = 1, sy = 1;
    SDL_RenderGetScale(r, &sx, &sy);
    SDL_RenderSetScale(r, static_cast<float>(k), static_cast<float>(k));
    skin.panel(r, u, static_cast<PanelStyle>(style));
    if (!plateText.empty())
        skin.text(r, std::string(plateText), u.x + u.w / 2, u.y + (u.h - skin.font().lineHeight()) / 2, UiColor::Text, BitmapFont::Align::Center);
    SDL_RenderSetScale(r, sx, sy);
}

void Chrome::finish(SDL_Renderer* r, const Frame& f) {
    if (!frameless_) kit::roundFrame(r, f.win, kit::windowR(), f.px, kit::look().rim);
    if (f.layered) layer_.end(r, anim::kOut.at(f.pOpen), 0.94f + 0.06f * anim::kSnap.at(f.pOpen), 0);
    if (f.back) kit::backButton(r, backSt_, f.compact);
    kit::end(r);
}

void toKit(int x, int y, float& px, float& py) {
    const float k = static_cast<float>(screenLayout().uiScale) / kit::scaleFor(screenLayout().outH);
    px = x * k;
    py = y * k;
}

bool mouseHeld() { return (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_LMASK) != 0; }

float buttonH() { return kit::canvas().pixel ? 20.0f : 16.0f; }

float buttonW(const Btn& b, float) {
    const float iconW = b.icon != Icon::None ? 16.0f / 3 + 8.0f / 3 : 0.0f;
    return kit::textW(b.label, kBody, kit::Weight::Bold) + 40.0f / 3 + iconW;
}

float buttonsHeight(const std::vector<Btn>& b, float availW, float h, float gap) {
    if (b.empty()) return 0;
    float total = gap * (b.size() - 1);
    for (const Btn& x : b) total += buttonW(x, h);
    return total <= availW ? h : h * b.size() + gap * (b.size() - 1);
}

std::vector<FRect> layoutButtons(const std::vector<Btn>& b, FRect area, float h, float gap, bool rightAlign) {
    std::vector<FRect> out;
    float total = gap * (b.size() > 0 ? b.size() - 1 : 0);
    for (const Btn& x : b) total += buttonW(x, h);
    if (total <= area.w) {
        float x = rightAlign ? area.r() - total : area.x;
        for (const Btn& bt : b) {
            const float w = buttonW(bt, h);
            out.push_back({x, area.cy() - h / 2, w, h});
            x += w + gap;
        }
    } else {
        float y = area.y;
        for (size_t i = 0; i < b.size(); ++i) {
            out.push_back({area.x, y, area.w, h});
            y += h + gap;
        }
    }
    return out;
}

std::vector<std::string> wrap(std::string_view s, float size, float maxW, int maxLines, kit::Weight w) {
    // Break units: words at spaces, each CJK character on its own (engine/ui/TextShape.h).
    const std::vector<text::Token> words = text::tokens(s);
    std::vector<std::string> out;
    auto join = [&](const std::string& a, const text::Token& t) { return a.empty() ? t.text : a + (t.spaceBefore ? " " : "") + t.text; };
    std::string cur;
    for (size_t i = 0; i < words.size(); ++i) {
        const std::string next = join(cur, words[i]);
        if (!cur.empty() && kit::textW(next, size, w) > maxW) {
            out.push_back(cur);
            cur = words[i].text;
            if (maxLines > 0 && static_cast<int>(out.size()) == maxLines - 1) {  // the rest goes on the last line, ellipsised
                for (size_t k = i + 1; k < words.size(); ++k) cur = join(cur, words[k]);
                break;
            }
        } else {
            cur = next;
        }
    }
    if (!cur.empty() || out.empty()) out.push_back(cur);
    for (std::string& l : out)  // a line wider than maxW (one long word, or the last line of a capped wrap) is cut with "..."
        if (kit::textW(l, size, w) > maxW) l = kit::fit(l, size, maxW, w);
    return out;
}

float keycap(SDL_Renderer* r, std::string_view label, float x, float cy, float height, bool accent) {
    const kit::Look& L = kit::look();
    const float size = kBody;
    const float w = std::max(height * 1.15f, kit::textW(label, size, kit::Weight::Bold) + 9.0f);
    if (r) {
        const FRect rc{x, cy - height / 2, w, height};
        kit::roundFill(r, rc, kit::rSmall, accent ? L.accent : L.panelAlt);
        kit::roundFrame(r, rc, kit::rSmall, 0.5f, accent ? L.accent : L.rim);
        kit::fill(r, {rc.x + 1.5f, rc.b() - 1.2f, rc.w - 3, 0.7f}, kit::withAlpha(kit::argb(0x000000), 0.35f));
        kit::textMid(r, label, rc.cx(), rc.y, rc.h - 0.4f, size, accent ? L.accentText : L.text, kit::Align::Center, kit::Weight::Bold);
    }
    return w;
}

void scrollbar(SDL_Renderer* r, FRect track, float top, float view, float total, bool hot) {
    if (total <= view + 0.5f || track.h <= 0) return;
    const kit::Look& L = kit::look();
    kit::roundFill(r, track, track.w / 2, kit::withAlpha(L.bg, 0.55f));
    const float th = std::max(10.0f, track.h * view / total);
    const float ty = track.y + (track.h - th) * std::clamp(top / std::max(1.0f, total - view), 0.0f, 1.0f);
    kit::roundFill(r, {track.x, ty, track.w, th}, track.w / 2, hot ? L.accent : kit::withAlpha(L.textDim, 0.8f));
}

void edgeFades(SDL_Renderer* r, FRect area, float h, bool top, bool bottom) {
    const kit::Look& L = kit::look();
    const kit::Argb solid = L.window, clear = kit::withAlpha(L.window, 0.0f);
    if (top) kit::roundGradient(r, {area.x, area.y, area.w, h}, 0, solid, clear);
    if (bottom) kit::roundGradient(r, {area.x, area.b() - h, area.w, h}, 0, clear, solid);
}

}  // namespace mvr::pane
