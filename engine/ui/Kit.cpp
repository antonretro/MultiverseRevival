#include "engine/ui/Kit.h"
#include <SDL.h>
#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <unordered_map>
#include "engine/platform/GamePad.h"
#include "engine/platform/Vfs.h"
#include "engine/ui/ButtonGlyph.h"
#include "engine/ui/IconFont.h"
#include "engine/ui/Lang.h"
#include "engine/ui/TextShape.h"
#include "engine/ui/TrueTypeFont.h"
#include "engine/ui/UiKit.h"

namespace mvr::kit {

namespace {
constexpr float kPi = 3.14159265f;

struct Fonts {
    std::unique_ptr<TrueTypeFont> regular, bold, heavy, display;  // display: menu headers (Segoe UI Black / Mario / Mario Maker)
    std::unique_ptr<IconFont> iconOutline, iconFill, iconBold;  // Phosphor regular / fill / bold
    std::vector<std::string> iconDirs;
    std::vector<std::string> fontSearchDirs;
    SDL_Renderer* renderer = nullptr;
    int headerFontStyle = 0;  // 0 Default, 1 Mario, 2 Mario Maker, 3 Pixel
    bool customDisplay = false;
    bool iconsTried = false;
};

struct State {
    Look from{}, to{}, cur{};
    Look base = baseLook();
    float fadeStart = -10;
    bool started = false;
    std::string style;
    uint32_t tint = 0;
    int accentChoice = FollowStyle;
    Area area = Area::None;
    Canvas canvas;
    float minTextScale = 0;  // setMinTextScale
    float savedSx = 1, savedSy = 1;
    SDL_Rect savedVp{};
    Fonts fonts;
    bool fontsTried = false;
    const UiSkin* skin = nullptr;
    std::vector<HeadlineFont> headFonts;  // setHeadlineFonts: the theme's own letters first
    bool forcePixel = false;
    bool forceSmooth = false;  // SmoothText scope: the smooth font even on a pixel canvas (the in-level dialogue box)
    int menuFont = 0;  // b55: 0 Auto (smooth when the canvas is big), 1 HD, 2 Pixel
    bool classic = false;  // Options > Menu look: Classic (setClassicMenus)
    bool geomOk = true;
    float alpha = 1;
    std::vector<SDL_Vertex> v;
    std::vector<int> idx;
};
State& st() {
    static State s;
    return s;
}
// The tooltip's fade layer. Was a function-local static: its ~Layer ran SDL_DestroyTexture during static destruction, after
// SDL_DestroyRenderer / SDL_Quit (a 0xC0000005 in SDL_render.c on quit). kit::shutdown releases it in time.
Layer& tooltipLayer() {
    static Layer l;
    return l;
}

uint8_t ch(Argb c, int shift) { return static_cast<uint8_t>((c >> shift) & 0xFF); }

// ---------------------------------------------------------------- colour science

float toLinear(float c) { return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f); }
float toSrgb(float c) { return c <= 0.0031308f ? c * 12.92f : 1.055f * std::pow(c, 1 / 2.4f) - 0.055f; }

struct Lch {
    float L, C, h;
};
Lch toLch(uint32_t rgb) {
    const float r = toLinear(ch(rgb, 16) / 255.0f), g = toLinear(ch(rgb, 8) / 255.0f), b = toLinear(ch(rgb, 0) / 255.0f);
    const float l = std::cbrt(0.4122214708f * r + 0.5363325363f * g + 0.0514459929f * b);
    const float m = std::cbrt(0.2119034982f * r + 0.6806995451f * g + 0.1073969566f * b);
    const float s = std::cbrt(0.0883024619f * r + 0.2817188376f * g + 0.6299787005f * b);
    const float L = 0.2104542553f * l + 0.7936177850f * m - 0.0040720468f * s;
    const float A = 1.9779984951f * l - 2.4285922050f * m + 0.4505937099f * s;
    const float B = 0.0259040371f * l + 0.7827717662f * m - 0.8086757660f * s;
    return {L, std::sqrt(A * A + B * B), std::atan2(B, A)};
}
// False when out of the sRGB gamut (out is clamped anyway).
bool fromLch(Lch c, uint32_t& out) {
    const float A = c.C * std::cos(c.h), B = c.C * std::sin(c.h);
    const float l = c.L + 0.3963377774f * A + 0.2158037573f * B;
    const float m = c.L - 0.1055613458f * A - 0.0638541728f * B;
    const float s = c.L - 0.0894841775f * A - 1.2914855480f * B;
    const float l3 = l * l * l, m3 = m * m * m, s3 = s * s * s;
    const float rgb[3] = {4.0767416621f * l3 - 3.3077115913f * m3 + 0.2309699292f * s3,
                          -1.2684380046f * l3 + 2.6097574011f * m3 - 0.3413193965f * s3,
                          -0.0041960863f * l3 - 0.7034186147f * m3 + 1.7076147010f * s3};
    bool in = true;
    uint32_t v = 0;
    for (float x : rgb) {
        if (x < -1e-4f || x > 1.0001f) in = false;
        const float sr = toSrgb(std::clamp(x, 0.0f, 1.0f));
        v = (v << 8) | static_cast<uint32_t>(std::lround(std::clamp(sr, 0.0f, 1.0f) * 255));
    }
    out = v;
    return in;
}
uint32_t lchToRgb(Lch c) {
    uint32_t out = 0;
    for (int i = 0; i < 60 && !fromLch(c, out); ++i) c.C *= 0.97f;  // gamut map: lower chroma, keep hue and lightness
    return out;
}

double luminance(uint32_t rgb) {
    const double r = toLinear(ch(rgb, 16) / 255.0f), g = toLinear(ch(rgb, 8) / 255.0f), b = toLinear(ch(rgb, 0) / 255.0f);
    return 0.2126 * r + 0.7152 * g + 0.0722 * b;
}

uint32_t mixRgb(uint32_t a, uint32_t b, float t) {
    auto m = [&](int s) { return static_cast<uint32_t>(std::lround(ch(a, s) + (ch(b, s) - ch(a, s)) * t)) << s; };
    return m(16) | m(8) | m(0);
}

constexpr uint32_t kBase[] = {0x0B0B0D, 0x151518};  // bg, panel (the contrast references of 1.4)

Look derive(uint32_t accentRgbIn, uint32_t tint) {
    Look l = st().base;
    const uint32_t a = st().classic ? 0xFFD800u : clampAccent(accentRgbIn);  // Classic: the original's gold focus everywhere
    l.accent = argb(a);
    l.accentText = contrast(a, l.inkLight) >= contrast(a, l.inkDark) ? l.inkLight : l.inkDark;
    if (tint) {
        l.bg = argb(mixRgb(l.bg & 0xFFFFFF, tint, 0.08f));
        l.panel = argb(mixRgb(l.panel & 0xFFFFFF, tint, 0.12f));
    }
    return l;
}

// ---------------------------------------------------------------- geometry

float hp() { return 0.5f / std::max(0.01f, st().canvas.scale); }  // half a device pixel in u

void flush(SDL_Renderer* r) {
    State& g = st();
    if (!g.idx.empty() && g.geomOk &&
        SDL_RenderGeometry(r, nullptr, g.v.data(), static_cast<int>(g.v.size()), g.idx.data(), static_cast<int>(g.idx.size())) != 0)
        g.geomOk = false;
    g.v.clear();
    g.idx.clear();
}
int vert(float x, float y, Argb c) {
    State& g = st();
    SDL_Vertex v;
    v.position = {x, y};
    v.color = {ch(c, 16), ch(c, 8), ch(c, 0), static_cast<uint8_t>(std::lround(ch(c, 24) * g.alpha))};
    v.tex_coord = {0, 0};
    g.v.push_back(v);
    return static_cast<int>(g.v.size()) - 1;
}
void tri(int a, int b, int c) {
    State& g = st();
    g.idx.push_back(a);
    g.idx.push_back(b);
    g.idx.push_back(c);
}

int cornerSegs(float rad) { return std::clamp(static_cast<int>(std::ceil(rad * st().canvas.scale / 1.6f)), 1, 20); }

// The outline of rc grown by d (rounded corners radius max(0, rad + d)); segs per corner fixed so offsets line up.
void roundPath(FRect rc, float rad, float d, int segs, std::vector<SDL_FPoint>& out) {
    out.clear();
    const FRect o = rc.inset(-d);
    const float re = std::max(0.0f, rad + d);
    const float cxs[4] = {o.x + re, o.r() - re, o.r() - re, o.x + re};
    const float cys[4] = {o.y + re, o.y + re, o.b() - re, o.b() - re};
    for (int c = 0; c < 4; ++c) {
        const float a0 = kPi + c * kPi / 2;
        for (int i = 0; i <= segs; ++i) {
            const float a = a0 + (kPi / 2) * static_cast<float>(i) / segs;
            out.push_back({cxs[c] + re * std::cos(a), cys[c] + re * std::sin(a)});
        }
    }
}

using ColorAt = Argb (*)(float y, const void* ctx);
struct Grad {
    Argb top, bottom;
    float y0, h;
};
Argb gradAt(float y, const void* ctx) {
    const Grad& g = *static_cast<const Grad*>(ctx);
    return mix(g.top, g.bottom, g.h <= 0 ? 0 : std::clamp((y - g.y0) / g.h, 0.0f, 1.0f));
}
Argb solidAt(float, const void* ctx) { return *static_cast<const Argb*>(ctx); }

// Filled rounded rect: solid out to `inner`, fading to `edge` alpha 0 at `outer` (offsets from the rect edge).
void roundMesh(SDL_Renderer* r, FRect rc, float rad, float inner, float outer, ColorAt colorAt, const void* ctx, float outerAlpha = 0) {
    if (rc.w <= 0 || rc.h <= 0) return;
    rad = std::clamp(rad, 0.0f, std::min(rc.w, rc.h) / 2);
    const int segs = cornerSegs(rad + std::max(0.0f, outer));
    static std::vector<SDL_FPoint> pin, pout;
    roundPath(rc, rad, inner, segs, pin);
    roundPath(rc, rad, outer, segs, pout);
    const int n = static_cast<int>(pin.size());
    const int c = vert(rc.cx(), rc.cy(), colorAt(rc.cy(), ctx));
    const int base = static_cast<int>(st().v.size());
    for (int i = 0; i < n; ++i) vert(pin[i].x, pin[i].y, colorAt(pin[i].y, ctx));
    for (int i = 0; i < n; ++i) {
        const Argb cc = colorAt(pout[i].y, ctx);
        vert(pout[i].x, pout[i].y, withAlpha(cc, outerAlpha));
    }
    for (int i = 0; i < n; ++i) {
        const int j = (i + 1) % n;
        tri(c, base + i, base + j);
        tri(base + i, base + n + i, base + n + j);
        tri(base + i, base + n + j, base + j);
    }
    flush(r);
}

// Ring between offsets d0 < d1 of a rounded rect, AA on both sides.
void ringMesh(SDL_Renderer* r, FRect rc, float rad, float d0, float d1, Argb c) {
    if (rc.w <= 0 || rc.h <= 0 || d1 <= d0) return;
    rad = std::clamp(rad, 0.0f, std::min(rc.w, rc.h) / 2);
    const float h = hp();
    float offs[4];
    Argb cols[4];
    if (d1 - d0 >= 2 * h) {
        offs[0] = d0 - h; offs[1] = d0 + h; offs[2] = d1 - h; offs[3] = d1 + h;
    } else {
        const float m = (d0 + d1) / 2;
        offs[0] = m - h; offs[1] = m; offs[2] = m; offs[3] = m + h;
        c = withAlpha(c, (d1 - d0) / (2 * h));
    }
    cols[0] = withAlpha(c, 0); cols[1] = c; cols[2] = c; cols[3] = withAlpha(c, 0);
    const int segs = cornerSegs(rad + d1);
    static std::vector<SDL_FPoint> p[4];
    for (int k = 0; k < 4; ++k) roundPath(rc, rad, offs[k], segs, p[k]);
    const int n = static_cast<int>(p[0].size());
    const int base = static_cast<int>(st().v.size());
    for (int k = 0; k < 4; ++k)
        for (int i = 0; i < n; ++i) vert(p[k][i].x, p[k][i].y, cols[k]);
    for (int k = 0; k < 3; ++k)
        for (int i = 0; i < n; ++i) {
            const int j = (i + 1) % n, a = base + k * n, b = base + (k + 1) * n;
            tri(a + i, b + i, b + j);
            tri(a + i, b + j, a + j);
        }
    flush(r);
}

void fallbackRect(SDL_Renderer* r, FRect rc, Argb c) {
    c = withAlpha(c, st().alpha);
    if (ch(c, 24) == 0) return;
    SDL_SetRenderDrawColor(r, ch(c, 16), ch(c, 8), ch(c, 0), ch(c, 24));
    fillRectPx(r, rc);
}

// ---------------------------------------------------------------- text helpers

const TrueTypeFont* face(Weight w) {
    Fonts& f = st().fonts;
    const TrueTypeFont* p = w == Weight::Display ? (f.display ? f.display.get() : f.heavy ? f.heavy.get() : f.bold.get())
                            : w == Weight::Heavy ? (f.heavy ? f.heavy.get() : f.bold.get()) : w == Weight::Bold ? f.bold.get() : nullptr;
    return p ? p : f.regular.get();
}
bool pixelText() {
    State& g = st();
    if (g.forceSmooth && !g.forcePixel && face(Weight::Regular)) return false;
    // The pixel font only when chosen (Options > Menu font: Pixel) or when no smooth face loaded; small canvases stay smooth.
    // The Classic menu look is the game's own font too, except in the languages it has no letters for (CJK, Arabic, Cyrillic).
    if (g.classic && g.skin) {
        const std::string& code = lang::current();
        if (code != "ja" && code != "zh" && code != "ko" && code != "ar" && code != "ru" && code != "uk") return true;
    }
    return g.forcePixel || g.menuFont == 2 || !face(Weight::Regular);
}
bool pixelText(Weight w) {
    State& g = st();
    if (w == Weight::Display) {
        if (g.fonts.headerFontStyle == 3) return true;  // Pixel choice
        if (g.fonts.customDisplay && !g.classic) return false;  // Mario / Mario Maker font (Classic: the game's own letters)
    }
    return pixelText();
}
float ttfSize(const TrueTypeFont* f, float em) { return em * f->emToHeight(); }

}  // namespace

// ================================================================ colours

Argb withAlpha(Argb c, float a) {
    const float v = ch(c, 24) * std::clamp(a, 0.0f, 1.0f);
    return (static_cast<uint32_t>(std::lround(v)) << 24) | (c & 0xFFFFFF);
}

Argb mix(Argb a, Argb b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    auto m = [&](int s) { return static_cast<uint32_t>(std::lround(ch(a, s) + (ch(b, s) - ch(a, s)) * t)) << s; };
    return m(24) | m(16) | m(8) | m(0);
}

Look baseLook() {
    Look l;
    l.bg = argb(0x0B0B0D);
    l.panel = argb(0x151518);
    l.panelAlt = argb(0x1E1E22);
    l.window = argb(0x222227);
    l.border = argb(0x2C2C32);
    l.rim = argb(0xFFFFFF, 20);  // white 8%
    l.button = argb(0x28282E);
    l.hover = argb(0x35353C);
    l.press = argb(0x404048);
    l.text = argb(0xE4E4E9);
    l.textDim = argb(0xBFBFC8);  // ~75% white: secondary text (b55: was 0x8A8A94, too dim)
    l.textBright = argb(0xFFFFFF);
    l.icon = argb(0xC4C4CC);
    l.iconOff = argb(0x505058);
    l.accent = argb(0xE60012);
    l.accentText = argb(0xFFFFFF);
    l.focus = argb(0xF2F2F5);
    l.ok = argb(0x48C778);
    l.warn = argb(0xF0B232);
    l.danger = argb(0xEB6058);
    l.scrim = argb(0x000000, 153);  // 60%
    l.bracket = argb(0xE8242C);
    l.textSoft = argb(0xC9C9D2);
    l.shadow = argb(0x000000);
    l.buttonTop = argb(0x34343C);
    l.hoverTop = argb(0x45454E);
    l.knob = argb(0xFFFFFF);
    l.bubble = argb(0xFFFFFF);
    l.bubbleInk = argb(0x111114);
    l.inkDark = argb(0x111114);
    l.inkLight = argb(0xFFFFFF);
    l.shadowAlpha = 255;
    return l;
}

double contrast(uint32_t a, uint32_t b) {
    double la = luminance(a & 0xFFFFFF), lb = luminance(b & 0xFFFFFF);
    if (la < lb) std::swap(la, lb);
    return (la + 0.05) / (lb + 0.05);
}

uint32_t textOn(uint32_t a) { return contrast(a, 0xFFFFFF) >= contrast(a, 0x111114) ? 0xFFFFFF : 0x111114; }

uint32_t clampAccent(uint32_t rgb) {
    Lch c = toLch(rgb & 0xFFFFFF);
    c.L = std::clamp(c.L, 0.55f, 0.75f);
    c.C = std::clamp(c.C, 0.10f, 0.25f);
    uint32_t out = lchToRgb(c);
    for (int i = 0; i < 60; ++i) {
        out = lchToRgb(c);
        const uint32_t t = textOn(out);
        const bool rim = contrast(out, kBase[0]) >= 3 && contrast(out, kBase[1]) >= 3;
        const bool txt = contrast(out, t) >= 4.5;
        if (rim && txt) return out;
        if (!rim || t != 0xFFFFFF) c.L += 0.01f;  // dark text or too dark for the panel: lighter
        else c.L -= 0.01f;                          // white text: darker
        c.L = std::clamp(c.L, 0.3f, 0.95f);
    }
    return out;
}

uint32_t seedFromSky(uint32_t sky) {
    Lch c = toLch(sky & 0xFFFFFF);
    c.C = std::max(c.C, 0.12f);
    return lchToRgb(c);
}

