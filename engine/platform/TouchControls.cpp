#include "engine/platform/TouchControls.h"

#include <SDL.h>
#include <algorithm>
#include <cmath>

namespace mvr {
namespace {

// The d-pad is a 3 x 3 cross inside its box: the centre square is the dead zone, each arm is one direction, and a
// point in a corner (both an arm's column and row) gives two directions. Numbers are ours (layout by eye).
TouchRect armRect(TouchButton b) {
    switch (b) {
        case TouchButton::Left: return {0.00f, 0.60f, 0.11f, 0.80f};
        case TouchButton::Right: return {0.21f, 0.60f, 0.32f, 0.80f};
        case TouchButton::Up: return {0.11f, 0.40f, 0.21f, 0.60f};
        case TouchButton::Down: return {0.11f, 0.80f, 0.21f, 1.00f};
        default: return {};
    }
}

bool isArm(TouchButton b) {
    return b == TouchButton::Left || b == TouchButton::Right || b == TouchButton::Up || b == TouchButton::Down;
}

}  // namespace

TouchRect TouchControls::dpadBox() { return {0.00f, 0.40f, 0.32f, 1.00f}; }

TouchRect TouchControls::rectOf(TouchButton b) {
    if (isArm(b)) return armRect(b);
    switch (b) {
        case TouchButton::Jump: return {0.76f, 0.46f, 1.00f, 0.96f};
        case TouchButton::Run: return {0.60f, 0.66f, 0.74f, 0.92f};
        case TouchButton::Start: return {0.84f, 0.00f, 1.00f, 0.16f};
        case TouchButton::Back: return {0.00f, 0.00f, 0.16f, 0.16f};
        case TouchButton::Item: return {0.60f, 0.46f, 0.74f, 0.62f};  // above Run, left of Jump (ours)
        default: return {};
    }
}

uint32_t TouchControls::dpadMask(float x, float y) const {
    if (!dpadBox().contains(x, y)) return 0;
    uint32_t m = 0;
    if (x < 0.11f) m |= touchBit(TouchButton::Left);
    else if (x > 0.21f) m |= touchBit(TouchButton::Right);
    if (y < 0.60f) m |= touchBit(TouchButton::Up);
    else if (y > 0.80f) m |= touchBit(TouchButton::Down);
    return m;
}

uint32_t TouchControls::buttonMask(float x, float y) const {
    for (TouchButton b : {TouchButton::Jump, TouchButton::Run, TouchButton::Start, TouchButton::Back})
        if (rectOf(b).contains(x, y)) return touchBit(b);
    if (itemButton_ && rectOf(TouchButton::Item).contains(x, y)) return touchBit(TouchButton::Item);
    return 0;
}

TouchControls::Finger* TouchControls::find(int64_t id) {
    for (Finger& f : fingers_)
        if (f.used && f.id == id) return &f;
    return nullptr;
}

int TouchControls::controlFingers() const {
    int n = 0;
    for (const Finger& f : fingers_)
        if (f.used && f.control) ++n;
    return n;
}

void TouchControls::recompute(std::vector<TouchEdge>& out) {
    uint32_t next = 0;
    for (const Finger& f : fingers_)
        if (f.used) next |= f.mask;
    for (int b = 0; b < static_cast<int>(TouchButton::Count); ++b) {
        const uint32_t bit = 1u << b;
        if ((next ^ state_) & bit) out.push_back({static_cast<TouchButton>(b), (next & bit) != 0});
    }
    state_ = next;
}

void TouchControls::fingerDown(int64_t id, float x, float y, uint32_t nowMs, std::vector<TouchEdge>& out) {
    touched_ = true;
    lastTouch_ = nowMs;
    if (find(id)) {  // a repeated down for a known finger acts as a move
        fingerMotion(id, x, y, out);
        return;
    }
    Finger* f = nullptr;
    for (Finger& s : fingers_)
        if (!s.used) { f = &s; break; }
    if (!f) return;  // more fingers than slots: ignored
    *f = Finger{};
    f->id = id;
    f->used = true;
    if (dpadBox().contains(x, y)) {
        f->control = true;
        f->dpad = true;
        f->mask = dpadMask(x, y);
    } else if (const uint32_t m = buttonMask(x, y)) {
        f->control = true;
        f->mask = m;
    }
    recompute(out);
}

void TouchControls::fingerMotion(int64_t id, float x, float y, std::vector<TouchEdge>& out) {
    Finger* f = find(id);
    if (!f || !f->dpad) return;  // a finger that started on a button stays on it
    const uint32_t m = dpadMask(x, y);
    if (m == f->mask) return;
    f->mask = m;
    recompute(out);
}

void TouchControls::fingerUp(int64_t id, std::vector<TouchEdge>& out) {
    Finger* f = find(id);
    if (!f) return;
    *f = Finger{};
    recompute(out);
}

void TouchControls::releaseAll(std::vector<TouchEdge>& out) {
    for (Finger& f : fingers_) f = Finger{};
    recompute(out);
}

bool touchOverlayVisible(bool android, bool configOn, bool touched, uint32_t lastTouchMs, uint32_t nowMs,
                         uint32_t lastPadMs) {
    if (lastPadMs != 0 && (!touched || lastPadMs > lastTouchMs)) return false;  // a pad / remote / key since the last touch
    if (android || configOn) return true;
    return touched && nowMs - lastTouchMs < TouchControls::kOverlayMs;
}

void drawTouchOverlay(SDL_Renderer* r, const TouchControls& t, int w, int h,
                      const std::function<void(int, int, const char*)>& label) {
    if (!r || w <= 0 || h <= 0) return;
    SDL_BlendMode oldBlend = SDL_BLENDMODE_NONE;
    SDL_GetRenderDrawBlendMode(r, &oldBlend);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);

