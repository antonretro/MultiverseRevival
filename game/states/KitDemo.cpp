#include "game/states/KitDemo.h"
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
#include "engine/platform/Screen.h"
#include "engine/ui/UiKit.h"

namespace mvr {

namespace {
using kit::FRect;
using kit::Glyph;
const char* kStyles[] = {"SMB", "SMB3", "SMW", "YoshiIsland", "SML2Color", "NSMB", "NSMBU", "SM64", "WarioLand", "MarioArcade"};
constexpr int kStyleCount = static_cast<int>(sizeof(kStyles) / sizeof(kStyles[0]));
constexpr float kS = 13.0f / 3;  // small text

void cardTitle(SDL_Renderer* r, const FRect& c, const char* t) {
    if (kit::canvas().pixel) kit::text(r, kit::fit(t, 11.0f / 3, c.w - 10), c.x + 5, c.y + 3, 11.0f / 3, kit::look().textDim);
    else kit::textSpaced(r, t, c.x + 5, c.y + 4, 11.0f / 3, kit::look().textDim, 0.1f);
}
}  // namespace

void KitDemo::open() {
    active_ = true;
    openedAt_ = anim::now();
    reduce_ = baseReduce_;
    anim::setReduceMotion(reduce_);
    rim_.hide();
    rimBrackets_.hide();
    springs_[0].s = anim::kGentle;
    springs_[1].s = anim::kSnappy;
    springs_[2].s = anim::kBouncy;
    springs_[3].s = anim::kWobbly;
    for (anim::SpringValue& s : springs_) s.snap(0);
    springFlip_ = anim::now();
    replay();
    toasts_.push("UI kit demo: Left / Right change the style");
}

void KitDemo::replay() {
    replayAt_ = anim::now();
    seqCards_ = 0;
    seq_.clear();
    // A sequence like the clear screen's: wait, pop the cards in one by one with a rising tick, then a fanfare.
    seq_.wait(0.15f);
    for (int i = 0; i < 8; ++i)
        seq_.call([this, i] { seqCards_ = static_cast<float>(i + 1); }).cue(UiSfx::Tick).wait(anim::reduceMotion() ? 0.0f : 0.04f);
    seq_.wait(0.4f).cue(UiSfx::Ok);
}

void KitDemo::key(SDL_Keycode k) {
    switch (k) {
    case SDLK_ESCAPE: case SDLK_F7: case SDLK_BACKSPACE:
        active_ = false;
        anim::setReduceMotion(baseReduce_);
        anim::setTimeScale(1);
        anim::setLight(false);
        break;
    case SDLK_LEFT: style_ = (style_ + kStyleCount - 1) % kStyleCount; break;
    case SDLK_RIGHT: style_ = (style_ + 1) % kStyleCount; break;
    case SDLK_r: reduce_ = !reduce_; anim::setReduceMotion(reduce_); toasts_.push(reduce_ ? "Reduce motion on" : "Reduce motion off"); break;
    case SDLK_l: light_ = !light_; anim::setLight(light_); toasts_.push(light_ ? "Light mode (New 3DS budget)" : "Full mode"); break;
    case SDLK_s: slow_ = !slow_; anim::setTimeScale(slow_ ? 0.25f : 1.0f); break;
    case SDLK_t: toasts_.push("Deleted 12 blocks", false, "Undo"); break;
    case SDLK_y: toasts_.push("Theme missing: YoshiIsland", true); break;
    case SDLK_SPACE: case SDLK_RETURN: replay(); break;
    default: break;
    }
}

void KitDemo::pointer(int uiX, int uiY, bool down, bool up) {
    const float k = static_cast<float>(screenLayout().uiScale) / kit::scaleFor(screenLayout().outH);
    px_ = uiX * k;
    py_ = uiY * k;
    if (down) {
        down_ = true;
        const int t = toasts_.actionAt(px_, py_);
        if (t >= 0 && toasts_.takeAction(t) == "Undo") toasts_.push("Restored 12 blocks");
    }
    if (up) down_ = false;
}

void KitDemo::draw(SDL_Renderer* r, const UiSkin& skin) {
    kit::loadFonts(r);
    kit::setPixelFont(&skin);
    kit::setStyle(kStyles[style_]);
    const kit::Canvas cv = kit::begin(r);
    const kit::Look& L = kit::look();
    const float now = anim::now(), t = now - openedAt_;
    toasts_.update(anim::lastDt());
    seq_.step(anim::lastDt());
    if (now - replayAt_ > 3.2f) replay();
    if (now - lastToast_ > 4.5f && t > 2) {
        lastToast_ = now;
        static int n = 0;
        static const char* msgs[] = {"Saved", "Deleted 12 blocks", "Copied 3 objects"};
        const int i = n++ % 3;
        toasts_.push(msgs[i], false, i == 1 ? "Undo" : "");
    }

    kit::fill(r, {0, 0, cv.w, cv.h}, L.bg);
    // header
    const float m = 10;
    kit::textMid(r, "UI kit demo", m, 0, 20, 20.0f / 3, L.text, kit::Align::Left, kit::Weight::Heavy);
    float hx = m + kit::textW("UI kit demo", 20.0f / 3, kit::Weight::Heavy) + 8;
    hx += kit::chip(r, hx, 5, std::string("Style: ") + kStyles[style_], L.accent) + 4;
    if (reduce_) hx += kit::chip(r, hx, 5, "Reduce motion", L.warn) + 4;
    if (light_) hx += kit::chip(r, hx, 5, "Light (3DS)", L.ok) + 4;
    if (slow_) hx += kit::chip(r, hx, 5, "Slow x0.25", L.danger) + 4;
    kit::textMid(r, cv.pixel ? "<> style R L S T Esc" : "Left/Right style   R reduce motion   L light   S slow   T toast   Esc close",
                 cv.w - m, 0, 20, 11.0f / 3, L.textDim, kit::Align::Right, kit::Weight::Bold);

    const float gap = 6, cw = (cv.w - 2 * m - 2 * gap) / 3;
    auto card = [&](int col, float y, float h) {
        const FRect c{m + col * (cw + gap), y, cw, h};
        kit::panel(r, c);
        return c;
    };

    FRect tipBtn{};
    bool tipShow = false;
    // ---------------- row 1
    {
        const FRect c = card(0, 22, 66);
        cardTitle(r, c, "BUTTONS");
        const float bw = (c.w - 15) / 2, bh = 40.0f / 3;
        const bool pulse = std::fmod(t, 1.2f) < 0.14f;  // a press every 1.2 s
        const FRect b0{c.x + 5, c.y + 14, bw, bh}, b1{c.x + 10 + bw, c.y + 14, bw, bh};
        const FRect b2{c.x + 5, c.y + 18 + bh, bw, bh}, b3{c.x + 10 + bw, c.y + 18 + bh, bw, bh};
        auto mouse = [&](const FRect& b) { return kit::Interact{b.contains(px_, py_), down_ && b.contains(px_, py_), false, false}; };
        kit::button(r, anim::id("demo.b0"), b0, "Rest", false, mouse(b0));
        kit::button(r, anim::id("demo.b1"), b1, "Hover", false, {true, false, false, false});
        kit::button(r, anim::id("demo.b2"), b2, "Press", false, {false, pulse || mouse(b2).pressed, false, false}, Glyph::Check);
        kit::button(r, anim::id("demo.b3"), b3, "Primary", true, {mouse(b3).hover, mouse(b3).pressed, true, false});
        const float iy = c.y + 22 + 2 * bh;
        const float is = 16;
        const Glyph gl[] = {Glyph::Undo, Glyph::Search, Glyph::Star, Glyph::Lock, Glyph::Cloud};
        for (int i = 0; i < 5; ++i) {
            const FRect ib{c.x + 5 + i * (is + 5), iy, is, is};
            const bool auto_ = static_cast<int>(t / 0.9f) % 5 == i;
            kit::iconButton(r, anim::id("demo.ib", static_cast<uint32_t>(i) + 1), ib, gl[i],
                            {auto_ || ib.contains(px_, py_), down_ && ib.contains(px_, py_), false, false}, i == 2);
        }
    }
    {
        const FRect c = card(1, 22, 66);
        cardTitle(r, c, "SLIDING TABS / SEGMENTED");
        const std::vector<kit::TabItem> items = {{"Game", Glyph::Play}, {"Video", Glyph::View}, {"Audio", Glyph::Sound}};
        const int sel = static_cast<int>(t / 1.4f) % 3;
        const bool fit = kit::tabsWidth(items, 14.0f / 3, false) <= c.w - 10;
        kit::tabs(r, anim::id("demo.tabs"), {c.x + 5, c.y + 14, c.w - 10, 44.0f / 3}, items, sel, -1, nullptr, 14.0f / 3, !fit);
        const std::vector<std::string> opts = {"Original", "Fill", "Large"};
        const int s2 = static_cast<int>(t / 1.1f + 1) % 3;
        const float sw = std::min(kit::segmentedWidth(opts, kS), c.w - 10);
        kit::segmented(r, anim::id("demo.seg"), {c.x + 5, c.y + 34, sw, 12}, opts, s2, nullptr, kS);
        kit::textMid(r, "accent pill: spring.snappy", c.x + 5, c.y + 50, 10, kS, L.textDim);
    }
    {
        const FRect c = card(2, 22, 66);
        cardTitle(r, c, "SWITCHES / SLIDER");
        for (int i = 0; i < 3; ++i) {
            const bool on = static_cast<int>((t + i * 0.33f) / 1.0f) % 2 == 0;
            const float y = c.y + 14 + i * 12;
            kit::textMid(r, i == 0 ? "Pixel grid" : i == 1 ? "HD textures" : "Skip intro", c.x + 5, y, kit::kSwitchH, kS, L.text);
            kit::toggle(r, anim::id("demo.sw", static_cast<uint32_t>(i) + 1), c.r() - 5 - kit::kSwitchW, y, on);
        }
        const float v = 0.5f + 0.45f * std::sin(t * 1.3f);
        kit::slider(r, anim::id("demo.sl"), {c.x + 5, c.y + 56, c.w - 30, 2}, v, true, std::to_string(static_cast<int>(v * 100)) + "%");
        kit::textMid(r, std::to_string(static_cast<int>(v * 100)) + "%", c.r() - 5, c.y + 52, 10, kS, L.text, kit::Align::Right, kit::Weight::Bold);
    }

    // ---------------- row 2
    {
        const FRect c = card(0, 94, 74);
        cardTitle(r, c, "SPRINGS (SECTION 17.1)");
        if (now - springFlip_ > 1.6f) {
            springFlip_ = now;
            springSide_ = !springSide_;
            anim::cue(UiSfx::Move);
        }
        static const char* names[] = {"gentle", "snappy", "bouncy", "wobbly"};
        const float x0 = c.x + 30, x1 = c.r() - 10;
        for (int i = 0; i < 4; ++i) {
            springs_[i].set(springSide_ ? 1.0f : 0.0f);
            springs_[i].step(anim::lastDt());
            const float y = c.y + 18 + i * 14;
            kit::textMid(r, names[i], c.x + 5, y - 4, 8, kS, L.textDim);
            kit::fill(r, {x0, y - 0.33f, x1 - x0, 0.67f}, L.border);
            kit::fill(r, {x1 - 0.33f, y - 3, 0.67f, 6}, L.border);
            kit::fill(r, {x0 - 0.33f, y - 3, 0.67f, 6}, L.border);
            const float x = x0 + (x1 - x0) * springs_[i].value;
            kit::circle(r, x, y, 3.3f, L.accent);
        }
    }
    {
        const FRect c = card(1, 94, 74);
        cardTitle(r, c, "BEZIERS (EASE.*)");
        const anim::Bezier bz[] = {anim::kOut, anim::kIn, anim::kInOut, anim::kBack, anim::kSnap};
        static const char* names[] = {"out", "in", "inOut", "back", "snap"};
        const float gw = (c.w - 10 - 4 * 4) / 5, gh = 34;
        const float p = std::fmod(t, 1.4f) / 1.0f;
        for (int i = 0; i < 5; ++i) {
            const FRect g{c.x + 5 + i * (gw + 4), c.y + 20, gw, gh};
            kit::roundFill(r, g, kit::rSmall, L.bg);
            const float lo = g.b() - gh * 0.2f, hi = g.y + gh * 0.2f;
            for (int k = 0; k < 24; ++k) {
                const float a = k / 24.0f, b = (k + 1) / 24.0f;
                kit::line(r, g.x + a * g.w, lo + (hi - lo) * bz[i].at(a), g.x + b * g.w, lo + (hi - lo) * bz[i].at(b), 0.67f, L.textDim);
            }
            const float pc = std::clamp(p, 0.0f, 1.0f);
            kit::circle(r, g.x + pc * g.w, lo + (hi - lo) * bz[i].at(pc), 1.8f, L.accent);
            kit::text(r, names[i], g.cx(), g.b() + 3, 11.0f / 3, L.text, kit::Align::Center, kit::Weight::Bold);
        }
    }
    {
        const FRect c = card(2, 94, 74);
        cardTitle(r, c, "FOCUS RIM (GLIDES) / BRACKETS");
        const int n = 5;
        const float tw = (c.w - 10 - (n - 1) * 5) / n;
        const int at = static_cast<int>(t / 0.8f) % n;
        for (int i = 0; i < n; ++i) {
            const FRect tile{c.x + 5 + i * (tw + 5), c.y + 18, tw, 18};
            kit::roundFill(r, tile, kit::rCard, i == at ? L.hover : L.button);
            kit::glyph(r, i % 2 ? Glyph::Star : Glyph::Play, tile.cx(), tile.cy(), 8, L.icon);
            if (i == at) rim_.to(tile);
        }
        rim_.draw(r, kit::rCard, false);
        const int at2 = static_cast<int>(t / 1.1f + 2) % n;
        for (int i = 0; i < n; ++i) {
            const FRect tile{c.x + 5 + i * (tw + 5), c.y + 46, tw, 18};
            kit::fill(r, tile, kit::argb(0x10183A, 224));
            kit::roundFrame(r, tile, 0, 1, kit::argb(0xFFFFFF, 230));
            if (i == at2) rimBrackets_.to(tile);
        }
        rimBrackets_.draw(r, 0, true);
    }

    // ---------------- row 3
    {
        const FRect c = card(0, 174, cv.h - 174 - 8);
        cardTitle(r, c, "STAGGER + SEQUENCE");
        const int n = 8;
        const float tw = (c.w - 10 - (n - 1) * 3) / n;
        for (int i = 0; i < n; ++i) {
            const float appear = static_cast<float>(i) < seqCards_ ? 1.0f : 0.0f;
            const float s = anim::ease(anim::id("demo.pop", static_cast<uint32_t>(i) + 1), appear > 0 ? 1.0f : 0.6f, anim::kBouncy);
            const float a = anim::fade(anim::id("demo.popa", static_cast<uint32_t>(i) + 1), appear, 0.12f);
            if (a < 0.01f) continue;
            kit::Opacity op(a);
            const FRect card{c.x + 5 + i * (tw + 3), c.y + 16, tw, tw * 1.3f};
            const FRect sc = card.scaled(s);
            kit::shadow(r, sc, kit::rCard, 1);
            kit::roundGradient(r, sc, kit::rCard, kit::mix(L.accent, kit::argb(0xFFFFFF), 0.25f), L.accent);
            kit::text(r, std::to_string(i + 1), sc.cx(), sc.cy() - 3, kS, L.accentText, kit::Align::Center, kit::Weight::Heavy);
        }
    }
    {
        const FRect c = card(1, 174, cv.h - 174 - 8);
        cardTitle(r, c, "BADGES / CHIPS / TOOLTIP");
        struct B {
            const char* n;
            uint32_t f, tx;
        };
        static const B bs[] = {{"EASY", 0xF08A24, 0x111114}, {"NORMAL", 0x3DBA5A, 0x111114}, {"HARD", 0x5A6B86, 0xFFFFFF},
                               {"EXPERT", 0x8E4FD8, 0xFFFFFF}, {"HELL", 0xD3262E, 0xFFFFFF}};
        float bx = c.x + 5;
        for (const B& b : bs) {
            const float w = kit::textW(b.n, 11.0f / 3, kit::Weight::Heavy) + 6;
            if (bx + w > c.r() - 5) break;
            kit::badge(r, {bx, c.y + 14, w, 8}, b.n, kit::argb(b.f), kit::argb(b.tx));
            bx += w + 3;
        }
        float cx = c.x + 5;
        cx += kit::chip(r, cx, c.y + 26, "Traditional", L.accent) + 3;
        kit::chip(r, cx, c.y + 26, "Short", L.ok);
        tipBtn = {c.r() - 26, c.b() - 22, 16, 16};
        tipShow = std::fmod(t, 2.4f) < 1.6f;
        kit::iconButton(r, anim::id("demo.tipbtn"), tipBtn, Glyph::Lock, {tipShow, false, tipShow, false});
    }
    {
        const FRect c = card(2, 174, cv.h - 174 - 8);
        cardTitle(r, c, "ACCENT PER STYLE (1.3)");
        float sx = c.x + 5;
        const float d = 8;
        for (int i = 0; i < kStyleCount && sx + d < c.r() - 5; ++i) {
            const uint32_t a = kit::clampAccent(kit::styleSeed(kStyles[i]));
            kit::circle(r, sx + d / 2, c.y + 18, d / 2, kit::argb(a));
            if (i == style_) kit::ring(r, sx + d / 2, c.y + 18, d / 2 + 1.5f, 0.67f, L.focus);
            sx += d + 3;
        }
        kit::textMid(r, "cross-fades over 240 ms", c.x + 5, c.y + 26, 10, kS, L.textDim);
    }

    kit::tooltip(r, anim::id("demo.tip"), tipBtn, "Needs the YoshiIsland theme", true, tipShow);  // over every card
    toasts_.draw(r, cv.w - 10, cv.h - 10);
    kit::end(r);
}

}  // namespace mvr