uint32_t styleSeed(std::string_view style) {
    std::string s(style);
    for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    struct Row {
        const char* names;
        uint32_t seed;
    };
    // Section 1.3 table (designer-picked). Names are style folders; '|' separates spellings.
    static const Row rows[] = {
        {"SMB|SMBLL|SMAS|ASMB|SMB1", 0xE4472C}, {"SMB2|SMBS|SMB2USA", 0x3E7BE8}, {"SMB3|SMA4", 0xF2A81D},
        {"SMW|SMEW", 0xE8B020}, {"YOSHIISLAND|YOSHISISLAND|SMW2|YI", 0x58B848},
        {"SML1|SML1GB|SML2|SML2COLOR|SML|SML2C", 0x8BAC0F}, {"NSMB|NSMBDS", 0xE25A1C}, {"NSMBWII|NSMBW|NSMBU", 0x2D9CDB},
        {"SM64|SMO", 0xF0C419}, {"WARIOLAND|WL|WL2|WARIOLAND2", 0xC88A1A}, {"MARIOARCADE|MARIOINKA", 0xD23CA8},
        {"MEGASMM", 0xFFCF3D}};
    for (const Row& row : rows) {
        std::string_view list = row.names;
        size_t start = 0;
        while (start <= list.size()) {
            size_t end = list.find('|', start);
            if (end == std::string_view::npos) end = list.size();
            if (list.substr(start, end - start) == s) return row.seed;
            start = end + 1;
        }
    }
    return 0;
}

uint32_t accentRgb(int choice) {
    static constexpr uint32_t c[] = {0, 0xE60012, 0x4F8CFF, 0xF59E0B, 0xFF7A1A, 0xA855F7};
    return choice > 0 && choice < kAccentCount ? c[choice] : 0;
}

const char* accentName(int choice) {
    static constexpr const char* n[] = {"Follow style", "AntonCut Red", "Anton Blue", "SMW Gold", "Arcade Orange", "Studio Purple"};
    return n[std::clamp(choice, 0, kAccentCount - 1)];
}

// Secondary text must reach WCAG AA (4.5:1) on every surface it sits on: nudge it toward the primary text colour.
static Argb legibleOn(Argb fg, Argb toward, const Argb* bgs, int n) {
    auto ok = [&](Argb c) {
        for (int i = 0; i < n; ++i)
            if (contrast(c & 0xFFFFFF, bgs[i] & 0xFFFFFF) < 4.5) return false;
        return true;
    };
    for (int i = 0; i <= 20 && !ok(fg); ++i) fg = mix(fg, toward, 0.1f * (i < 10 ? 1 : 0.5f)) | 0xFF000000;
    return fg;
}

void setTheme(const Look& baseIn) {
    State& g = st();
    Look base = baseIn;
    const Argb surfaces[] = {base.bg, base.panel, base.panelAlt, base.window, base.button};
    base.textDim = legibleOn(base.textDim, base.text, surfaces, 5);
    base.textSoft = legibleOn(base.textSoft, base.text, surfaces, 5);
    g.base = base;
    const std::string style = g.style;
    g.style = std::string(1, '');  // forces setStyle to derive again with the new base
    setStyle(style, g.tint, g.accentChoice);
}

const Look& theme() { return st().base; }

// Options > Menu look: Classic (Anthony, 2026-12-16: "we're going to do the classic menu now ... part of this beta 7").
// The original Demo 2.1 menu colours (engine/ui/UiKit.h UiColor, confirmed from the 2019 build's UI constructors): black
// translucent boxes (panel D0, buttons B0), white text with C0C0C0 secondary, the 70 popup dim, a gold FFD800 focus. Flat:
// no soft shadows. The navy and brown come from UIElement's own 9-slices (the header plates and windows draw that art).
Look classicLook() {
    Look l = baseLook();
    l.bg = argb(0x000000);
    l.panel = argb(0x000000, 0xD0);
    l.panelAlt = argb(0x101830);
    l.window = argb(0x000000, 0xD0);
    l.border = argb(0xFFFFFF, 0x60);
    l.rim = argb(0xFFFFFF, 0x50);
    l.button = argb(0x000000, 0xB0);
    l.hover = argb(0x2A2A2A, 0xE0);
    l.press = argb(0x404040, 0xF0);
    l.text = argb(0xFFFFFF);
    l.textDim = argb(0xC0C0C0);
    l.textSoft = argb(0xE0E0E0);
    l.textBright = argb(0xFFFFFF);
    l.icon = argb(0xFFFFFF);
    l.iconOff = argb(0x707070);
    l.focus = argb(0xFFD800);
    l.scrim = argb(0x000000, 0x70);
    l.bracket = argb(0xFFD800);
    l.buttonTop = argb(0x000000, 0xB0);
    l.hoverTop = argb(0x2A2A2A, 0xE0);
    l.knob = argb(0xFFFFFF);
    l.shadowAlpha = 0;
    return l;
}

namespace {
Look g_savedTheme;
Shapes g_savedShapes;
}  // namespace

void setClassicMenus(bool on) {
    State& g = st();
    if (g.classic == on) return;
    if (on) {
        g_savedTheme = g.base;
        g_savedShapes = shapes();
        Shapes sh;
        sh.pills = sh.roundIcons = false;
        sh.squareWindows = true;
        sh.focusLift = 1.0f;  // the original's focus is a colour, nothing moves
        setShapes(sh);
        g.classic = true;
        setTheme(classicLook());
    } else {
        g.classic = false;
        setShapes(g_savedShapes);
        setTheme(g_savedTheme);
    }
}
bool classicMenus() { return st().classic; }

// The original UIElement art, at a whole number of device pixels per art pixel (crisp at any canvas scale), inside rc.
bool artPanel(SDL_Renderer* r, FRect rc, int style, Argb tint) {
    const UiSkin* skin = st().skin;
    if (!skin || rc.w <= 0 || rc.h <= 0) return false;
    const float s = std::max(0.01f, st().canvas.scale);
    const int k = std::max(1, static_cast<int>(std::floor(s + 0.01f)));
    const int x0 = static_cast<int>(std::lround(rc.x * s)), y0 = static_cast<int>(std::lround(rc.y * s));
    const int x1 = static_cast<int>(std::lround(rc.r() * s)), y1 = static_cast<int>(std::lround(rc.b() * s));
    const UiRect u{(x0 + k - 1) / k, (y0 + k - 1) / k, std::max(1, x1 / k - (x0 + k - 1) / k), std::max(1, y1 / k - (y0 + k - 1) / k)};
    const uint32_t alpha = static_cast<uint32_t>(std::lround(((tint >> 24) & 0xFF) * opacity()));
    if (alpha == 0) return true;  // faded out (UiSkin reads alpha 0 as opaque)
    float sx = 1, sy = 1;
    SDL_RenderGetScale(r, &sx, &sy);
    SDL_RenderSetScale(r, static_cast<float>(k), static_cast<float>(k));
    skin->panel(r, u, static_cast<PanelStyle>(style), (alpha << 24) | (tint & 0xFFFFFF));
    SDL_RenderSetScale(r, sx, sy);
    return true;
}

uint32_t areaRgb(Area a) {
    switch (a) {
        case Area::Adventure: return 0xE52521;
        case Area::Levels: return 0x2E9E3E;
        case Area::StagePack: return 0x1E7FD0;
        case Area::Challenge: return 0x8A3FD1;
        case Area::Editor: return 0xE8A10C;
        case Area::Options: return 0x1E7FD0;
        default: return 0;
    }
}

Area area() { return st().area; }

AreaScope::AreaScope(Area a) {
    const State& g = st();
    area_ = g.area;
    style_ = g.style;
    tint_ = g.tint;
    accentChoice_ = g.accentChoice;
    started_ = g.started;
    setArea(a);
}

AreaScope::~AreaScope() {
    State& g = st();
    g.area = area_;
    if (!started_) return;
    g.style += '\x01';  // whatever was drawn inside (its own setStyle too): derive the saved colours again
    setStyle(style_, tint_, accentChoice_);
}

void setArea(Area a) {
    State& g = st();
    if (g.started && g.area == a) return;
    g.area = a;
    if (!g.started) return;
    const std::string style = g.style;
    g.started = true;
    g.style += '\x01';  // force setStyle to rebuild with the new area
    setStyle(style, g.tint, g.accentChoice);
    // A new area is a new screen: its colours from its first frame, no fade from the last area's (Anthony, ship 67: "it
    // goes from red to like blue, and I can see it change when I go into the menu"). Style / tint changes still ease.
    g.from = g.to;
    g.cur = g.to;
    g.fadeStart = -10;
}

void setStyle(std::string_view style, uint32_t tintRgb, int accentChoice) {
    State& g = st();
    if (g.started && g.style == style && g.tint == tintRgb && g.accentChoice == accentChoice) return;
    g.style = std::string(style);
    g.tint = tintRgb;
    g.accentChoice = accentChoice;
    uint32_t seed = accentRgb(accentChoice);
    if (!seed) seed = areaRgb(g.area);
    if (!seed) seed = styleSeed(style);
    if (!seed) seed = tintRgb ? seedFromSky(tintRgb) : 0xE60012;
    const Look next = derive(seed, tintRgb);
    // Snap immediately (no red->blue morph when opening Pause or switching menus, Anthony).
    g.from = next;
    g.to = next;
    g.cur = next;
    g.fadeStart = -10;
    g.started = true;
}

const Look& look() {
    State& g = st();
    if (!g.started) setStyle("", 0, FollowStyle);
    const float p = std::clamp((anim::now() - g.fadeStart) / anim::tPanel, 0.0f, 1.0f);
    if (p >= 1) { g.cur = g.to; return g.cur; }
    const float e = anim::kOut.at(p);
    const Argb* a = &g.from.bg;
    const Argb* b = &g.to.bg;
    Argb* o = &g.cur.bg;
    for (size_t i = 0; i < sizeof(Look) / sizeof(Argb); ++i) o[i] = mix(a[i], b[i], e);
    return g.cur;
}

// ================================================================ canvas

// Options > UI size (Anthony, ship 62: "UI scale small is like UI scale large ... why are they huge"): the kit canvas was
// always outH / 240, so the setting never reached the kit menus and 1080p drew them at 4.5 px per unit.
// Then (Anthony: "why can't we just have a slider for percentages"): a percentage, 100% = a 300-unit canvas.
static int gUiPercent = 100;
void setUiPercent(int percent) { gUiPercent = std::clamp(percent, 50, 125); }
int uiPercent() { return gUiPercent; }
float canvasHeight(int outH) {
    if (outH < 480) return 240.0f;  // the 3DS / a small window: the designed 240 (pixel mode)
    return std::max(240.0f, 300.0f * 100.0f / static_cast<float>(gUiPercent));  // never under the menus' designed 240
}
float scaleFor(int outH) { return std::max(1.0f, static_cast<float>(outH) / canvasHeight(outH)); }

Canvas begin(SDL_Renderer* r, int outW, int outH) {
    State& g = st();
    SDL_RenderGetScale(r, &g.savedSx, &g.savedSy);
    SDL_RenderGetViewport(r, &g.savedVp);
    int ow = 0, oh = 0;
    if (SDL_Texture* t = SDL_GetRenderTarget(r)) SDL_QueryTexture(t, nullptr, nullptr, &ow, &oh);
    else SDL_GetRendererOutputSize(r, &ow, &oh);
    if (outW > 0 && outH > 0) { ow = outW; oh = outH; }  // e.g. the 3DS bottom screen (320x240)
    const float s = scaleFor(oh);
    SDL_RenderSetViewport(r, nullptr);
    SDL_RenderSetScale(r, s, s);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    g.canvas.scale = s;
    g.canvas.w = ow / s;
    g.canvas.h = oh / s;
    // Auto = the smooth font at every size (Anthony Dec 10: the pixel fallback in small windows was "really ugly"); Pixel stays a choice.
    // canvas.pixel is the SMALL-SCREEN layout: an output under 480 lines (the 3DS, 400x240 / 320x240, a tiny window), the same
    // test as canvasHeight's designed 240, which the compact layouts were made for. It is keyed on the output size, never on
    // the scale: a PC window at a small UI size (720p at 80%, 1080p at 50%) keeps the full layout (review of Beta 6.5 #168).
    // The font stays smooth there (pixelText) and never draws under kMinSmoothPx (rows 168 / 176: 5 px smooth text was
    // unreadable at 320x240).
    g.canvas.pixel = g.forcePixel || g.menuFont == 2 || oh < 480;
    look();
    return g.canvas;
}

Canvas beginScaled(SDL_Renderer* r, float scale) {
    State& g = st();
    SDL_RenderGetScale(r, &g.savedSx, &g.savedSy);
    SDL_RenderGetViewport(r, &g.savedVp);
    int ow = 0, oh = 0;
    if (SDL_Texture* t = SDL_GetRenderTarget(r)) SDL_QueryTexture(t, nullptr, nullptr, &ow, &oh);
    else SDL_GetRendererOutputSize(r, &ow, &oh);
    const float s = std::max(0.25f, scale);
    SDL_RenderSetViewport(r, nullptr);
    SDL_RenderSetScale(r, s, s);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    g.canvas.scale = s;
    g.canvas.w = ow / s;
    g.canvas.h = oh / s;
    g.canvas.pixel = g.forcePixel || g.menuFont == 2;  // Auto = smooth at every editor size too (Anthony Dec 10)
    look();
    return g.canvas;
}

void end(SDL_Renderer* r) {
    State& g = st();
    SDL_RenderSetScale(r, g.savedSx, g.savedSy);
    SDL_RenderSetViewport(r, &g.savedVp);
}

const Canvas& canvas() { return st().canvas; }

float opacity() { return st().alpha; }
void setOpacity(float a) { st().alpha = std::clamp(a, 0.0f, 1.0f); }

// ================================================================ text

// Our own UI fonts (Noto Sans, OFL, data/ours/Resources/Font/ui*.ttf; Beta 6.5): found in every font folder (fontFile: the exe's
// folder, Ours/ - where the 3DS / Wii / Android packs keep data/ours - and the data folders), not only next to the exe. Without
// them every build off Windows had no smooth face and drew the pixel font by default (Anthony: Pixel is only an Options choice).
static std::string ownUiFont(const char* file) {
    const std::string p = fontFile(file);
    return p.empty() ? vfs::baseDir() + "Resources/Font/" + file : p;
}

// The size the faces are baked at, and how many faces load. Desktop / Android: 56 px, four faces (sharp at 4K).
// 3DS / Wii (review of Beta 6.5): 22 px in a 512x512 atlas, Regular + Bold only; their screens never draw text bigger
// than ~24 px, and linear memory on an Old 3DS cannot spare ~16 MB of font atlases.
#if defined(__3DS__) || defined(__WII__)
constexpr int kAtlasPx = 22;
constexpr bool kFewFaces = true;
#else
constexpr int kAtlasPx = 56;
constexpr bool kFewFaces = false;
#endif

static void loadDisplayFace(SDL_Renderer* r) {
    State& g = st();
    if (!r) return;
    std::string dir;
    if (const char* win = std::getenv("WINDIR")) dir = std::string(win) + "/Fonts/";
    const std::string own = vfs::baseDir() + "Resources/Font/";
    const int style = g.fonts.headerFontStyle;
    g.fonts.customDisplay = false;
    if (style == 1 || style == 2) {
        const char* file = style == 1 ? "MARIO_Font_v3_Solid.otf" : "MARIOMAKER.otf";
        std::vector<std::string> paths;
        paths.push_back(vfs::userDir() + "Fonts/" + file);
        paths.push_back(vfs::userDir() + "Fonts/Header.otf");
        for (const std::string& d : g.fonts.fontSearchDirs) {
            paths.push_back(d + "/Resources/Font/" + file);
            paths.push_back(d + "/Fonts/" + file);
        }
        paths.push_back(own + file);
        g.fonts.display = TrueTypeFont::load(r, paths, kAtlasPx);
        g.fonts.customDisplay = static_cast<bool>(g.fonts.display);
    }
    if (!g.fonts.customDisplay) {
        if (kFewFaces) g.fonts.display.reset();  // 3DS / Wii: the default header is the Bold face (face() falls back)
        else g.fonts.display = TrueTypeFont::load(r, {dir + "seguibl.ttf", ownUiFont("ui-black.ttf"), dir + "segoeuib.ttf", ownUiFont("ui-bold.ttf"), ownUiFont("ui.ttf")}, kAtlasPx);
    }
}

void setFontSearchDirs(std::vector<std::string> dirs) {
    st().fonts.fontSearchDirs = std::move(dirs);
    if (!st().fonts.iconOutline) st().fonts.iconsTried = false;  // the Phosphor icons look in these too (fontDirs)
    if (st().fontsTried && st().fonts.renderer) {
        if (!st().fonts.regular) {  // the UI faces were looked for before the data folders were known: again, with them
            SDL_Renderer* r = st().fonts.renderer;
            st().fontsTried = false;
            loadFonts(r);
        } else {
            loadDisplayFace(st().fonts.renderer);
        }
    }
}

void setHeaderFont(int style) {
    State& g = st();
    const int clamped = std::clamp(style, 0, 3);
    if (g.fonts.headerFontStyle == clamped && g.fontsTried) return;
    g.fonts.headerFontStyle = clamped;
    if (g.fontsTried && g.fonts.renderer) loadDisplayFace(g.fonts.renderer);
}

int headerFont() { return st().fonts.headerFontStyle; }

void loadFonts(SDL_Renderer* r) {
    State& g = st();
    if (g.fontsTried) return;
    g.fontsTried = true;
    g.fonts.renderer = r;
    const Uint32 t0 = SDL_GetTicks();  // (SDL_GetTicks: the 3DS / Wii SDL ports predate SDL_GetTicks64)
    std::string dir;
    if (const char* win = std::getenv("WINDIR")) dir = std::string(win) + "/Fonts/";
    g.fonts.regular = TrueTypeFont::load(r, {dir + "segoeui.ttf", ownUiFont("ui.ttf"), dir + "arial.ttf"}, kAtlasPx);
    if (kFewFaces) {
        // 3DS / Wii (review of Beta 6.5): two faces only, Regular + Bold (ui-bold); Heavy and the default Display header
        // fall back to Bold in face(). Four 1024x1024 atlases were ~16 MB of textures plus ~1,300 glyphs rasterised on
        // the CPU at boot.
        g.fonts.bold = TrueTypeFont::load(r, {ownUiFont("ui-bold.ttf"), ownUiFont("ui-semibold.ttf"), ownUiFont("ui.ttf")}, kAtlasPx);
    } else {
        g.fonts.bold = TrueTypeFont::load(r, {dir + "seguisb.ttf", ownUiFont("ui-semibold.ttf"), dir + "segoeuib.ttf", ownUiFont("ui.ttf")}, kAtlasPx);
        g.fonts.heavy = TrueTypeFont::load(r, {dir + "segoeuib.ttf", ownUiFont("ui-bold.ttf"), dir + "seguisb.ttf", ownUiFont("ui.ttf")}, kAtlasPx);
    }
    // Menu headers (Anthony, 2026-12-01 & 2026-12-03 row 46): Default / Mario / Mario Maker / Pixel.
    loadDisplayFace(r);
    SDL_Log("kit fonts: %d face(s) at %d px in %llu ms", (g.fonts.regular ? 1 : 0) + (g.fonts.bold ? 1 : 0) + (g.fonts.heavy ? 1 : 0) +
            (g.fonts.display ? 1 : 0), kAtlasPx, static_cast<unsigned long long>(SDL_GetTicks() - t0));
    if (g.fonts.bold) g.fonts.bold->setBold(true);
    if (g.fonts.heavy) g.fonts.heavy->setBold(true);
    setTextLanguage(lang::current());
    lang::onChange() = [](const std::string& code) { setTextLanguage(code); };
}