    auto toPx = [&](const TouchRect& q) {
        return SDL_Rect{static_cast<int>(q.x0 * w), static_cast<int>(q.y0 * h),
                        static_cast<int>((q.x1 - q.x0) * w), static_cast<int>((q.y1 - q.y0) * h)};
    };
    auto fill = [&](const SDL_Rect& rc, Uint8 alpha) {
        SDL_SetRenderDrawColor(r, 255, 255, 255, alpha);
        SDL_RenderFillRect(r, &rc);
        SDL_SetRenderDrawColor(r, 255, 255, 255, 110);
        SDL_RenderDrawRect(r, &rc);
    };
    auto circle = [&](int cx, int cy, int rad, Uint8 alpha) {
        SDL_SetRenderDrawColor(r, 255, 255, 255, alpha);
        for (int dy = -rad; dy <= rad; ++dy) {
            const int half = static_cast<int>(std::sqrt(static_cast<double>(rad * rad - dy * dy)));
            SDL_RenderDrawLine(r, cx - half, cy + dy, cx + half, cy + dy);
        }
        SDL_SetRenderDrawColor(r, 255, 255, 255, 140);
        SDL_RenderDrawLine(r, cx - rad, cy, cx + rad, cy);  // a faint centre line keeps the round shape readable
    };
    auto arrow = [&](TouchButton b, float cx, float cy, float s, Uint8 alpha) {
        SDL_FPoint p[3];
        switch (b) {
            case TouchButton::Left: p[0] = {cx - s, cy}; p[1] = {cx + s * 0.6f, cy - s}; p[2] = {cx + s * 0.6f, cy + s}; break;
            case TouchButton::Right: p[0] = {cx + s, cy}; p[1] = {cx - s * 0.6f, cy - s}; p[2] = {cx - s * 0.6f, cy + s}; break;
            case TouchButton::Up: p[0] = {cx, cy - s}; p[1] = {cx - s, cy + s * 0.6f}; p[2] = {cx + s, cy + s * 0.6f}; break;
            default: p[0] = {cx, cy + s}; p[1] = {cx - s, cy - s * 0.6f}; p[2] = {cx + s, cy - s * 0.6f}; break;
        }
        SDL_Color c{255, 255, 255, alpha};
        SDL_Vertex v[3];
        for (int i = 0; i < 3; ++i) v[i] = SDL_Vertex{p[i], c, SDL_FPoint{0, 0}};
        SDL_RenderGeometry(r, nullptr, v, 3, nullptr, 0);
    };

    // d-pad: four arms, lit while held, each with an arrow
    for (TouchButton b : {TouchButton::Left, TouchButton::Right, TouchButton::Up, TouchButton::Down}) {
        const SDL_Rect rc = toPx(TouchControls::rectOf(b));
        const Uint8 alpha = t.held(b) ? 140 : 45;
        fill(rc, alpha);
        const float s = static_cast<float>(std::min(rc.w, rc.h)) * 0.22f;
        arrow(b, rc.x + rc.w * 0.5f, rc.y + rc.h * 0.5f, s, t.held(b) ? 230 : 120);
    }
    // round buttons: Jump (big) and Run
    for (TouchButton b : {TouchButton::Jump, TouchButton::Run}) {
        const SDL_Rect rc = toPx(TouchControls::rectOf(b));
        const int cx = rc.x + rc.w / 2, cy = rc.y + rc.h / 2;
        circle(cx, cy, std::min(rc.w, rc.h) / 2, t.held(b) ? 140 : 45);
        label(cx, cy, b == TouchButton::Jump ? "JUMP" : "RUN");
    }
    // corner buttons
    for (TouchButton b : {TouchButton::Start, TouchButton::Back}) {
        const SDL_Rect rc = toPx(TouchControls::rectOf(b));
        fill(rc, t.held(b) ? 140 : 45);
        label(rc.x + rc.w / 2, rc.y + rc.h / 2, b == TouchButton::Start ? "START" : "BACK");
    }
    // the Item Box's button, only in stages with the Item Box card
    if (t.itemButton()) {
        const SDL_Rect rc = toPx(TouchControls::rectOf(TouchButton::Item));
        const int cx = rc.x + rc.w / 2, cy = rc.y + rc.h / 2;
        circle(cx, cy, std::min(rc.w, rc.h) / 2, t.held(TouchButton::Item) ? 140 : 45);
        label(cx, cy, "ITEM");
    }

    SDL_SetRenderDrawBlendMode(r, oldBlend);
}

}  // namespace mvr