void shutdown() {
    Fonts& f = st().fonts;
    f.regular.reset();
    f.bold.reset();
    f.heavy.reset();
    f.display.reset();
    f.customDisplay = false;
    f.renderer = nullptr;
    f.iconOutline.reset();
    f.iconFill.reset();
    f.iconBold.reset();
    st().fontsTried = false;
    f.iconsTried = false;
    st().skin = nullptr;
    tooltipLayer().release();  // its texture goes before the renderer too
}

void setPixelFont(const UiSkin* skin) { st().skin = skin; }
const UiSkin* pixelFont() { return st().skin; }
void forcePixelText(bool on) { st().forcePixel = on; }
bool smoothTextAvailable() { return face(Weight::Regular) != nullptr && !st().forcePixel; }
SmoothText::SmoothText(bool on) : prev_(st().forceSmooth) { st().forceSmooth = on && smoothTextAvailable(); }
SmoothText::~SmoothText() { st().forceSmooth = prev_; }
void setMenuFont(int mode) { st().menuFont = std::clamp(mode, 0, 2); }
int menuFont() { return st().menuFont; }

void setMinTextScale(float pxPerUnit) { st().minTextScale = pxPerUnit; }

namespace {
// Smooth text on a small canvas never draws under this many device pixels (its size, ~ the em; caps ~6.5 px, about the
// pixel font's 7). The compact layouts were made for the 8 px pixel-font cell, which this fits.
constexpr float kMinSmoothPx = 9.0f;
float glyphSize(float size) {  // the size glyphs are drawn at (setMinTextScale)
    const float m = st().minTextScale, sc = st().canvas.scale;
    float g = m > sc && sc > 0 ? size * m / sc : size;
    if (st().canvas.pixel && sc > 0) g = std::max(g, kMinSmoothPx / sc);
    return g;
}
}  // namespace

namespace {
// Text split into runs and button glyphs (engine/ui/ButtonGlyph.h): f(run, 0) for text, f({}, codepoint) for a glyph.
template <class F>
void forRuns(std::string_view s, F&& f) {
    size_t start = 0;
    for (size_t i = 0; i < s.size();) {
        if (const unsigned cp = glyph::at(s, i)) {
            if (i > start) f(s.substr(start, i - start), 0u);
            f(std::string_view{}, cp);
            i += 3;
            start = i;
        } else {
            ++i;
        }
    }
    if (start < s.size()) f(s.substr(start), 0u);
}
float glyphW(float g) { return g * 0.95f; }  // a button shape's advance, in u at glyph size g
}  // namespace

// Classic menu look on a big canvas: the pixel font sized like the smooth text it replaces (a cell about 0.8 of the line
// box), at a whole number of device pixels per font pixel so it stays crisp. Returns device pixels per font pixel, 0 = the
// plain 1 font pixel per unit (the 416x240 pixel canvas, and the Pixel menu font the player picked, as before).
static int classicTextPx(float size) {
    const State& g = st();
    if (!g.classic || g.canvas.pixel || g.forcePixel || g.menuFont == 2) return 0;
    return std::max(1, static_cast<int>(std::lround(size * 0.135f * g.canvas.scale)));
}
static float pixelUnit(float size) {
    const int k = classicTextPx(size);
    return k ? k / std::max(0.01f, st().canvas.scale) : 1.0f;
}

float textW(std::string_view s, float size, Weight w) {
    s = lang::trv(s);  // UI language (engine/ui/Lang.h)
    if (pixelText(w)) {
        // The pixel font is ASCII only: UTF-8 text (a translation) is folded for it (lang::pixelSafe).
        const std::string p = lang::pixelSafe(s);
        return (st().skin ? static_cast<float>(st().skin->font().textWidth(p)) : p.size() * 6.0f) * pixelUnit(size);
    }
    const TrueTypeFont* f = face(w);
    const float g = glyphSize(size), px = ttfSize(f, g);
    float total = 0;
    forRuns(s, [&](std::string_view run, unsigned cp) { total += cp ? glyphW(g) : f->widthF(run, px); });
    return total;
}

float lineH(float size) {
    if (pixelText()) return classicTextPx(size) ? std::max(BitmapFont::kCell * pixelUnit(size), size * 1.35f) : static_cast<float>(BitmapFont::kCell);
    // Small canvas: the compact layouts' 8 u cell, so the raised minimum (glyphSize) sits centred in the rows made for it.
    if (st().canvas.pixel) return std::max(static_cast<float>(BitmapFont::kCell), size * 1.35f);
    return size * 1.35f;
}

void text(SDL_Renderer* r, std::string_view s, float x, float y, float size, Argb c, Align a, Weight w) {
    s = lang::trv(s);  // UI language (engine/ui/Lang.h)
    c = withAlpha(c, st().alpha);
    if (s.empty() || ch(c, 24) == 0) return;
    const float tw = textW(s, size, w);
    const float left = a == Align::Left ? x : a == Align::Center ? x - tw / 2 : x - tw;
    if (pixelText(w)) {
        if (!st().skin) return;
        if (const int k = classicTextPx(size)) {  // Classic on a big canvas: k device pixels per font pixel
            const float s0 = st().canvas.scale, fu = k / std::max(0.01f, s0);
            const float top = y + (lineH(size) - BitmapFont::kCell * fu) / 2;
            float sx = 1, sy = 1;
            SDL_RenderGetScale(r, &sx, &sy);
            SDL_RenderSetScale(r, sx * fu, sy * fu);
            st().skin->text(r, lang::pixelSafe(s), static_cast<int>(std::lround(left / fu)), static_cast<int>(std::lround(top / fu)), c,
                            Align::Left, BitmapFont::Style::Plain);
            SDL_RenderSetScale(r, sx, sy);
            return;
        }
        const float top = y + (lineH(size) - BitmapFont::kCell) / 2;
        st().skin->text(r, lang::pixelSafe(s), static_cast<int>(std::lround(left)), static_cast<int>(std::lround(top)), c, Align::Left,
                        BitmapFont::Style::Plain);
        return;
    }
    const TrueTypeFont* f = face(w);
    const float g = glyphSize(size);
    const float px = ttfSize(f, g);
    // Line box of 1.35 em with the cap height (~0.7 em) centred in it, like CSS (a raised minimum stays centred).
    const float baseline = y + lineH(size) / 2 + 0.35f * g;
    float pen = left;
    forRuns(s, [&](std::string_view run, unsigned cp) {
        if (!cp) {
            f->drawF(r, run, pen, baseline - f->ascentF(px), px, c);
            pen += f->widthF(run, px);
            return;
        }
        // A button shape the height of a capital, in PlayStation's colour (the text's alpha).
        const Argb gc = withAlpha(argb(glyph::colour(cp) & 0xFFFFFF, static_cast<uint8_t>(ch(c, 24))), 1.0f);
        const float d = g * 0.62f, cx = pen + glyphW(g) / 2, cy = baseline - 0.35f * g, t = std::max(g * 0.1f, 0.6f);
        if (cp == glyph::kCross) {
            line(r, cx - d / 2, cy - d / 2, cx + d / 2, cy + d / 2, t, gc);
            line(r, cx + d / 2, cy - d / 2, cx - d / 2, cy + d / 2, t, gc);
        } else if (cp == glyph::kCircle) {
            ring(r, cx, cy, d / 2, t, gc);
        } else if (cp == glyph::kSquare) {
            roundFrame(r, {cx - d / 2, cy - d / 2, d, d}, 0, t, gc);
        } else if (cp == glyph::kCoin) {  // a level text's '$': a gold coin with a darker slot (the original's Font glyph 3)
            const float cw = d * 0.7f, chh = d * 1.05f;
            roundFill(r, {cx - cw / 2, cy - chh / 2, cw, chh}, cw / 2, gc);
            line(r, cx, cy - chh * 0.25f, cx, cy + chh * 0.25f, t, withAlpha(argb(0xB06010, static_cast<uint8_t>(ch(c, 24))), 1.0f));
        } else {
            line(r, cx, cy - d / 2, cx - d / 2, cy + d / 2, t, gc);
            line(r, cx, cy - d / 2, cx + d / 2, cy + d / 2, t, gc);
            line(r, cx - d / 2, cy + d / 2, cx + d / 2, cy + d / 2, t, gc);
        }
        pen += glyphW(g);
    });
}

void textMid(SDL_Renderer* r, std::string_view s, float x, float y, float h, float size, Argb c, Align a, Weight w) {
    const float line = pixelText(w) ? lineH(size) : size * 1.35f;
    text(r, s, x, y + (h - line) / 2, size, c, a, w);
}

// ---------------------------------------------------------------- headers

HeadlineColours headlineColoursFor(std::string_view style) {
    auto starts = [&](std::string_view p) { return style.substr(0, p.size()) == p; };
    if (starts("SMW") || starts("Yoshi")) return HeadlineColours::Gold;  // Super Mario World's yellow letters
    if (starts("NSMB") || style == "SMO" || style == "SM64" || style == "Wonder" || starts("MegaSMM"))
        return HeadlineColours::Rainbow;  // the 3D-era / Maker look: a colour per letter
    return HeadlineColours::Classic;    // SMB, SMB3, Land, arcade ...: white
}

HeadlineColours headlineColoursOnPage(Argb page) {
    const float lum = (0.2126f * ((page >> 16) & 0xFF) + 0.7152f * ((page >> 8) & 0xFF) + 0.0722f * (page & 0xFF)) / 255.0f;
    return lum > 0.5f ? HeadlineColours::Ink : HeadlineColours::Classic;  // displayText's light / dark split
}

float headline(SDL_Renderer* r, std::string_view s, float cx, float cy, float height, float maxW) {
    return headline(r, s, cx, cy, height, maxW, headlineColoursFor(st().style));
}

void setHeadlineFonts(std::vector<HeadlineFont> chain) { st().headFonts = std::move(chain); }

namespace {
// displayText with the INK of the letters (their drawn pixels, from the font's own glyph boxes) centred on cy, at any size.
// The Display face's line box is taller than its capitals and they sit high in it, so centring the box (or a fixed nudge,
// the old `height * 0.14`) left headers low in their stripes at some sizes (Anthony's PAUSE shot, Beta 6).
void displayInkCentred(SDL_Renderer* r, std::string_view s, float cx, float cy, float size, Argb c) {
    const float h = lineH(size);
    if (pixelText(Weight::Display)) {
        displayText(r, s, cx, cy - h / 2, h, size, Align::Center, c);
        return;
    }
    const TrueTypeFont* f = face(Weight::Display);
    const float g = glyphSize(size), px = ttfSize(f, g);
    float top = -0.7f * px, bottom = 0;  // no ink (all spaces): a capital's height on the baseline
    if (!f->inkF(lang::trv(s), px, top, bottom)) { top = -0.7f * px; bottom = 0; }
    const float baseline = cy - (top + bottom) / 2;
    // displayText -> textMid -> text(): baseline = y + (h - 1.35 size) / 2 + lineH(size) / 2 + 0.35 g, solved for y.
    const float y = baseline - (h - size * 1.35f) / 2 - lineH(size) / 2 - 0.35f * g;
    displayText(r, s, cx, y, h, size, Align::Center, c);
}
}  // namespace

float headline(SDL_Renderer* r, std::string_view s, float cx, float cy, float height, float maxW, HeadlineColours colours) {
    State& g = st();
    if (g.alpha < 0.01f || s.empty()) return 0;
    if (!g.skin || !g.skin->font().loaded()) {  // no pixel font: the menu header look
        const float size = height * 0.9f;
        displayInkCentred(r, s, cx, cy, size, colours == HeadlineColours::Ink ? (look().text | 0xFF000000u) : 0xFFFFFFFFu);
        return textW(s, size, Weight::Display);
    }
    // The header font (Options > Video > Header font; the default on PC is Mario: MARIO_Font_v3_Solid.otf, the one the LEVELS
    // title uses): every headline / card title draws with it through displayText (thin outline, soft shadow), smooth at any scale.
    // The pixel font below is only for the "Pixel" choice or when the font file is not installed.
    if (g.fonts.customDisplay && g.fonts.display && g.fonts.headerFontStyle != 3) {  // also at 400x240: headers are big enough for the Mario font
        std::string up(s);
        for (char& ch : up) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
        // 0.82 of the height keeps letters and outline inside the stripe; the letters' ink is centred on cy (displayInkCentred).
        float size = height * 0.82f;
        if (maxW > 0) {
            const float w = textW(up, size, Weight::Display);
            if (w > maxW && w > 0) size *= maxW / w;
        }
        const Argb c = colours == HeadlineColours::Gold ? argb(0xF8D838) : colours == HeadlineColours::Ink ? (look().text | 0xFF000000u) : argb(0xFFFFFF);
        displayInkCentred(r, up, cx, cy, size, c);  // displayText outlines dark letters in white
        return textW(up, size, Weight::Display);
    }
    std::string up(s);
    for (char& ch : up) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    // Which font draws each character: the theme's own letters first (setHeadlineFonts), else the skin's (Demo 2.1).
    struct Pick {
        size_t at, len;
        unsigned code;
        const BitmapFont* font;
        TextureCache* tex;
    };
    std::vector<Pick> picks;
    int textPx = 0;  // font pixels (the outline is a separate 1 device pixel pass, not part of the width)
    // The line's ink rows in the 8-pixel cell (first inked row, one past the last), so the LETTERS centre on cy, not the cell:
    // the Demo 2.1 Font.png capitals fill rows 0-6 [C, measured from the file], SML1's 1-6, a few styles' 0-7.
    int inkTop = BitmapFont::kCell, inkBottom = 0;
    for (size_t i = 0; i < up.size();) {
        size_t j = i;
        const unsigned code = BitmapFont::nextCode(up, j);
        Pick p{i, j - i, code, &g.skin->font(), &g.skin->textures()};
        int top = 0, bottom = BitmapFont::kCell - 1;  // the skin's font (Demo 2.1 Font / FontPP): rows 0-6
        if (code < 256)
            for (const HeadlineFont& hf : g.headFonts)
                if (hf.font && hf.tex && hf.has[code]) {
                    p.font = hf.font;
                    p.tex = hf.tex;
                    if (hf.inkBottom[code] > hf.inkTop[code]) top = hf.inkTop[code], bottom = hf.inkBottom[code];
                    else top = 0, bottom = BitmapFont::kCell;
                    break;
                }
        if (code != ' ') {
            const SpriteFrame* fr = p.font->glyph(code);
            const int oy = fr ? static_cast<int>(fr->oy) : 0;  // drawn at y - oy (BitmapFont::drawRun)
            inkTop = std::min(inkTop, top - oy);
            inkBottom = std::max(inkBottom, bottom - oy);
        }
        textPx += p.font->advance(code);
        picks.push_back(p);
        i = j;
    }
    if (inkBottom <= inkTop) inkTop = 0, inkBottom = BitmapFont::kCell;
    const float scale = g.canvas.scale;  // device pixels per u
    // Whole device pixels per font pixel, so the letters stay crisp; one step smaller until the line fits.
    int n = std::max(1, static_cast<int>(std::lround(height * scale / BitmapFont::kCell)));
    if (maxW > 0)
        while (n > 1 && static_cast<float>(textPx * n) > maxW * scale) --n;
    // Still too wide at 1 device pixel per font pixel (a long card name on a small screen, Beta 6.5 row 168): shrink below 1
    // so the line always stays inside maxW instead of running past its card.
    float ns = static_cast<float>(n);
    if (maxW > 0 && textPx > 0 && static_cast<float>(textPx) * ns > maxW * scale) ns = maxW * scale / static_cast<float>(textPx);
    float sx = 1, sy = 1;
    SDL_RenderGetScale(r, &sx, &sy);
    SDL_RenderSetScale(r, ns, ns);
    const int x0 = static_cast<int>(std::lround(cx * scale / ns - textPx / 2.0f));
    // The cell top in device pixels with the ink's middle on cy; whole font pixels for the draw, the rest (0..n-1 device
    // pixels) as a viewport shift in every pass, so the letters sit exactly centred at any scale.
    const float topDev = cy * scale - (inkTop + inkBottom) * ns / 2.0f;
    const int y0 = static_cast<int>(std::floor(topDev / ns));
    const int yFix = static_cast<int>(std::lround(topDev - static_cast<float>(y0) * ns));
    auto withA = [&](unsigned rgb, float a) {
        const unsigned al = static_cast<unsigned>(std::lround(255.0f * std::clamp(a * g.alpha, 0.0f, 1.0f)));
        return (std::max(1u, al) << 24) | (rgb & 0xFFFFFF);
    };
    static constexpr unsigned kRainbow[4] = {0xFFE62828, 0xFFF8C818, 0xFF3CB446, 0xFF288CE6};
    // One pass: the whole line, flat-coloured or in its letter colours, shifted by (dx, dy) DEVICE pixels (a viewport shift).
    auto pass = [&](int dx, int dy, bool letters, unsigned flat, float flatAlpha) {
        int ow = 0, oh = 0;
        if (SDL_Texture* t = SDL_GetRenderTarget(r)) SDL_QueryTexture(t, nullptr, nullptr, &ow, &oh);
        else SDL_GetRendererOutputSize(r, &ow, &oh);
        // The viewport is stored in device pixels when the scale is 1, so shift it there, then go back to n.
        SDL_RenderSetScale(r, 1.0f, 1.0f);
        const SDL_Rect dev{dx, dy + yFix, ow, oh};
        SDL_RenderSetViewport(r, &dev);
        SDL_RenderSetScale(r, ns, ns);
        int x = x0, k = 0;
        for (const Pick& p : picks) {
            const std::string_view ch = std::string_view(up).substr(p.at, p.len);
            unsigned col = flat ? withA(flat, flatAlpha) : 0;
            if (letters) {
                const unsigned rgb = colours == HeadlineColours::Gold ? 0xF8D838u : colours == HeadlineColours::Rainbow ? (kRainbow[k % 4] & 0xFFFFFF)
                                   : colours == HeadlineColours::Ink ? (look().text & 0xFFFFFFu) : 0xFFFFFFu;
                col = withA(rgb, 1.0f);
            }
            if (p.code != ' ') ++k;
            p.font->draw(r, *p.tex, ch, x, y0, col, Align::Left, false);
            x += p.font->advance(p.code);
        }
    };
    // 1) a soft shadow (displayText's: a little down, faint), 2) a thin dark outline, 8 neighbours at 1 device pixel (skipped when
    // Options > Text outline is off), 3) the plain letters in their colour. No 1-font-pixel black block.
    for (int sdx : {0, 1, 2}) pass(sdx, 2, false, 0x000000, 0.16f);
    if (BitmapFont::outlineEnabled())
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx)
                if (dx || dy) pass(dx, dy, false, colours == HeadlineColours::Ink ? 0xFFFFFF : 0x10121E, colours == HeadlineColours::Ink ? 0.85f : 0.92f);
    pass(0, 0, true, 0, 1.0f);
    SDL_RenderSetScale(r, 1.0f, 1.0f);
    SDL_RenderSetViewport(r, nullptr);
    SDL_RenderSetScale(r, sx, sy);
    return static_cast<float>(textPx) * ns / scale;
}

void displayText(SDL_Renderer* r, std::string_view s, float x, float y, float h, float size, Align a, Argb c) {
    if (pixelText(Weight::Display)) {  // the Mario / Mario Maker header font is drawn smooth on the small canvas too  // the pixel screens: the pixel font already reads as a header
        textMid(r, s, x, y, h, size, c, a, Weight::Bold);
        return;
    }
    const float o = std::max(1.0f / st().canvas.scale, size * 0.07f);  // outline width
    textMid(r, s, x + o * 0.6f, y + o * 1.6f, h, size, withAlpha(0xFF000000u, 0.45f), a, Weight::Display);  // soft shadow
    // A dark outline round light text (dark themes, over art); a light one round dark text (light themes).
    const float lum = (0.2126f * ((c >> 16) & 0xFF) + 0.7152f * ((c >> 8) & 0xFF) + 0.0722f * (c & 0xFF)) / 255.0f;
    const Argb ink = lum > 0.5f ? argb(0x10121E, 0xE6) : argb(0xFFFFFF, 0xB0);
    for (int dx = -1; dx <= 1; ++dx)
        for (int dy = -1; dy <= 1; ++dy)
            if (dx || dy) textMid(r, s, x + dx * o, y + dy * o, h, size, ink, a, Weight::Display);
    textMid(r, s, x, y, h, size, c, a, Weight::Display);
}

void card(SDL_Renderer* r, FRect rc, float lit, Argb area) {
    const Look& l = look();
    shadow(r, rc, rCard, lit > 0.5f ? 3 : 2);
    if (lit > 0.01f) soft(r, rc.inset(-1), rCard + 1, 5, withAlpha(area, 0.45f * lit));  // the focus glow, in the area colour
    roundGradient(r, rc, rCard, l.buttonTop, l.button);
    roundFrame(r, rc, rCard, 0.5f + 0.4f * lit, mix(withAlpha(l.rim, 0.9f), area, lit));
}

void cardNameStrip(SDL_Renderer* r, FRect card, FRect strip, float lit, Argb area, uint32_t id,
                   const std::function<void(float dy, float alpha)>& label, int holdTicks) {
    const bool still = anim::reduceMotion();
    // Anthony: the name strip "stays a moment first" on the focused card: it is held in place for `holdTicks` (the title row
    // passes 25 = 25 / 60 s; every other caller keeps 0, no hold) of focus, then slides down with the ease-out. Focus leaving before that clears the timer, so the strip never moves (no pop);
    // after it has started sliding, it eases back up from wherever it is. Reduce Motion has no hold (as before).
    static std::unordered_map<uint32_t, std::pair<double, double>> litSince;  // id -> {focus start, last drawn}
    const double nowS = anim::now();
    float target = 0.0f;
    if (lit > 0.9f) {
        auto it = litSince.find(id);
        if (it == litSince.end() || nowS - it->second.second > 0.25) it = litSince.insert_or_assign(id, std::make_pair(nowS, nowS)).first;
        it->second.second = nowS;
        target = still || nowS - it->second.first >= holdTicks / 60.0 ? 1.0f : 0.0f;
    } else {
        litSince.erase(id);
    }
    const float gone = anim::fade(id, target, 0.15f);  // 0 = in place, 1 = slid out
    const float e = anim::kDecel.at(gone);
    const float dy = still ? 0.0f : strip.h * 1.1f * e;
    const float alpha = still ? 1.0f - gone : 1.0f;
    if (alpha < 0.01f || (!still && e > 0.999f)) return;
    SDL_Rect old{};
    const bool had = SDL_RenderIsClipEnabled(r) == SDL_TRUE;
    if (had) SDL_RenderGetClipRect(r, &old);
    const SDL_Rect clip{static_cast<int>(std::floor(card.x)), static_cast<int>(std::floor(card.y)), static_cast<int>(std::ceil(card.w)),
                        static_cast<int>(std::ceil(card.h))};  // SDL scales the clip by the render scale
    SDL_RenderSetClipRect(r, &clip);
    {
        Opacity op(alpha * opacity());
        const FRect m = strip.moved(0, dy);
        fill(r, m, mix(area, argb(0x000000), 0.10f * (1 - lit)));
        fill(r, {m.x, m.b() - 1, m.w, 1}, mix(area, argb(0x000000), 0.35f));
        if (label) label(dy, alpha);
    }
    if (had) SDL_RenderSetClipRect(r, &old);
    else SDL_RenderSetClipRect(r, nullptr);
}

void captionBand(SDL_Renderer* r, FRect rc, float opacity) {
    const Look& l = look();
    const float rad = std::min(rc.h / 2, 6.0f);  // a tall (multi-line) pill keeps a sane corner
    roundFill(r, rc.moved(0, 0.6f), rad, withAlpha(l.shadow, 0.28f * opacity / 0.74f));
    roundFill(r, rc, rad, withAlpha(l.window, opacity));
    roundFrame(r, rc, rad, 0.4f, withAlpha(l.rim, opacity >= 0.9f ? 1.0f : 0.7f));
}

void pageDots(SDL_Renderer* r, float cx, float y, int count, int active, Argb area, const float* widths) {
    if (count <= 0) return;
    const float small = 3.0f, wide = 9.0f, gap = 2.6f, h = 3.0f;
    auto wOf = [&](int i) { return widths ? widths[i] : (i == active ? wide : small); };
    float total = (count - 1) * gap;
    for (int i = 0; i < count; ++i) total += wOf(i);
    float x = cx - total / 2;
    for (int i = 0; i < count; ++i) {
        const float w = wOf(i);
        const FRect d{x, y, w, h};
        roundFill(r, d.moved(0, 0.5f), h / 2, withAlpha(argb(0x000000), 0.35f));
        roundFill(r, d, h / 2, i == active ? area : withAlpha(look().textBright, 0.5f));
        x += w + gap;
    }
}

float textSpacedW(std::string_view s, float size, float trackingEm, Weight w) {
    s = lang::trv(s);
    if (pixelText() || text::hasMultibyte(s)) return textW(s, size, w);  // tracking is per byte: ASCII only
    float x = 0;
    for (size_t i = 0; i < s.size(); ++i) x += textW(s.substr(i, 1), size, w) + (i + 1 < s.size() ? trackingEm * size : 0);
    return x;
}

void textSpaced(SDL_Renderer* r, std::string_view s, float x, float y, float size, Argb c, float trackingEm, Weight w) {
    s = lang::trv(s);
    if (pixelText() || text::hasMultibyte(s)) { text(r, s, x, y, size, c, Align::Left, w); return; }  // CJK / Arabic: no tracking
    for (size_t i = 0; i < s.size(); ++i) {
        text(r, s.substr(i, 1), x, y, size, c, Align::Left, w);
        x += textW(s.substr(i, 1), size, w) + trackingEm * size;
    }
}

std::string fit(std::string_view s, float size, float maxW, Weight w) {
    s = lang::trv(s);
    if (textW(s, size, w) <= maxW) return std::string(s);
    std::string t(s);
    while (!t.empty() && textW(t + "...", size, w) > maxW) {  // whole UTF-8 characters (and button glyphs)
        while (!t.empty() && (static_cast<unsigned char>(t.back()) & 0xC0) == 0x80) t.pop_back();
        if (!t.empty()) t.pop_back();
    }
    return t + "...";
}

TitleFit fitTitle(std::string_view text, float maxW, float size, Weight w, int maxLines, float minScale) {
    TitleFit out;
    out.size = size;
    maxLines = std::max(1, maxLines);
    const std::string t(lang::trv(text));
    // 1. One line, shrinking from `size` to size * minScale in 5 % steps (smooth font only).
    const bool smooth = !pixelText();
    const float lo = smooth ? size * std::clamp(minScale, 0.3f, 1.0f) : size;
    for (float s = size; s >= lo - 0.001f; s -= std::max(0.05f * size, 0.01f)) {
        if (textW(t, s, w) <= maxW) { out.lines = {t}; out.size = s; return out; }
        if (!smooth) break;
    }
    // 2. Wrap at the smallest size.
    out.size = lo;
    std::vector<std::string> lines;
    std::string cur;
    auto flush = [&] { if (!cur.empty()) { lines.push_back(cur); cur.clear(); } };
    // Break units: words at spaces, and each CJK character on its own (engine/ui/TextShape.h).
    for (const text::Token& tok : text::tokens(t)) {
        std::string word = tok.text;
        while (!word.empty() && textW(word, lo, w) > maxW) {  // a unit wider than a line is cut between whole characters
            const size_t n = text::fittingPrefix(word, [&](std::string_view p) { return textW(p, lo, w) <= maxW; });
            flush();
            lines.push_back(word.substr(0, n));
            word.erase(0, n);
        }
        if (word.empty()) continue;
        const std::string next = cur.empty() ? word : cur + (tok.spaceBefore ? " " : "") + word;
        if (!cur.empty() && textW(next, lo, w) > maxW) { flush(); cur = word; }
        else cur = next;
    }
    flush();
    // 3. Too many lines: keep the first maxLines and end the last one in "..." (the rest of the text goes into that line to be cut).
    if (static_cast<int>(lines.size()) > maxLines) {
        std::string last = lines[static_cast<size_t>(maxLines) - 1];
        for (size_t i = static_cast<size_t>(maxLines); i < lines.size(); ++i) last += " " + lines[i];
        lines.resize(static_cast<size_t>(maxLines));
        lines.back() = fit(last, lo, maxW, w);
    }
    for (std::string& l : lines) if (textW(l, lo, w) > maxW) l = fit(l, lo, maxW, w);  // belt and braces: never wider than maxW
    out.lines = lines.empty() ? std::vector<std::string>{std::string()} : lines;
    return out;
}

TitleFit fitLabel(std::string_view text, float maxW, float size, Weight w, int maxLines, float minScale) {
    maxLines = std::max(1, maxLines);
    const std::string t(lang::trv(text));
    const bool smooth = !pixelText();
    const float lo = smooth ? size * std::clamp(minScale, 0.3f, 1.0f) : size;
    for (float s = size; s >= lo - 0.001f; s -= std::max(0.05f * size, 0.01f)) {
        // Whole words only, greedy, at most maxLines: the first size where every word fits wins.
        std::vector<std::string> lines;
        std::string cur;
        bool ok = true;
        for (const text::Token& tok : text::tokens(t)) {
            if (textW(tok.text, s, w) > maxW) { ok = false; break; }
            const std::string next = cur.empty() ? tok.text : cur + (tok.spaceBefore ? " " : "") + tok.text;
            if (!cur.empty() && textW(next, s, w) > maxW) { lines.push_back(cur); cur = tok.text; }
            else cur = next;
        }
        if (!cur.empty()) lines.push_back(cur);
        if (ok && static_cast<int>(lines.size()) <= maxLines) {
            TitleFit out;
            out.size = s;
            out.lines = lines.empty() ? std::vector<std::string>{std::string()} : lines;
            return out;
        }
        if (!smooth) break;
    }
    return fitTitle(text, maxW, size, w, maxLines, minScale);
}

void textLines(SDL_Renderer* r, const TitleFit& tf, float cx, float y, float h, Argb c, Weight w) {
    const float lh = lineH(tf.size);
    float ly = y + (h - lh * static_cast<float>(tf.lines.size())) / 2.0f;
    for (const std::string& l : tf.lines) {
        text(r, l, cx, ly, tf.size, c, Align::Center, w);
        ly += lh;
    }
}


// ================================================================ shapes

void fill(SDL_Renderer* r, FRect rc, Argb c) { fallbackRect(r, rc, c); }

void fillRectPx(SDL_Renderer* r, FRect rc) {
    if (rc.w <= 0 || rc.h <= 0) return;
    float sx = 1, sy = 1;
    SDL_RenderGetScale(r, &sx, &sy);
    // Whole-number scales (the game's menus, the 3DS) keep SDL's own path: half-unit borders there already land on pixels.
    if (sx <= 0 || sy <= 0 || (sx == std::floor(sx) && sy == std::floor(sy))) {
        const SDL_FRect f{rc.x, rc.y, rc.w, rc.h};
        SDL_RenderFillRectF(r, &f);
        return;
    }
    // Pixel span [p0, p1) of one axis: both edges rounded on their own; under a pixel: the pixel under its centre.
    auto span = [](float pos, float len, float s, float& p0, float& p1) {
        p0 = std::floor(pos * s + 0.5f);
        p1 = std::floor((pos + len) * s + 0.5f);
        if (p1 <= p0) {
            p0 = std::floor((pos + len * 0.5f) * s);
            p1 = p0 + 1;
        }
    };
    float x0, x1, y0, y1;
    span(rc.x, rc.w, sx, x0, x1);
    span(rc.y, rc.h, sy, y0, y1);
    // Back in units for SDL (which scales again), nudged 1/8 px in: the software renderer truncates x and w to exactly
    // p0 and p1 - p0, and the GPU renderers' pixel-centre rule covers the same pixels.
    const SDL_FRect f{(x0 + 0.125f) / sx, (y0 + 0.125f) / sy, (x1 - x0) / sx + 0.125f / sx, (y1 - y0) / sy + 0.125f / sy};
    SDL_RenderFillRectF(r, &f);
}

void roundFill(SDL_Renderer* r, FRect rc, float radius, Argb c) {
    if (ch(c, 24) == 0) return;
    if (!st().geomOk) { fallbackRect(r, rc, c); return; }
    const float h = hp();
    roundMesh(r, rc, radius, -h, h, solidAt, &c);
}

void roundGradient(SDL_Renderer* r, FRect rc, float radius, Argb top, Argb bottom) {
    if (!st().geomOk) { fallbackRect(r, rc, mix(top, bottom, 0.5f)); return; }
    const Grad g{top, bottom, rc.y, rc.h};
    const float h = hp();
    roundMesh(r, rc, radius, -h, h, gradAt, &g);
}

void roundFrame(SDL_Renderer* r, FRect rc, float radius, float thick, Argb c, float offset) {
    if (ch(c, 24) == 0) return;
    if (!st().geomOk) {
        SDL_SetRenderDrawColor(r, ch(c, 16), ch(c, 8), ch(c, 0), ch(c, 24));
        const FRect o = rc.inset(-offset);
        const SDL_FRect f{o.x, o.y, o.w, o.h};
        SDL_RenderDrawRectF(r, &f);
        return;
    }
    ringMesh(r, rc, radius, offset - thick, offset, c);
}

void circle(SDL_Renderer* r, float cx, float cy, float rad, Argb c) { roundFill(r, {cx - rad, cy - rad, 2 * rad, 2 * rad}, rad, c); }

void ring(SDL_Renderer* r, float cx, float cy, float rad, float thick, Argb c) {
    roundFrame(r, {cx - rad, cy - rad, 2 * rad, 2 * rad}, rad, thick, c);
}

float spinner(SDL_Renderer* r, float cx, float cy, float size, Argb c, std::string_view label, bool pixel) {
    if (st().geomOk) {
        // Modern spinner (Anthony: "like the YouTube one", round, not square dots): a faint track and a smooth arc that spins
        // while it grows and shrinks, in the ink `c` (callers pass the theme's text colour: dark on a light page, light on a
        // dark one; it was always white and vanished in light mode). Wall clock, so it keeps turning while another thread works.
        const double t = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
        constexpr double kPi = 3.14159265358979;
        const Argb white = c;  // the ink (named for the old look)
        const float thick = std::max(2.0f, size / 9.0f);
        const float R = size * 0.5f - thick * 0.5f - 0.5f;
        arc(r, cx, cy, R, 0.0f, 6.2831853f, thick, withAlpha(white, 0.16f));  // the track (one smooth mesh, no seams)
        double a0, a1;
        if (anim::reduceMotion()) {  // no spin: a steady three-quarter arc that breathes
            a0 = -kPi / 2;
            a1 = a0 + kPi * 1.5;
        } else {
            constexpr double kCycle = 1.33, kMin = 0.12 * kPi, kMax = 1.45 * kPi;
            const double cyc = t / kCycle, p = cyc - std::floor(cyc);
            auto ease = [](double x) { return x * x * (3.0 - 2.0 * x); };
            const double grow = kMax - kMin, carry = std::floor(cyc) * grow;  // each cycle leaves the arc further round
            const double base = t * 2.0 * kPi / 1.6 - kPi / 2 + carry;
            const double tail = p < 0.5 ? 0.0 : grow * ease((p - 0.5) * 2.0);
            const double head = p < 0.5 ? kMin + grow * ease(p * 2.0) : kMax;
            const double b = std::fmod(base, 2.0 * kPi);  // keep the angles small before they become floats (t is large)
            a0 = b + tail;
            a1 = b + head;
        }
        const float breathe = anim::reduceMotion() ? 0.7f + 0.3f * static_cast<float>(0.5 + 0.5 * std::sin(t * 2.0 * kPi / 1.4)) : 1.0f;
        arc(r, cx, cy, R, static_cast<float>(a0), static_cast<float>(a1), thick, withAlpha(white, breathe));
        // Round caps on both ends.
        circle(r, cx + std::cos(static_cast<float>(a0)) * R, cy + std::sin(static_cast<float>(a0)) * R, thick * 0.5f, withAlpha(white, breathe));
        circle(r, cx + std::cos(static_cast<float>(a1)) * R, cy + std::sin(static_cast<float>(a1)) * R, thick * 0.5f, withAlpha(white, breathe));
        float used = size;
        if (!label.empty()) {
            const float ts = std::clamp(size * 0.55f, 7.0f, 14.0f);
            const float lx = cx + size * 0.5f + std::max(3.0f, size * 0.3f);
            textMid(r, label, lx, cy - size * 0.5f, size, ts, white, Align::Left, Weight::Bold);
            used = (lx - (cx - size * 0.5f)) + textW(label, ts, Weight::Bold);
        }
        (void)pixel;
        return used;
    }
    // No geometry support (old 3DS / software path): the dot ring below.
    constexpr int kDots = 12;
    constexpr double kTurnSec = 0.9;
    const double t = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    const bool calm = anim::reduceMotion();
    const float R = size * 0.5f - std::max(1.0f, size / 12.0f);
    const float dot = std::max(1.0f, std::round(size / 8.0f));
    // The head: stepped (pixel) or smooth. Dots behind it fade out over most of a turn.
    const double phase = std::fmod(t / kTurnSec, 1.0);
    const double head = pixel ? std::floor(phase * kDots) : phase * kDots;
    const float pulse = 0.55f + 0.45f * static_cast<float>(0.5 + 0.5 * std::sin(t * 2.0 * 3.14159265358979 / 1.4));
    for (int i = 0; i < kDots; ++i) {
        const float ang = static_cast<float>(i) * 6.2831853f / kDots - 1.5707963f;  // 12 o'clock first, clockwise
        float a;
        if (calm) {
            a = pulse;
        } else {
            double behind = head - i;  // 0 at the head
            behind -= std::floor(behind / kDots) * kDots;
            a = std::clamp(1.0f - static_cast<float>(behind) / (kDots * 0.9f), 0.12f, 1.0f);
        }
        const float x = cx + std::cos(ang) * R, y = cy + std::sin(ang) * R;
        const Argb col = withAlpha(c, a);
        if (pixel) {
            fill(r, {std::round(x - dot / 2), std::round(y - dot / 2), dot, dot}, col);
        } else {
            circle(r, x, y, dot * 0.6f, col);
        }
    }
    float used = size;
    if (!label.empty()) {
        const float ts = std::clamp(size * 0.55f, 7.0f, 14.0f);
        const float lx = cx + size * 0.5f + std::max(3.0f, size * 0.3f);
        textMid(r, label, lx, cy - size * 0.5f, size, ts, c, Align::Left, Weight::Bold);
        used = (lx - (cx - size * 0.5f)) + textW(label, ts, Weight::Bold);
    }
    return used;
}

void arc(SDL_Renderer* r, float cx, float cy, float rad, float a0, float a1, float thick, Argb c) {
    if (!st().geomOk || ch(c, 24) == 0) return;
    const float h = hp();
    const float rr[4] = {rad - thick / 2 - h, rad - thick / 2 + h, rad + thick / 2 - h, rad + thick / 2 + h};
    const Argb cc[4] = {withAlpha(c, 0), c, c, withAlpha(c, 0)};
    const int n = std::clamp(static_cast<int>(std::fabs(a1 - a0) * rad * st().canvas.scale / 2), 6, 64);
    const int base = static_cast<int>(st().v.size());
    for (int k = 0; k < 4; ++k)
        for (int i = 0; i <= n; ++i) {
            const float a = a0 + (a1 - a0) * i / n;
            vert(cx + std::cos(a) * rr[k], cy + std::sin(a) * rr[k], cc[k]);
        }
    for (int k = 0; k < 3; ++k)
        for (int i = 0; i < n; ++i) {
            const int a = base + k * (n + 1), b = base + (k + 1) * (n + 1);
            tri(a + i, b + i, b + i + 1);
            tri(a + i, b + i + 1, a + i + 1);
        }
    flush(r);
}

void line(SDL_Renderer* r, float x0, float y0, float x1, float y1, float thick, Argb c) {
    if (ch(c, 24) == 0) return;
    const float dx = x1 - x0, dy = y1 - y0, len = std::sqrt(dx * dx + dy * dy);
    if (len < 1e-4f) return;
    if (!st().geomOk) {
        SDL_SetRenderDrawColor(r, ch(c, 16), ch(c, 8), ch(c, 0), ch(c, 24));
        SDL_RenderDrawLineF(r, x0, y0, x1, y1);
        return;
    }
    const float nx = -dy / len, ny = dx / len, h = hp();
    const float half = thick / 2;
    const float ds[4] = {-half - h, -half + h, half - h, half + h};
    const Argb cc[4] = {withAlpha(c, 0), c, c, withAlpha(c, 0)};
    const int base = static_cast<int>(st().v.size());
    for (int k = 0; k < 4; ++k) {
        vert(x0 + nx * ds[k], y0 + ny * ds[k], cc[k]);
        vert(x1 + nx * ds[k], y1 + ny * ds[k], cc[k]);
    }
    for (int k = 0; k < 3; ++k) {
        const int a = base + 2 * k, b = base + 2 * (k + 1);
        tri(a, b, b + 1);
        tri(a, b + 1, a + 1);
    }
    flush(r);
}

void triangle(SDL_Renderer* r, float x0, float y0, float x1, float y1, float x2, float y2, Argb c) {
    if (!st().geomOk || ch(c, 24) == 0) return;
    tri(vert(x0, y0, c), vert(x1, y1, c), vert(x2, y2, c));
    flush(r);
}

bool softShapes() { return st().geomOk; }

void soft(SDL_Renderer* r, FRect rc, float radius, float blur, Argb c) {
    if (ch(c, 24) == 0) return;
    if (!st().geomOk) { fallbackRect(r, rc, c); return; }
    roundMesh(r, rc, radius, -blur / 2, blur / 2, solidAt, &c);
}

void shadow(SDL_Renderer* r, FRect rc, float radius, int level, float strength) {
    if (level <= 0 || strength <= 0) return;
    const float u = 1.0f / 3;  // 720p px -> u
    if (st().canvas.pixel || anim::light()) {  // section 17.5: 1-rect shadows
        const float off = level == 1 ? 1.0f : level == 2 ? 2.0f : 3.0f;
        roundFill(r, rc.moved(0, off), radius, withAlpha(look().shadow, 90 / 255.0f * strength * look().shadowAlpha / 255.0f));
        return;
    }
    // CSS box-shadow 0 y blur black a: a blurred copy offset by y; e3 also has a tight 0 2 6 30% contact shadow.
    struct S {
        float y, blur, a;
    };
    const S e1{2, 6, .30f}, e2{4, 12, .45f}, e3{8, 24, .50f};
    const S& s = level == 1 ? e1 : level == 2 ? e2 : e3;
    const float sa = strength * look().shadowAlpha / 255.0f;
    soft(r, rc.moved(0, s.y * u), radius + s.blur * u / 4, s.blur * u, withAlpha(look().shadow, s.a * sa * 0.75f));
    if (level == 3) soft(r, rc.moved(0, 2 * u), radius, 6 * u, withAlpha(look().shadow, .30f * sa * 0.75f));
}

void glow(SDL_Renderer* r, FRect rc, float radius, Argb c, float strength) {
    if (anim::light() || st().canvas.pixel || strength <= 0) return;
    soft(r, rc, radius + 2, 6, withAlpha(c, 0.45f * strength));
}

const char* soundName(UiSfx sfx) {
    // The game has two menu sounds (MenuTok move, MenuTak confirm, confirmed from UIContainer); the rest borrow
    // fitting game sounds (ours): toggles DesignToggleProperty, deny NotCorrect, like Coin, fanfare 1UP, count Score.
    switch (sfx) {
    case UiSfx::Move: case UiSfx::Tab: case UiSfx::Back: case UiSfx::Tick: case UiSfx::Flip: case UiSfx::Delete: return "MenuTok";
    case UiSfx::Ok: case UiSfx::Pop: case UiSfx::Dock: case UiSfx::Place: case UiSfx::Note: return "MenuTak";
    case UiSfx::On: case UiSfx::Off: return "DesignToggleProperty";
    case UiSfx::Deny: return "NotCorrect";
    case UiSfx::Like: return "Coin";
    case UiSfx::Fanfare: return "1UP";
    case UiSfx::Count: return "Score";
    default: return "";
    }
}

// ================================================================ surfaces

void scrim(SDL_Renderer* r, float alpha) {
    const Canvas& c = st().canvas;
    fill(r, {0, 0, c.w, c.h}, withAlpha(argb(look().scrim & 0xFFFFFF), std::clamp(alpha, 0.0f, 1.0f)));  // the scrim token's colour
}

// Classic menu look: the original boxes. Windows and panels are UIList's rounded box (BoxType 1) in black D0 / B0;
// header strips are the navy 9-slice with its white rim, the plate the original put titles on.
static bool classicBox(SDL_Renderer* r, FRect rc, Argb tint) {
    return st().classic && artPanel(r, rc, static_cast<int>(PanelStyle::Rounded), tint);
}

void panel(SDL_Renderer* r, FRect rc) {
    const Look& l = look();
    if (classicBox(r, rc, 0xB0000000u)) return;
    shadow(r, rc, rCard, 1);
    roundFill(r, rc, rCard, l.panel);
    roundFrame(r, rc, rCard, 1.0f / st().canvas.scale * 1.0f, l.rim);
}

void window(SDL_Renderer* r, FRect rc, float open) {
    const Look& l = look();
    if (st().classic) {
        Opacity op(std::clamp(open, 0.0f, 1.0f));
        if (classicBox(r, rc, 0xD0000000u)) return;
    }
    const float R = windowR();
    shadow(r, rc, R, 3, open);
    roundFill(r, rc, R, l.window);
    roundFrame(r, rc, R, 1.0f / st().canvas.scale, l.rim);  // the 1 px glass rim (inset 0 0 0 1px)
}

void headerStrip(SDL_Renderer* r, FRect rc) {
    const Look& l = look();
    if (st().classic && artPanel(r, rc, static_cast<int>(PanelStyle::Navy))) return;
    fill(r, rc, l.panelAlt);
    fill(r, {rc.x, rc.b() - 1.0f / st().canvas.scale, rc.w, 1.0f / st().canvas.scale}, l.border);
}

// A menu header (b55): the area colour, solid, with slow diagonal stripes one shade darker drifting across it (still under
// Reduce motion or with Menu animations off). No gradient, no light middle.
// Clips a convex polygon to the half-plane  sign * (x - y) >= edge  (the stripes' diagonal edges).
static void clipDiag(std::vector<SDL_FPoint>& poly, float edge, float sign) {
    std::vector<SDL_FPoint> out;
    const size_t n = poly.size();
    for (size_t i = 0; i < n; ++i) {
        const SDL_FPoint a = poly[i], b = poly[(i + 1) % n];
        const float da = sign * (a.x - a.y) - edge, db = sign * (b.x - b.y) - edge;
        if (da >= 0) out.push_back(a);
        if ((da >= 0) != (db >= 0)) {
            const float t = da / (da - db);
            out.push_back({a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t});
        }
    }
    poly.swap(out);
}

static void fanPoly(SDL_Renderer* r, const std::vector<SDL_FPoint>& poly, Argb c) {
    if (poly.size() < 3) return;
    const int first = vert(poly[0].x, poly[0].y, c);
    for (size_t i = 1; i < poly.size(); ++i) vert(poly[i].x, poly[i].y, c);
    for (size_t i = 1; i + 1 < poly.size(); ++i) tri(first, first + static_cast<int>(i), first + static_cast<int>(i) + 1);
    flush(r);
}

// Everything is exact geometry inside the header shape (top corners rounded by topRadius, bottom square): the base and
// every stripe are clipped polygons, so nothing is drawn outside it (no pixel-snapped fill, nothing below its bottom edge).
void stripedHeader(SDL_Renderer* r, FRect rc, Argb base, float topRadius, float bottomRadius) {
    if (rc.w <= 0 || rc.h <= 0) return;
    if (st().classic && artPanel(r, rc, static_cast<int>(PanelStyle::Navy))) return;  // Classic: the navy title plate, no stripes
    const float R = std::clamp(topRadius, 0.0f, std::min(rc.w, rc.h) / 2);
    std::vector<SDL_FPoint> shape;
    const int segs = R > 0 ? cornerSegs(R) : 0;
    for (int i = 0; i <= segs && R > 0; ++i) {  // top-left arc: 180 -> 270 degrees
        const float a = kPi + (kPi / 2) * static_cast<float>(i) / segs;
        shape.push_back({rc.x + R + R * std::cos(a), rc.y + R + R * std::sin(a)});
    }
    for (int i = 0; i <= segs && R > 0; ++i) {  // top-right arc: 270 -> 360
        const float a = 1.5f * kPi + (kPi / 2) * static_cast<float>(i) / segs;
        shape.push_back({rc.r() - R + R * std::cos(a), rc.y + R + R * std::sin(a)});
    }
    if (R <= 0) { shape.push_back({rc.x, rc.y}); shape.push_back({rc.r(), rc.y}); }
    // One device pixel short of the bottom edge: the pixel-snapped lip / body fills beside it end on a whole pixel, and
    // exact geometry could spill a row past it (the dashes under the Welcome header); callers draw a lip over the edge.
    const float RB = std::clamp(bottomRadius, 0.0f, std::min(rc.w, rc.h) / 2);
    if (RB > 0) {  // a free-standing pill / card: all four corners rounded, the bottom edge is the real edge
        const int bsegs = cornerSegs(RB);
        for (int i = 0; i <= bsegs; ++i) {  // bottom-right arc: 0 -> 90 degrees
            const float a = (kPi / 2) * static_cast<float>(i) / bsegs;
            shape.push_back({rc.r() - RB + RB * std::cos(a), rc.b() - RB + RB * std::sin(a)});
        }
        for (int i = 0; i <= bsegs; ++i) {  // bottom-left arc: 90 -> 180 degrees
            const float a = kPi / 2 + (kPi / 2) * static_cast<float>(i) / bsegs;
            shape.push_back({rc.x + RB + RB * std::cos(a), rc.b() - RB + RB * std::sin(a)});
        }
    } else {
        const float bottom = rc.b() - 1.0f / std::max(0.01f, st().canvas.scale);
        shape.push_back({rc.r(), bottom});
        shape.push_back({rc.x, bottom});
    }
    fanPoly(r, shape, base);
    const Argb dark = mix(base, argb(0x000000), 0.16f);
    const float period = 16.0f, band = 7.0f;
    const float drift = anim::reduceMotion() || !anim::menuAnimations() ? 0.0f : std::fmod(anim::now() * 3.5f, period);
    const float c0 = rc.x - rc.b() - period, c1 = rc.r() - rc.y + period;  // stripes lie along x - y = c
    for (float c = c0 + drift; c < c1; c += period) {
        std::vector<SDL_FPoint> poly = shape;
        clipDiag(poly, c, 1.0f);          // x - y >= c
        clipDiag(poly, -(c + band), -1.0f);  // x - y <= c + band
        fanPoly(r, poly, dark);
    }
}

void divider(SDL_Renderer* r, float x, float y, float w, bool vertical, float len) {
    const float px = 1.0f / st().canvas.scale;
    if (vertical) fill(r, {x, y, px, len}, look().border);
    else fill(r, {x, y, w, px}, look().border);
}

// ================================================================ glyphs

namespace {
// The pre-Phosphor vector drawings: only used when the Phosphor font files are missing.
void vectorIcon(SDL_Renderer* r, Icon g, float cx, float cy, float s, Argb c) {
    const float t = std::max(s * 0.12f, 1.0f / st().canvas.scale);  // stroke
    const float h = s / 2;
    switch (g) {
    case Icon::None: default: break;
    case Icon::Gear: {
        ring(r, cx, cy, s * 0.30f, t * 1.15f, c);
        for (int i = 0; i < 8; ++i) {
            const float a = i * kPi / 4;
            line(r, cx + std::cos(a) * s * 0.30f, cy + std::sin(a) * s * 0.30f, cx + std::cos(a) * s * 0.46f,
                 cy + std::sin(a) * s * 0.46f, t * 1.4f, c);
        }
        circle(r, cx, cy, s * 0.09f, c);
        break;
    }
    case Icon::Play: triangle(r, cx - s * 0.22f, cy - s * 0.32f, cx + s * 0.34f, cy, cx - s * 0.22f, cy + s * 0.32f, c); break;
    case Icon::View:
        roundFrame(r, {cx - h * 0.85f, cy - h * 0.7f, s * 0.85f, s * 0.58f}, s * 0.08f, t, c);
        line(r, cx - s * 0.18f, cy + h * 0.72f, cx + s * 0.18f, cy + h * 0.72f, t, c);
        line(r, cx, cy + s * 0.22f, cx, cy + h * 0.72f, t, c);
        break;
    case Icon::Sound:
        roundFill(r, {cx - s * 0.42f, cy - s * 0.12f, s * 0.16f, s * 0.24f}, s * 0.03f, c);
        triangle(r, cx - s * 0.30f, cy - s * 0.12f, cx - s * 0.06f, cy - s * 0.36f, cx - s * 0.06f, cy + s * 0.36f, c);
        triangle(r, cx - s * 0.30f, cy - s * 0.12f, cx - s * 0.06f, cy + s * 0.36f, cx - s * 0.30f, cy + s * 0.12f, c);
        arc(r, cx - s * 0.04f, cy, s * 0.18f, -kPi / 3.2f, kPi / 3.2f, t, c);
        arc(r, cx - s * 0.04f, cy, s * 0.34f, -kPi / 3.2f, kPi / 3.2f, t, c);
        break;
    case Icon::Char:
        ring(r, cx, cy - s * 0.18f, s * 0.17f, t, c);
        arc(r, cx, cy + s * 0.42f, s * 0.30f, kPi, 2 * kPi, t, c);
        break;
    case Icon::Cloud:
        circle(r, cx - s * 0.16f, cy + s * 0.04f, s * 0.18f, c);
        circle(r, cx + s * 0.06f, cy - s * 0.06f, s * 0.22f, c);
        circle(r, cx + s * 0.25f, cy + s * 0.08f, s * 0.15f, c);
        roundFill(r, {cx - s * 0.34f, cy + s * 0.04f, s * 0.74f, s * 0.19f}, s * 0.09f, c);
        break;
    case Icon::Eye:
        arc(r, cx, cy + s * 0.42f, s * 0.58f, kPi * 1.25f, kPi * 1.75f, t, c);
        arc(r, cx, cy - s * 0.42f, s * 0.58f, kPi * 0.25f, kPi * 0.75f, t, c);
        circle(r, cx, cy, s * 0.12f, c);
        break;
    case Icon::Search:
        ring(r, cx - s * 0.08f, cy - s * 0.08f, s * 0.26f, t, c);
        line(r, cx + s * 0.12f, cy + s * 0.12f, cx + s * 0.36f, cy + s * 0.36f, t * 1.2f, c);
        break;
    case Icon::Reset:
    case Icon::Undo: {
        // A counter-clockwise arrow on a 24-unit grid (the shape of the open Lucide "rotate-ccw" icon, redrawn here):
        // a 3/4+ circle from the top-left round to the left, and a square-cornered head at the top-left.
        const float k = s / 24, w = std::max(2.0f * k, 1.0f / st().canvas.scale);
        arc(r, cx, cy, 9 * k, -kPi * 0.75f, kPi, w, c);                              // left, round the bottom, to the top-left
        line(r, cx - 6.36f * k, cy - 6.36f * k, cx - 9 * k, cy - 4 * k, w, c);         // into the head
        line(r, cx - 9 * k, cy - 9 * k, cx - 9 * k, cy - 4 * k, w, c);                 // head: down...
        line(r, cx - 9 * k, cy - 4 * k, cx - 4 * k, cy - 4 * k, w, c);                 // ...and across
        for (const SDL_FPoint p : {SDL_FPoint{-9, -9}, SDL_FPoint{-9, -4}, SDL_FPoint{-4, -4}})
            circle(r, cx + p.x * k, cy + p.y * k, w / 2, c);                           // round caps and joins
        break;
    }
    case Icon::Right:
        line(r, cx - s * 0.10f, cy - s * 0.24f, cx + s * 0.14f, cy, t, c);
        line(r, cx + s * 0.14f, cy, cx - s * 0.10f, cy + s * 0.24f, t, c);
        break;
    case Icon::Check:
        line(r, cx - s * 0.28f, cy, cx - s * 0.06f, cy + s * 0.22f, t * 1.3f, c);
        line(r, cx - s * 0.06f, cy + s * 0.22f, cx + s * 0.30f, cy - s * 0.20f, t * 1.3f, c);
        break;
    case Icon::Close:
        line(r, cx - s * 0.24f, cy - s * 0.24f, cx + s * 0.24f, cy + s * 0.24f, t * 1.2f, c);
        line(r, cx + s * 0.24f, cy - s * 0.24f, cx - s * 0.24f, cy + s * 0.24f, t * 1.2f, c);
        break;
    case Icon::Lock:
        roundFill(r, {cx - s * 0.28f, cy - s * 0.04f, s * 0.56f, s * 0.40f}, s * 0.06f, c);
        arc(r, cx, cy - s * 0.06f, s * 0.18f, kPi, 2 * kPi, t, c);
        line(r, cx - s * 0.18f, cy - s * 0.08f, cx - s * 0.18f, cy, t, c);
        line(r, cx + s * 0.18f, cy - s * 0.08f, cx + s * 0.18f, cy, t, c);
        break;
    case Icon::Pad:
        roundFrame(r, {cx - s * 0.42f, cy - s * 0.22f, s * 0.84f, s * 0.46f}, s * 0.2f, t, c);
        line(r, cx - s * 0.28f, cy, cx - s * 0.12f, cy, t, c);
        line(r, cx - s * 0.20f, cy - s * 0.08f, cx - s * 0.20f, cy + s * 0.08f, t, c);
        circle(r, cx + s * 0.20f, cy - s * 0.03f, s * 0.05f, c);
        circle(r, cx + s * 0.28f, cy + s * 0.06f, s * 0.05f, c);
        break;
    case Icon::Star: {
        SDL_FPoint p[10];
        for (int i = 0; i < 10; ++i) {
            const float a = -kPi / 2 + i * kPi / 5, rr = (i % 2 ? 0.2f : 0.46f) * s;
            p[i] = {cx + std::cos(a) * rr, cy + std::sin(a) * rr};
        }
        for (int i = 0; i < 10; ++i) triangle(r, cx, cy, p[i].x, p[i].y, p[(i + 1) % 10].x, p[(i + 1) % 10].y, c);
        break;
    }
    case Icon::Gallery:
        roundFrame(r, {cx - s * 0.40f, cy - s * 0.32f, s * 0.80f, s * 0.64f}, s * 0.08f, t, c);
        circle(r, cx - s * 0.16f, cy - s * 0.10f, s * 0.08f, c);
        triangle(r, cx - s * 0.30f, cy + s * 0.24f, cx + s * 0.04f, cy - s * 0.06f, cx + s * 0.32f, cy + s * 0.24f, c);
        break;
    case Icon::Music:
        circle(r, cx - s * 0.16f, cy + s * 0.22f, s * 0.13f, c);
        circle(r, cx + s * 0.20f, cy + s * 0.16f, s * 0.13f, c);
        line(r, cx - s * 0.05f, cy + s * 0.20f, cx - s * 0.05f, cy - s * 0.28f, t, c);
        line(r, cx + s * 0.31f, cy + s * 0.14f, cx + s * 0.31f, cy - s * 0.34f, t, c);
        line(r, cx - s * 0.05f, cy - s * 0.28f, cx + s * 0.31f, cy - s * 0.34f, t * 1.3f, c);
        break;
    case Icon::Mail:
        roundFrame(r, {cx - s * 0.40f, cy - s * 0.28f, s * 0.80f, s * 0.56f}, s * 0.08f, t, c);
        line(r, cx - s * 0.36f, cy - s * 0.22f, cx, cy + s * 0.06f, t, c);
        line(r, cx + s * 0.36f, cy - s * 0.22f, cx, cy + s * 0.06f, t, c);
        break;
    case Icon::Messages:
        roundFrame(r, {cx - s * 0.38f, cy - s * 0.30f, s * 0.76f, s * 0.50f}, s * 0.12f, t, c);
        triangle(r, cx - s * 0.16f, cy + s * 0.18f, cx - s * 0.26f, cy + s * 0.36f, cx + s * 0.02f, cy + s * 0.18f, c);
        break;
    case Icon::Shop:
        roundFrame(r, {cx - s * 0.34f, cy - s * 0.12f, s * 0.68f, s * 0.48f}, s * 0.08f, t, c);
        arc(r, cx, cy - s * 0.12f, s * 0.18f, kPi, 2 * kPi, t, c);
        break;
    case Icon::Help:
        ring(r, cx, cy, s * 0.38f, t, c);
        arc(r, cx, cy - s * 0.08f, s * 0.12f, kPi * 1.1f, kPi * 2.25f, t, c);
        circle(r, cx, cy + s * 0.18f, s * 0.05f, c);
        break;
    case Icon::Friends:
        ring(r, cx - s * 0.14f, cy - s * 0.16f, s * 0.14f, t, c);
        arc(r, cx - s * 0.14f, cy + s * 0.34f, s * 0.24f, kPi, 2 * kPi, t, c);
        ring(r, cx + s * 0.20f, cy - s * 0.12f, s * 0.11f, t, c);
        arc(r, cx + s * 0.20f, cy + s * 0.34f, s * 0.18f, kPi, 2 * kPi, t, c);
        break;
    case Icon::Exit:
        arc(r, cx, cy + s * 0.04f, s * 0.32f, -kPi * 0.28f, kPi * 1.28f, t * 1.1f, c);
        line(r, cx, cy - s * 0.38f, cx, cy, t * 1.2f, c);
        break;
    }
}

}  // namespace

uint32_t iconCodepoint(Icon i) {
    switch (i) {  // Phosphor names in comments; the AntonCut choice where anton-ui has the same action
    case Icon::Gear: return 0xE272;     // GEAR_SIX
    case Icon::Play: return 0xE3D0;     // PLAY
    case Icon::Pause: return 0xE39E;    // PAUSE
    case Icon::View: return 0xE32E;     // MONITOR
    case Icon::Sound: return 0xE44A;    // SPEAKER_HIGH (AntonCut Sound)
    case Icon::Char: return 0xE4C2;     // USER
    case Icon::Cloud: return 0xE1AA;    // CLOUD
    case Icon::Eye: return 0xE220;      // EYE
    case Icon::Search: return 0xE30C;   // MAGNIFYING_GLASS (AntonCut Search)
    case Icon::Reset: return 0xE038;    // ARROW_COUNTER_CLOCKWISE
    case Icon::Undo: return 0xE08A;     // ARROW_U_UP_LEFT (AntonCut Undo)
    case Icon::Redo: return 0xE08C;     // ARROW_U_UP_RIGHT (AntonCut Redo)
    case Icon::Left: return 0xE138;     // CARET_LEFT (AntonCut Left)
    case Icon::Right: return 0xE13A;    // CARET_RIGHT (AntonCut Right)
    case Icon::Check: return 0xE606;    // SEAL_CHECK (AntonCut Check)
    case Icon::Close: return 0xE4F6;    // X (AntonCut Close)
    case Icon::Lock: return 0xE2FA;     // LOCK
    case Icon::Pad: return 0xE26E;      // GAME_CONTROLLER
    case Icon::Star: return 0xE46A;     // STAR
    case Icon::Trash: return 0xE4A6;    // TRASH (AntonCut Trash)
    case Icon::Plus: return 0xE3D4;     // PLUS
    case Icon::Minus: return 0xE32A;    // MINUS
    case Icon::Home: return 0xE2C2;     // HOUSE (AntonCut Home)
    case Icon::Picture: return 0xE2CA;  // IMAGE (AntonCut Picture)
    case Icon::Info: return 0xE2CE;     // INFO
    case Icon::Warning: return 0xE4E0;  // WARNING
    case Icon::Gallery: return 0xE836;  // IMAGES
    case Icon::Music: return 0xE340;    // MUSIC_NOTES
    case Icon::Mail: return 0xE218;     // ENVELOPE_SIMPLE
    case Icon::Messages: return 0xE16C; // CHAT_CIRCLE_DOTS
    case Icon::Shop: return 0xE470;     // STOREFRONT
    case Icon::Help: return 0xE3E8;     // QUESTION
    case Icon::Friends: return 0xE4D6;  // USERS
    case Icon::Exit: return 0xE3DA;     // POWER
    case Icon::Trophy: return 0xE67E;   // TROPHY
    case Icon::Flag: return 0xE244;     // FLAG
    case Icon::Door: return 0xE61C;     // DOOR
    case Icon::Stomp: return 0xECCA;    // BOOT
    case Icon::Skull: return 0xE916;    // SKULL
    case Icon::Fire: return 0xE242;     // FIRE
    case Icon::Coin: return 0xE60E;     // COIN
    case Icon::Goal: return 0xEA38;     // FLAG_CHECKERED
    case Icon::Egg: return 0xE812;      // EGG
    case Icon::Heart: return 0xE2A8;    // HEART
    case Icon::Comment: return 0xE17A;  // CHAT_TEXT
    case Icon::Build: return 0xE80E;    // HAMMER
    case Icon::Pencil: return 0xE3B4;   // PENCIL-SIMPLE (the avatar painter's "Paint")
    case Icon::Hand: return 0xE298;          // HAND
    case Icon::Cursor: return 0xE1DC;        // CURSOR
    case Icon::Bucket: return 0xE392;        // PAINT_BUCKET
    case Icon::Eyedropper: return 0xE568;    // EYEDROPPER
    case Icon::Save: return 0xE248;          // FLOPPY_DISK
    case Icon::SaveAs: return 0xEAF4;        // FLOPPY_DISK_BACK
    case Icon::Folder: return 0xE256;        // FOLDER_OPEN
    case Icon::FileNew: return 0xE236;       // FILE_PLUS
    case Icon::Grid: return 0xE296;          // GRID_FOUR
    case Icon::ZoomIn: return 0xE310;        // MAGNIFYING_GLASS_PLUS
    case Icon::ZoomOut: return 0xE30E;       // MAGNIFYING_GLASS_MINUS
    case Icon::Keyboard: return 0xE2D8;      // KEYBOARD
    case Icon::List: return 0xE2F2;          // LIST_BULLETS
    case Icon::Import: return 0xE20C;        // DOWNLOAD_SIMPLE
    case Icon::Export: return 0xE4C0;        // UPLOAD_SIMPLE
    case Icon::Eraser: return 0xE21E;        // ERASER
    case Icon::Palette: return 0xE6C8;       // PALETTE
    case Icon::Squares: return 0xE464;       // SQUARES_FOUR
    case Icon::PathLine: return 0xE39C;      // PATH
    case Icon::Bounds: return 0xE6CE;        // BOUNDING_BOX
    case Icon::Runner: return 0xE730;        // PERSON_SIMPLE_RUN
    case Icon::EyeOff: return 0xE224;        // EYE_SLASH
    case Icon::Crosshair: return 0xE1D6;     // CROSSHAIR
    case Icon::ArrowsH: return 0xEB06;       // ARROWS_HORIZONTAL
    case Icon::ArrowsV: return 0xEB04;       // ARROWS_VERTICAL
    case Icon::TextSize: return 0xE6EE;
    case Icon::Funnel: return 0xE266;        // FUNNEL
    case Icon::More: return 0xE1FE;          // DOTS_THREE
    case Icon::SkipForward: return 0xE5A6;   // SKIP_FORWARD
    case Icon::Back: return 0xE058;          // ARROW_LEFT
    case Icon::Shuffle: return 0xE422;       // SHUFFLE
    case Icon::ThumbsUp: return 0xE48E;      // THUMBS_UP      // TEXT_AA
    default: return 0;
    }
}

void addIconDir(const std::string& dir) {
    Fonts& f = st().fonts;
    if (std::find(f.iconDirs.begin(), f.iconDirs.end(), dir) == f.iconDirs.end()) f.iconDirs.push_back(dir);
    if (!f.iconOutline) f.iconsTried = false;  // try again with the new folder
}

namespace {
std::vector<std::string> fontDirs() {
    std::vector<std::string> dirs = st().fonts.iconDirs;
    const std::string base = vfs::baseDir();
    for (const char* d : {"Ours/", "../data/ours/", "data/ours/", ""}) dirs.push_back(base + d);
    dirs.push_back("data/ours/");
    // Then the game's data folders (setFontSearchDirs: the command line's, Ours included). Without them an exe run outside
    // its install folder (proof shots, tools) found no Phosphor font: every icon with no vector stand-in drew nothing
    // (the editor ribbon's New / Open / Save..., the Ask badge, the shared Back).
    dirs.insert(dirs.end(), st().fonts.fontSearchDirs.begin(), st().fonts.fontSearchDirs.end());
    return dirs;
}
}  // namespace

std::string fontFile(const std::string& file) {
    for (std::string d : fontDirs()) {
        if (!d.empty() && d.back() != '/' && d.back() != '\\') d += '/';
        const std::string p = d + "Resources/Font/" + file;
        if (vfs::isFile(p)) return p;
    }
    return {};
}

void setTextLanguage(const std::string& code) {
    // The pixel font's Unicode fallback (every platform; on 3DS / Wii the only one, see setFallbacks below).
    std::string uni = fontFile("unifont-17.0.05.otf");
    if (uni.empty()) uni = fontFile("unifont.otf");
    BitmapFont::setUnicodeFont(uni);
#if defined(__3DS__) || defined(__wii__)
    // 3DS / Wii: no Noto (39 MB of CJK outlines will not fit their RAM); smooth text falls back to Unifont too.
    TrueTypeFont::setFallbacks(0, uni.empty() ? std::vector<std::string>{} : std::vector<std::string>{uni});
    TrueTypeFont::setFallbacks(1, uni.empty() ? std::vector<std::string>{} : std::vector<std::string>{uni});
    (void)code;
#else
    const char* face = code == "ko" ? "#1" : code == "zh-Hans" ? "#2" : code == "zh-Hant" ? "#3" : "#0";
    for (int bold = 0; bold < 2; ++bold) {
        std::vector<std::string> files;
        // Resources/Font/Noto/ (its own folder so the 3DS / Wii paks can leave it out; tools/make_release.ps1).
        const std::string cjk = fontFile(bold ? "Noto/NotoSansCJK-Bold.ttc" : "Noto/NotoSansCJK-Regular.ttc");
        const std::string ar = fontFile(bold ? "Noto/NotoSansArabic-Bold.ttf" : "Noto/NotoSansArabic-Regular.ttf");
        if (!cjk.empty()) files.push_back(cjk + face);
        else if (const std::string reg = fontFile("Noto/NotoSansCJK-Regular.ttc"); !reg.empty()) files.push_back(reg + face);
        if (!ar.empty()) files.push_back(ar);
        else if (const std::string reg = fontFile("Noto/NotoSansArabic-Regular.ttf"); !reg.empty()) files.push_back(reg);
        if (const std::string uni = fontFile("unifont-17.0.05.otf"); !uni.empty()) files.push_back(uni);  // last resort
        TrueTypeFont::setFallbacks(bold, files);
    }
#endif
}

namespace {
void loadIcons() {
    Fonts& f = st().fonts;
    if (f.iconsTried) return;
    f.iconsTried = true;
    const std::vector<std::string> dirs = fontDirs();
    auto tryLoad = [&](const char* file) -> std::unique_ptr<IconFont> {
        for (std::string d : dirs) {
            if (!d.empty() && d.back() != '/' && d.back() != '\\') d += '/';
            std::vector<uint8_t> bytes;
            if (vfs::read(d + "Resources/Font/" + file, bytes))
                if (auto font = IconFont::load(std::move(bytes))) return font;
        }
        return nullptr;
    };
    f.iconOutline = tryLoad("Phosphor.ttf");
    f.iconFill = tryLoad("Phosphor-Fill.ttf");
    f.iconBold = tryLoad("Phosphor-Bold.ttf");
}
}  // namespace

bool iconFontLoaded() {
    loadIcons();
    return st().fonts.iconOutline != nullptr;
}

bool iconAt(SDL_Renderer* r, Icon i, float cx, float cy, float size, Argb c, float pxPerUnit, bool on) {
    if (i == Icon::None || ch(c, 24) == 0) return true;
    loadIcons();
    Fonts& f = st().fonts;
    const float scale = std::max(0.25f, pxPerUnit);
    const int px = std::max(1, static_cast<int>(std::lround(size * scale)));
    IconFont* font = on && f.iconFill ? f.iconFill.get() : px < 14 && f.iconBold ? f.iconBold.get() : f.iconOutline.get();
    const uint32_t cp = iconCodepoint(i);
    if (!font || !cp || !font->has(cp)) return false;
    font->draw(r, cp, cx, cy, px, scale, c, false);
    return true;
}

void icon(SDL_Renderer* r, Icon i, float cx, float cy, float size, Argb c, bool on) {
    c = withAlpha(c, st().alpha);
    if (i == Icon::None || ch(c, 24) == 0) return;
    loadIcons();
    Fonts& f = st().fonts;
    const float scale = st().canvas.scale;
    // Small canvases: icons never under 7 px (a 4 px magnifier or reset arrow was a dot at 320x240, Beta 6.5 row 176).
    const int px = std::max(st().canvas.pixel ? 7 : 1, static_cast<int>(std::lround(size * scale)));
    // Fill when on; at rest the outline, or the bold outline below 14 px so thin strokes don't break up.
    IconFont* font = on && f.iconFill ? f.iconFill.get() : px < 14 && f.iconBold ? f.iconBold.get() : f.iconOutline.get();
    const uint32_t cp = iconCodepoint(i);
    if (!font || !cp || !font->has(cp)) { vectorIcon(r, i, cx, cy, size, c); return; }
    font->draw(r, cp, cx, cy, px, scale, c, st().canvas.pixel);
}

// ================================================================ shapes (the skin's other half)

namespace {
Shapes& shapesRef() {
    static Shapes s;
    return s;
}
}  // namespace
const Shapes& shapes() { return shapesRef(); }
void setShapes(const Shapes& s) { shapesRef() = s; }
float pressR(const FRect& rc) { return shapes().pills ? std::min(rc.w, rc.h) / 2 : rSmall; }
float windowR() { return shapes().squareWindows ? 0.0f : rWindow; }

// ================================================================ components

void focusRing(SDL_Renderer* r, FRect rc, float radius, float alpha) {
    if (alpha <= 0) return;
    const Look& l = look();
    // ONE highlight (Anthony, 2026-12-09: "3 means of highlighting ... we don't need that black outline ... or make the blue thing
    // do that instead"): no dark / white outline any more. The focus marker is the accent (area / blue) colour itself, a light
    // tint over the focused item, and the gliding FocusRim moves that tint to the new item. Buttons, icon buttons, Back and tabs
    // show focus with their own hover look and do not call this.
    roundFill(r, rc, radius, withAlpha(l.accent, 0.30f * alpha));
}

void brackets(SDL_Renderer* r, FRect rc, Argb c, float breath) {
    const float in = breath * 1.0f, arm = 6, t = 2;  // mockup: 18 px arms, 6 px thick at 720p (6 u, 2 u)
    const FRect o = rc.inset(in);
    const Argb sh = withAlpha(look().shadow, 0.5f);
    for (int pass = 0; pass < 2; ++pass) {  // a 1 u drop under the brackets, then the brackets
        const float dy = pass == 0 ? 2.0f / 3 : 0;
        const Argb col = pass == 0 ? sh : c;
        auto Lp = [&](float x, float y, float sx, float sy) {
            fill(r, {sx > 0 ? x : x - arm, (sy > 0 ? y : y - t) + dy, arm, t}, col);
            fill(r, {sx > 0 ? x : x - t, (sy > 0 ? y : y - arm) + dy, t, arm}, col);
        };
        Lp(o.x, o.y, 1, 1);
        Lp(o.r(), o.y, -1, 1);
        Lp(o.x, o.b(), 1, -1);
        Lp(o.r(), o.b(), -1, -1);
    }
}

void button(SDL_Renderer* r, uint32_t id, FRect rc, std::string_view label, bool primary, Interact s, Icon g, float size) {
    // The button-shape rule (design pass sheet a): everything you press is a pill. Primary = filled with the area accent
    // on a 1 u darker lip (one per screen); secondary = an outline pill. Focus lifts it to 1.03 with the thin ring.
    const Look& l = look();
    if (st().classic && st().skin) {
        // Classic: the original UIButton RenderBox (black B0, rounded box art); the main button is the navy plate. Focus /
        // hover: the label turns gold (UiColor::TextFocus) inside a gold frame. Disabled: grey text (UiColor::TextDisabled).
        const FRect b = rc.moved(0, s.pressed ? 1.0f / 3 : 0);
        Opacity op(s.disabled ? 0.6f : 1.0f);
        if (primary) artPanel(r, b, static_cast<int>(PanelStyle::Navy));
        else artPanel(r, b, static_cast<int>(PanelStyle::Rounded), s.pressed ? 0xF0303030u : 0xB0000000u);
        const bool hot = (s.hover || s.focused) && !s.disabled;
        if (hot) roundFrame(r, b, 0, std::max(1.0f / st().canvas.scale, 2.0f / 3), l.focus);
        const Argb tc = s.disabled ? argb(0x707070) : hot ? l.focus : l.text;
        const float gw = g == Icon::None ? 0 : size * 1.15f + 2.67f;
        float x = b.cx() - (textW(label, size, Weight::Bold) + gw) / 2;
        if (g != Icon::None) {
            icon(r, g, x + size * 0.55f, b.cy(), size * 1.15f, tc);
            x += gw;
        }
        textMid(r, label, x, b.y, b.h, size, tc, Align::Left, Weight::Bold);
        return;
    }
    const float hov = anim::fade(anim::id(id, 1), s.hover || s.focused ? 1.0f : 0.0f, anim::tHover);
    const float lift = anim::ease(anim::id(id, 4), s.focused && !anim::reduceMotion() ? shapes().focusLift : 1.0f, anim::kSnappy);
    // Press: squash to 0.96 (smooth buttons), spring back bouncy on release.
    const float sc = anim::ease(anim::id(id, 2), s.pressed ? 0.96f : 1.0f, s.pressed ? anim::Spring{900, 60} : anim::kBouncy) * lift;
    const float lip = primary && !s.pressed ? 1.0f : 0.0f;
    const FRect b = rc.scaled(sc).moved(0, (s.pressed ? 1.0f / 3 : 0) - lip / 2);
    const float rad = pressR(b);
    const float alpha = s.disabled ? 0.4f : 1.0f;
    const float hair = 1.0f / st().canvas.scale;
    if (primary) {
        const Argb fillC = mix(l.accent, mix(l.accent, l.inkLight, 0.34f), hov);  // hover / focus: a clearly lighter accent
        if (lip > 0) roundFill(r, b.moved(0, lip), rad, withAlpha(mix(l.accent, 0xFF000000u, 0.35f), alpha));
        roundFill(r, b, rad, withAlpha(fillC, alpha));
    } else {
        const Argb fillC = s.pressed ? l.press : withAlpha(mix(l.button, l.hover, hov), 0.55f + 0.45f * hov);
        roundFill(r, b, rad, withAlpha(fillC, alpha));
        roundFrame(r, b, rad, std::max(hair, 2.0f / 3), withAlpha(l.textBright, (0.22f + 0.2f * hov) * alpha));
    }
    const Argb tc = withAlpha(primary ? l.accentText : l.text, alpha);
    const float gw = g == Icon::None ? 0 : size * 1.15f + 2.67f;
    const float tw = textW(label, size, Weight::Bold) + gw;
    float x = b.cx() - tw / 2;
    if (g != Icon::None) {
        icon(r, g, x + size * 0.55f, b.cy(), size * 1.15f, tc);
        x += gw;
    }
    textMid(r, label, x, b.y, b.h, size, tc, Align::Left, Weight::Bold);
    // Focus / hover is the button's own look above (hov: lighter fill + brighter rim, and the focus lift), never a wash over it.
}

void iconButton(SDL_Renderer* r, uint32_t id, FRect rc, Icon g, Interact s, bool accentFill) {
    const Look& l = look();
    const float hov = anim::fade(anim::id(id, 1), s.hover || s.focused ? 1.0f : 0.0f, anim::tHover);
    const float lift = anim::reduceMotion() ? 0 : -2 * hov;  // hover lift 2 u, shadow e1 -> e2
    const float sx = anim::ease(anim::id(id, 2), s.pressed ? 1.06f : 1.0f, s.pressed ? anim::Spring{900, 60} : anim::kBouncy);
    const float sy = anim::ease(anim::id(id, 3), s.pressed ? 0.92f : 1.0f, s.pressed ? anim::Spring{900, 60} : anim::kBouncy);
    const float fl = anim::ease(anim::id(id, 4), s.focused && !anim::reduceMotion() ? shapes().focusLift : 1.0f, anim::kSnappy);
    FRect b{rc.cx() - rc.w * sx * fl / 2, rc.b() - rc.h * sy * fl + lift, rc.w * sx * fl, rc.h * sy * fl};
    const float rad = shapes().roundIcons ? std::min(b.w, b.h) / 2 : rCard;  // icon buttons are circles (design pass sheet a)
    if (st().classic && st().skin) {  // Classic: a black box like the original's icon buttons; gold when focused
        const bool hot = s.hover || s.focused;
        if (accentFill) artPanel(r, rc, static_cast<int>(PanelStyle::Navy));
        else artPanel(r, rc, static_cast<int>(PanelStyle::Rounded), s.pressed ? 0xF0303030u : 0xB0000000u);
        if (hot) roundFrame(r, rc, 0, std::max(1.0f / st().canvas.scale, 2.0f / 3), l.focus);
        icon(r, g, rc.cx(), rc.cy(), rc.w * 0.66f, hot ? l.focus : l.text, accentFill);
        return;
    }
    shadow(r, b, rad, hov > 0.5f ? 2 : 1);
    const Argb top = accentFill ? mix(l.accent, l.inkLight, 0.15f) : mix(l.buttonTop, l.hoverTop, hov);
    const Argb bot = accentFill ? l.accent : mix(l.button, l.hover, hov);
    roundGradient(r, b, rad, top, bot);
    roundFrame(r, b, rad, 1.0f / st().canvas.scale, l.rim);
    icon(r, g, b.cx(), b.cy(), b.w * 0.66f, accentFill ? l.accentText : mix(l.icon, l.textBright, hov), accentFill);
}

// ---------------------------------------------------------------- the shared Back (sheet c)

namespace {
struct BackState {
    FRect rc;
    float scale = 0;
    bool shown = false, drawn = false;
};
BackState& back() {
    static BackState b;
    return b;
}
constexpr float kBackText = 6, kBackKeyText = 4;  // 18 px and 12 px at 720p
}  // namespace

FRect backRect(bool compact) {
    if (compact) return {kBackX, kBackY, kBackH, kBackH};
    const std::string key = Prompt::label(Prompt::Back);
    // 6 px pad, 32 px circle, 10 px gap, "Back", 10 px gap, key chip (7 px pads), 20 px pad (the mockup's px / 3).
    const float w = 2 + 32.0f / 3 + 10.0f / 3 + textW("Back", kBackText, Weight::Bold) + 10.0f / 3 +
                    textW(key, kBackKeyText, Weight::Bold) + 14.0f / 3 + 20.0f / 3;
    return {kBackX, kBackY, w, kBackH};
}

void backButton(SDL_Renderer* r, Interact s, bool compact) {
    const Look& l = look();
    const uint32_t id = anim::id("kit.back");
    const FRect rc = backRect(compact);
    const float hov = anim::fade(anim::id(id, 1), s.hover || s.focused ? 1.0f : 0.0f, anim::tHover);
    const float rest = s.focused && !anim::reduceMotion() ? shapes().focusLift : 1.0f;
    const float sc = anim::ease(anim::id(id, 2), s.pressed ? 0.94f : rest, s.pressed ? anim::Spring{900, 60} : anim::kBouncy);
    const FRect b = rc.scaled(sc);
    const float rad = pressR(b), hair = 1.0f / st().canvas.scale;
    const float a = s.disabled ? 0.4f : 1.0f;
    shadow(r, b, rad, 1, 0.6f);
    roundFill(r, b, rad, withAlpha(0xFF000000u, (0.55f + 0.15f * hov) * a));
    roundFrame(r, b, rad, std::max(hair, 2.0f / 3), withAlpha(0xFFFFFFFFu, (0.22f + 0.25f * hov) * a));
    const float cr = 16.0f / 3, ccx = compact ? b.cx() : b.x + 2 + cr, ccy = b.cy();
    circle(r, ccx, ccy, cr, withAlpha(0xFFFFFFFFu, a));
    icon(r, Icon::Left, ccx, ccy, 6, withAlpha(0xFF111114u, a), true);
    if (!compact) {
        float x = ccx + cr + 10.0f / 3;
        textMid(r, "Back", x, b.y, b.h, kBackText, withAlpha(0xFFFFFFFFu, a), Align::Left, Weight::Bold);
        x += textW("Back", kBackText, Weight::Bold) + 10.0f / 3;
        const std::string key = Prompt::label(Prompt::Back);
        const float kw = textW(key, kBackKeyText, Weight::Bold) + 14.0f / 3, kh = 6;
        const FRect chipR{x, b.cy() - kh / 2, kw, kh};
        roundFill(r, chipR, kh / 2, withAlpha(0xFFFFFFFFu, 0.18f * a));
        textMid(r, key, chipR.cx(), chipR.y, chipR.h, kBackKeyText, withAlpha(0xFFDDDDDDu, a), Align::Center, Weight::Bold);
    }
    (void)l;
    BackState& g = back();
    g.rc = rc;
    g.scale = st().canvas.scale;
    g.drawn = true;
}

void backFrameReset() {
    BackState& g = back();
    g.shown = g.drawn;  // what the last frame drew is what the player can click now
    g.drawn = false;
}

bool backHit(float outX, float outY) {
    const BackState& g = back();
    if (!(g.shown || g.drawn) || g.scale <= 0) return false;
    const FRect hit = g.rc.inset(-2);  // a little slack around the pill (touch)
    return hit.contains(outX / g.scale, outY / g.scale);
}

bool backShown() { return back().shown || back().drawn; }

float tabsWidth(const std::vector<TabItem>& items, float size, bool iconsOnlyWhenOff) {
    const bool px = st().canvas.pixel;  // 3DS: bigger icons, tighter padding
    const float pad = px ? 3.0f : 14.0f / 3, gap = 8.0f / 3, ic = px ? 8.0f : 16.0f / 3, trackPad = 4.0f / 3;
    float w = trackPad * 2;
    float widestLabel = 0;
    for (const TabItem& it : items) {
        const float label = textW(it.label, size, Weight::Bold) + (it.icon != Icon::None ? gap : 0);
        widestLabel = std::max(widestLabel, label);
        w += pad * 2 + (it.icon != Icon::None ? ic : 0) + (iconsOnlyWhenOff ? 0 : label);
    }
    // Icons only: tabs() still shows the SELECTED tab's label, so count the widest one (any tab can be the selected one).
    // Without it the Levels tabs ran under the search field at 320x240 (Beta 6.5 row 176).
    if (iconsOnlyWhenOff) w += widestLabel;
    return w;
}

float tabs(SDL_Renderer* r, uint32_t id, FRect track, const std::vector<TabItem>& items, int selected, int hovered,
           std::vector<FRect>* out, float size, bool iconsOnlyWhenOff, bool focused) {
    const Look& l = look();
    const bool px = st().canvas.pixel;  // 3DS: icons and padding follow the track height (24 u touch targets)
    const float trackPad = 4.0f / 3, gap = 8.0f / 3;
    const float ic = px ? std::max(8.0f, std::round((track.h - 2 * trackPad) * 0.5f)) : 16.0f / 3;
    const float pad = px ? std::max(3.0f, std::round((track.h - 2 * trackPad - ic) / 2)) : 14.0f / 3;
    std::vector<FRect> rects;
    float x = track.x + trackPad;
    const float ih = track.h - 2 * trackPad;
    for (size_t i = 0; i < items.size(); ++i) {
        const TabItem& it = items[i];
        const bool on = static_cast<int>(i) == selected;
        const bool showLabel = !iconsOnlyWhenOff || on;
        const float w = pad * 2 + (it.icon != Icon::None ? ic : 0) +
                        (showLabel ? textW(it.label, size, Weight::Bold) + (it.icon != Icon::None ? gap : 0) : 0);
        rects.push_back({x, track.y + trackPad, w, ih});
        x += w;
    }
    const float used = x + trackPad - track.x;
    const FRect tr{track.x, track.y, used, track.h};
    roundFill(r, tr, pressR(tr), l.bg);
    roundFrame(r, tr, pressR(tr), 1.0f / st().canvas.scale, l.border);
    if (selected >= 0 && selected < static_cast<int>(rects.size())) {
        const FRect& s = rects[static_cast<size_t>(selected)];
        const float pillX = anim::ease(anim::id(id, 1), s.x), pw = anim::ease(anim::id(id, 2), s.w);
        const FRect pill{pillX, s.y, pw, s.h};
        shadow(r, pill, pressR(pill), 1);
        // pad / key focus on the strip: the selected pill takes the hover look (lighter), no ring
        roundFill(r, pill, pressR(pill), focused ? mix(l.accent, l.inkLight, 0.38f) : l.accent);
    }
    for (size_t i = 0; i < items.size(); ++i) {
        const TabItem& it = items[i];
        const FRect& rc = rects[i];
        const bool on = static_cast<int>(i) == selected;
        const float hv = anim::fade(anim::id(id, 100 + static_cast<uint32_t>(i)), static_cast<int>(i) == hovered ? 1.0f : 0.0f);
        // The label colour follows the pill: accentText once the pill is over it.
        const Argb off = mix(l.textDim, l.text, hv);
        const Argb c = on ? l.accentText : off;
        float cx = rc.x + pad;
        if (it.icon != Icon::None) {
            icon(r, it.icon, cx + ic / 2, rc.cy(), ic, c, on);
            cx += ic + gap;
        }
        if (!iconsOnlyWhenOff || on) textMid(r, it.label, cx, rc.y, rc.h, size, c, Align::Left, Weight::Bold);
    }
    if (out) *out = std::move(rects);
    return used;
}

float segmentedWidth(const std::vector<std::string>& options, float size) {
    float w = 2;  // 3 px padding each side
    for (const std::string& o : options) w += textW(o, size, Weight::Bold) + 2 * 14.0f / 3;
    return w;
}

void segmented(SDL_Renderer* r, uint32_t id, FRect rc, const std::vector<std::string>& options, int selected,
               std::vector<FRect>* out, float size) {
    const Look& l = look();
    roundFill(r, rc, pressR(rc), l.bg);
    roundFrame(r, rc, pressR(rc), 1.0f / st().canvas.scale, l.border);
    std::vector<FRect> rects;
    float x = rc.x + 1;
    for (const std::string& o : options) {
        const float w = textW(o, size, Weight::Bold) + 2 * 14.0f / 3;
        rects.push_back({x, rc.y + 1, w, rc.h - 2});
        x += w;
    }
    if (selected >= 0 && selected < static_cast<int>(rects.size())) {
        const FRect& s = rects[static_cast<size_t>(selected)];
        const FRect pill{anim::ease(anim::id(id, 1), s.x), s.y, anim::ease(anim::id(id, 2), s.w), s.h};
        shadow(r, pill, pressR(pill), 1);
        roundFill(r, pill, pressR(pill), l.accent);
    }
    for (size_t i = 0; i < options.size(); ++i)
        textMid(r, options[i], rects[i].cx(), rects[i].y, rects[i].h, size,
                static_cast<int>(i) == selected ? l.accentText : l.textDim, Align::Center, Weight::Bold);
    if (out) *out = std::move(rects);
}

void toggle(SDL_Renderer* r, uint32_t id, float x, float y, bool on) {
    const Look& l = look();
    const float t = anim::ease(anim::id(id, 1), on ? 1.0f : 0.0f, anim::kSnappy);
    const float tc = std::clamp(anim::fade(anim::id(id, 2), on ? 1.0f : 0.0f, anim::tMove), 0.0f, 1.0f);
    const FRect track{x, y, kSwitchW, kSwitchH};
    roundFill(r, track, kSwitchH / 2, mix(l.press, l.accent, tc));
    const float k = 7, inset = 1;
    const float kx = x + inset + (kSwitchW - k - 2 * inset) * t;
    const FRect knob{kx, y + inset, k, k};
    shadow(r, knob, k / 2, 1);
    circle(r, knob.cx(), knob.cy(), k / 2, l.knob);
}

void slider(SDL_Renderer* r, uint32_t id, FRect tr, float v, bool showBubble, std::string_view bubble) {
    const Look& l = look();
    v = std::clamp(v, 0.0f, 1.0f);
    const float pos = anim::ease(anim::id(id, 1), v, anim::kSnappy);
    roundFill(r, tr, tr.h / 2, l.press);
    roundFill(r, {tr.x, tr.y, tr.w * std::clamp(pos, 0.0f, 1.0f), tr.h}, tr.h / 2, l.accent);
    const float kx = tr.x + tr.w * pos, kr = 11.0f / 3;
    const FRect knob{kx - kr, tr.cy() - kr, 2 * kr, 2 * kr};
    shadow(r, knob, kr, 1);
    circle(r, kx, tr.cy(), kr, l.knob);
    const float a = anim::fade(anim::id(id, 2), showBubble ? 1.0f : 0.0f, anim::tHover);
    if (a > 0.01f && !bubble.empty()) {
        const FRect bb{kx - 20.0f / 3, tr.y - 34.0f / 3 + (1 - a) * 2, 40.0f / 3, 22.0f / 3};
        shadow(r, bb, rSmall, 2, a);
        roundFill(r, bb, rSmall, withAlpha(l.window, a));
        roundFrame(r, bb, rSmall, 1.0f / st().canvas.scale, withAlpha(l.rim, a));
        textMid(r, bubble, bb.cx(), bb.y, bb.h, 11.0f / 3, withAlpha(l.text, a), Align::Center, Weight::Heavy);
    }
}

void stepper(SDL_Renderer* r, uint32_t id, FRect rc, std::string_view value, bool focused) {
    const Look& l = look();
    (void)id;
    const Argb c = focused ? l.text : l.textDim;
    icon(r, Icon::Left, rc.x + 3, rc.cy(), 7, c);
    textMid(r, value, rc.cx(), rc.y, rc.h, 13.0f / 3, l.text, Align::Center, Weight::Bold);
    icon(r, Icon::Right, rc.r() - 3, rc.cy(), 7, c);
}

void propRow(SDL_Renderer* r, uint32_t id, FRect rc, Interact s) {
    const Look& l = look();
    const float hv = anim::fade(anim::id(id, 1), s.hover || s.focused ? 1.0f : 0.0f, anim::tHover);
    if (hv > 0.003f) roundFill(r, rc, rCard, withAlpha(l.hover, hv));
}

float chip(SDL_Renderer* r, float x, float y, std::string_view label, Argb dotC, float size) {
    const Look& l = look();
    const float h = 10, padL = dotC ? 8.0f / 3 : 4, padR = 4;
    const float w = padL + (dotC ? 6 + 2 : 0) + textW(label, size, Weight::Bold) + padR;
    const FRect rc{x, y, w, h};
    roundFill(r, rc, h / 2, l.panelAlt);
    roundFrame(r, rc, h / 2, 1.0f / st().canvas.scale, l.rim);
    float tx = x + padL;
    if (dotC) { roundFill(r, {tx, y + 2, 6, 6}, rSmall, dotC); tx += 8; }
    textMid(r, label, tx, y, h, size, l.text, Align::Left, Weight::Bold);
    return w;
}

void badge(SDL_Renderer* r, FRect rc, std::string_view label, Argb fillC, Argb textC) {
    roundFill(r, rc, rSmall, fillC);
    textMid(r, label, rc.cx(), rc.y, rc.h, 11.0f / 3, textC, Align::Center, Weight::Heavy);
}

void dot(SDL_Renderer* r, float cx, float cy, float rad) { circle(r, cx, cy, rad, look().warn); }

void tooltip(SDL_Renderer* r, uint32_t id, FRect target, std::string_view s, bool above, bool shown) {
    const float a = anim::fade(id, shown ? 1.0f : 0.0f, anim::tHover);
    if (a < 0.01f || s.empty()) return;
    const float size = 15.0f / 3 * 0.9f, padX = 14.0f / 3, padY = 10.0f / 3, tail = 4;
    const float w = textW(s, size) + 2 * padX, h = lineH(size) + 2 * padY;
    const float rise = (1 - a) * 2;
    float x = std::clamp(target.cx() - w / 2, 4.0f, st().canvas.w - w - 4);
    const float y = above ? target.y - tail - 2 - h + rise : target.b() + tail + 2 + rise;
    const FRect b{x, y, w, h};
    const Look& l = look();
    // The box and its tail are ONE element (Anthony: the arrow faded out of sync): while fading, the whole bubble is
    // drawn opaque into one layer and that layer fades, so the overlapping outline / body / tail never show through
    // each other and the tail can never lag or linger. Fully shown (or no render targets): drawn directly.
    Layer& layer = tooltipLayer();  // freed by kit::shutdown, not by static destruction after the renderer (B6 quit crash)
    const bool layered = a < 0.995f && layer.begin(r);
    const float da = layered ? 1.0f : a;  // alpha used while drawing
    const Argb ink = withAlpha(l.bubbleInk, da);
    const Argb white = withAlpha(l.bubble, da);
    const float o = 1;  // 1 u black outline
    const float tx = std::clamp(target.cx(), b.x + 6, b.r() - 6);
    // Hard drop (3px 6px black 45%), outline, white body, tail.
    roundFill(r, b.moved(1, 2).inset(-o), rSmall + o, withAlpha(l.shadow, 0.45f * da));
    roundFill(r, b.inset(-o), rSmall + o, ink);
    if (above) {
        triangle(r, tx - tail - o * 1.4f, b.b(), tx + tail + o * 1.4f, b.b(), tx, b.b() + tail + o * 1.6f, ink);
        roundFill(r, b, rSmall, white);
        triangle(r, tx - tail, b.b() - 0.5f, tx + tail, b.b() - 0.5f, tx, b.b() + tail, white);
    } else {
        triangle(r, tx - tail - o * 1.4f, b.y, tx + tail + o * 1.4f, b.y, tx, b.y - tail - o * 1.6f, ink);
        roundFill(r, b, rSmall, white);
        triangle(r, tx - tail, b.y + 0.5f, tx + tail, b.y + 0.5f, tx, b.y - tail, white);
    }
    textMid(r, s, b.x + padX, b.y, b.h, size, ink);
    if (layered) layer.end(r, a, 1, 0);
}

void searchField(SDL_Renderer* r, uint32_t id, FRect rc, std::string_view txt, std::string_view placeholder, bool active, bool hover) {
    const Look& l = look();
    const float a = anim::fade(anim::id(id, 1), active ? 1.0f : hover ? 0.5f : 0.0f, anim::tHover);
    roundFill(r, rc, pressR(rc), l.bg);
    roundFrame(r, rc, pressR(rc), 1.0f / st().canvas.scale, mix(l.border, l.accent, a));
    const float ic = 16.0f / 3, padX = 14.0f / 3;
    icon(r, Icon::Search, rc.x + padX + ic / 2, rc.cy(), ic, l.textDim);
    const float tx = rc.x + padX + ic + 8.0f / 3, size = 14.0f / 3;
    const float maxW = rc.r() - padX - tx;
    if (txt.empty()) textMid(r, fit(placeholder, size, maxW), tx, rc.y, rc.h, size, l.textDim);
    else textMid(r, fit(txt, size, maxW), tx, rc.y, rc.h, size, l.text);
    if (active && std::fmod(anim::now(), 1.0f) < 0.6f) {
        const float cx = tx + std::min(textW(txt, size), maxW) + 0.5f;
        fill(r, {cx, rc.cy() - size * 0.6f, 1.0f / st().canvas.scale * 1.5f, size * 1.2f}, l.accent);
    }
}

// ================================================================ Layer

Layer::~Layer() {
    if (tex_) SDL_DestroyTexture(tex_);
}

void Layer::release() {
    if (tex_) SDL_DestroyTexture(tex_);
    tex_ = nullptr;
    prev_ = nullptr;
    w_ = h_ = 0;
}

bool Layer::begin(SDL_Renderer* r) {
    if (!SDL_RenderTargetSupported(r)) return false;
    prev_ = SDL_GetRenderTarget(r);
    int ow = 0, oh = 0;
    if (prev_) SDL_QueryTexture(prev_, nullptr, nullptr, &ow, &oh);
    else SDL_GetRendererOutputSize(r, &ow, &oh);
    if (!tex_ || ow != w_ || oh != h_) {
        if (tex_) SDL_DestroyTexture(tex_);
        tex_ = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, ow, oh);
        w_ = ow;
        h_ = oh;
        if (!tex_) return false;
        SDL_SetTextureBlendMode(tex_, SDL_BLENDMODE_BLEND);
    }
    const Canvas saved = st().canvas;
    if (SDL_SetRenderTarget(r, tex_) != 0) return false;
    SDL_RenderSetViewport(r, nullptr);
    SDL_RenderSetScale(r, 1, 1);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 0);
    SDL_RenderClear(r);
    SDL_RenderSetScale(r, saved.scale, saved.scale);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    return true;
}

void Layer::end(SDL_Renderer* r, float alpha, float scale, float dyU) {
    SDL_SetRenderTarget(r, prev_);
    const Canvas& c = st().canvas;
    SDL_RenderSetViewport(r, nullptr);
    SDL_RenderSetScale(r, c.scale, c.scale);
    SDL_SetTextureAlphaMod(tex_, static_cast<uint8_t>(std::lround(255 * std::clamp(alpha, 0.0f, 1.0f))));
    const SDL_FRect dst{c.w * (1 - scale) / 2, c.h * (1 - scale) / 2 + dyU, c.w * scale, c.h * scale};
    SDL_RenderCopyF(r, tex_, nullptr, &dst);
    SDL_SetTextureAlphaMod(tex_, 255);
}

// ================================================================ FocusRim

void FocusRim::to(FRect rc, bool snap) {
    for (anim::SpringValue* s : {&x_, &y_, &w_, &h_}) s->s = anim::kSnappy;
    if (!init_ || snap || !shown_) {
        x_.snap(rc.x); y_.snap(rc.y); w_.snap(rc.w); h_.snap(rc.h);
        init_ = true;
    } else {
        x_.set(rc.x); y_.set(rc.y); w_.set(rc.w); h_.set(rc.h);
    }
    shown_ = true;
}

void FocusRim::draw(SDL_Renderer* r, float radius, bool asBrackets) {
    if (!shown_) return;
    const float dt = anim::lastDt();
    for (anim::SpringValue* s : {&x_, &y_, &w_, &h_}) s->step(dt);
    const FRect rc = rect();
    // ONE marker: while the mouse is the input device (it moved a moment ago, or it rests on the focused item) the item's own
    // hover look IS the highlight and the rim stays out of the way; with keys / a pad the rim (the accent tint) is the highlight.
#if !defined(__3DS__) && !defined(__WII__) && !defined(__WIIU__)  // consoles are pad-only (a touch-emulated mouse point sticks): always the rim
    {
        // The input device is whichever sent the last REAL event: a mouse motion / click (not a touch-emulated one) or a key / pad
        // press. Only genuine events count, so a screen change never hides the rim.
        static std::atomic<int> lastDevice{0};  // 0 = keys / pad, 1 = mouse
        static bool watching = false;
        if (!watching) {
            watching = true;
            SDL_AddEventWatch([](void*, SDL_Event* e) -> int {
                switch (e->type) {
                    case SDL_MOUSEMOTION: if (e->motion.which != SDL_TOUCH_MOUSEID) lastDevice = 1; break;
                    case SDL_MOUSEBUTTONDOWN: if (e->button.which != SDL_TOUCH_MOUSEID) lastDevice = 1; break;
                    case SDL_KEYDOWN: case SDL_CONTROLLERBUTTONDOWN: case SDL_JOYBUTTONDOWN: case SDL_JOYHATMOTION: lastDevice = 0; break;
                    default: break;
                }
                return 0;
            }, nullptr);
        }
        if (lastDevice == 1) return;  // mouse: the item's own hover look is the one highlight
    }
#endif
    (void)asBrackets;  // the corner brackets are gone everywhere (Anthony): the same grey wash as focusRing()
    // A button-sized radius (rSmall or less) means a pressable control: it follows the skin's shape (pill / circle).
    focusRing(r, rc, radius <= rSmall + 0.01f ? pressR(rc) : radius);
}

// ================================================================ Toasts

void Toasts::push(std::string text, bool problem, std::string action) {
    Item it;
    it.text = std::move(text);
    it.action = std::move(action);
    it.problem = problem;
    it.life = problem ? 8.0f : 4.0f;
    it.id = anim::id("toast", next_++);
    it.y.s = anim::kSnappy;
    items_.push_back(std::move(it));
    if (items_.size() > 3) items_.erase(items_.begin());
    anim::cue(problem ? UiSfx::Deny : UiSfx::Note);
}

void Toasts::update(float dt) {
    for (Item& it : items_) it.age += dt;
    items_.erase(std::remove_if(items_.begin(), items_.end(), [](const Item& it) { return it.age >= it.life; }), items_.end());
}

void Toasts::draw(SDL_Renderer* r, float right, float bottom) {
    const Look& l = look();
    const float h = 18, gap = 4, size = 13.0f / 3;
    float y = bottom;
    for (size_t k = items_.size(); k-- > 0;) {
        Item& it = items_[k];
        y -= h;
        if (!it.placed) { it.y.snap(y + 6); it.placed = true; }
        it.y.set(y);
        it.y.step(anim::lastDt());
        const float in = anim::reduceMotion() ? 1.0f : std::clamp(it.age / anim::tPanel, 0.0f, 1.0f);
        const float out = std::clamp((it.life - it.age) / 0.6f, 0.0f, 1.0f);
        const float a = anim::kDecel.at(in) * out;
        const float slide = anim::reduceMotion() ? 0 : (1 - anim::kDecel.at(in)) * 12;
        const float aw = it.action.empty() ? 0 : textW(it.action, size, Weight::Bold) + 8;
        const float w = std::max(90.0f, textW(it.text, size) + aw + 18);
        const FRect b{right - w + slide, it.y.value, w, h};
        shadow(r, b, rCard, 2, a);
        roundFill(r, b, rCard, withAlpha(l.panelAlt, a));
        roundFrame(r, b, rCard, 1.0f / st().canvas.scale, withAlpha(l.rim, a));
        roundFill(r, {b.x, b.y, 3, b.h}, 1, withAlpha(it.problem ? l.danger : l.accent, a));
        textMid(r, it.text, b.x + 9, b.y, b.h, size, withAlpha(l.text, a));
        if (!it.action.empty()) {
            it.actionRect = {b.r() - aw - 4, b.y + 3, aw, b.h - 6};
            roundFill(r, it.actionRect, rSmall, withAlpha(l.button, a));
            textMid(r, it.action, it.actionRect.cx(), it.actionRect.y, it.actionRect.h, size, withAlpha(l.accent, a), Align::Center, Weight::Bold);
        } else {
            it.actionRect = {};
        }
        y -= gap;
    }
}

int Toasts::actionAt(float x, float y) const {
    for (size_t i = 0; i < items_.size(); ++i)
        if (!items_[i].action.empty() && items_[i].actionRect.contains(x, y)) return static_cast<int>(i);
    return -1;
}

std::string Toasts::takeAction(int index) {
    if (index < 0 || index >= static_cast<int>(items_.size())) return {};
    std::string a = items_[static_cast<size_t>(index)].action;
    items_.erase(items_.begin() + index);
    return a;
}

}  // namespace mvr::kit
