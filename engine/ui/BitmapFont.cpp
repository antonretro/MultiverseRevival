#include "engine/ui/BitmapFont.h"
#include "engine/render/RenderTarget.h"
#include <algorithm>
#include <filesystem>
#include <map>
#include <tuple>
#include <vector>
#include <SDL.h>
#include <cmath>
#include <unordered_map>
#include "engine/platform/Vfs.h"
#include "engine/render/TextureCache.h"
#include "engine/ui/ButtonGlyph.h"
#include "engine/ui/TextShape.h"
#include "engine/third_party/stb_truetype.h"  // declarations; the implementation is in TrueTypeFont.cpp

namespace mvr {

namespace {
// The Unicode pixel font (BitmapFont::setUnicodeFont): Unifont rasterised at 16 px (64 units per em -> 0.25, pixel-exact),
// coverage snapped to on / off, one 512 x 512 page after another, per renderer.
struct UniGlyph {
    bool ok = false;
    int page = -1, x = 0, y = 0, w = 0, h = 0;
    float ox = 0, oy = 0;  // from the pen and the line top, in 16 px units
    float adv = 0;
};
struct Unifont {
    std::string path;
    bool tried = false, ok = false;
    std::vector<uint8_t> data;
    stbtt_fontinfo info{};
    float scale = 0.25f, ascent = 14;
    SDL_Renderer* r = nullptr;
    std::vector<SDL_Texture*> pages;
    int penX = 1, penY = 1, rowH = 0;
    std::unordered_map<uint32_t, UniGlyph> glyphs;
    void reset() {
        for (SDL_Texture* p : pages) SDL_DestroyTexture(p);
        pages.clear();
        glyphs.clear();
        penX = penY = 1;
        rowH = 0;
    }
};
Unifont& uni() {
    static Unifont u;
    return u;
}
bool uniLoad() {
    Unifont& u = uni();
    if (u.tried) return u.ok;
    u.tried = true;
    if (u.path.empty() || !vfs::read(u.path, u.data) || u.data.size() < 1024) return false;
    const int off = stbtt_GetFontOffsetForIndex(u.data.data(), 0);
    if (off < 0 || !stbtt_InitFont(&u.info, u.data.data(), off)) return false;
    u.scale = stbtt_ScaleForMappingEmToPixels(&u.info, 16.0f);
    int asc = 0, desc = 0, gap = 0;
    stbtt_GetFontVMetrics(&u.info, &asc, &desc, &gap);
    u.ascent = std::round(asc * u.scale);
    u.ok = true;
    return true;
}
const UniGlyph* uniGlyph(SDL_Renderer* r, uint32_t cp) {
    Unifont& u = uni();
    if (!uniLoad()) return nullptr;
    if (r && u.r != r) { u.reset(); u.r = r; }
    if (auto it = u.glyphs.find(cp); it != u.glyphs.end()) return it->second.ok ? &it->second : nullptr;
    UniGlyph& g = u.glyphs[cp];
    if (!stbtt_FindGlyphIndex(&u.info, static_cast<int>(cp))) return nullptr;
    int adv = 0, lsb = 0, gw = 0, gh = 0, xo = 0, yo = 0;
    stbtt_GetCodepointHMetrics(&u.info, static_cast<int>(cp), &adv, &lsb);
    g.ok = true;
    g.adv = std::round(adv * u.scale);
    unsigned char* bmp = stbtt_GetCodepointBitmap(&u.info, 0, u.scale, static_cast<int>(cp), &gw, &gh, &xo, &yo);
    g.ox = static_cast<float>(xo);
    g.oy = u.ascent + static_cast<float>(yo);
    g.w = gw;
    g.h = gh;
    constexpr int W = 512, H = 512;
    if (bmp && gw > 0 && gh > 0 && u.r) {
        if (u.penX + gw + 1 > W) { u.penX = 1; u.penY += u.rowH + 1; u.rowH = 0; }
        if (u.pages.empty() || u.penY + gh + 1 > H) {
            if (SDL_Texture* t = SDL_CreateTexture(u.r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, W, H)) {
                std::vector<uint32_t> clear(static_cast<size_t>(W) * H, 0x00FFFFFFu);
                SDL_UpdateTexture(t, nullptr, clear.data(), W * 4);
                SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
                SDL_SetTextureScaleMode(t, SDL_ScaleModeLinear);  // drawn at half size: keep the strokes readable
                u.pages.push_back(t);
            }
            u.penX = u.penY = 1;
            u.rowH = 0;
        }
        if (!u.pages.empty()) {
            // On / off pixels, thickened one pixel to the right: Unifont's 1 px strokes would turn grey at half size next
            // to Font.png's bold 2 px ones; with the extra column they stay solid (a synthetic bold).
            std::vector<uint32_t> px(static_cast<size_t>(gw) * gh);
            for (int y = 0; y < gh; ++y)
                for (int x = 0; x < gw; ++x) {
                    const bool on = bmp[y * gw + x] >= 128 || (x > 0 && bmp[y * gw + x - 1] >= 128);
                    px[static_cast<size_t>(y * gw + x)] = on ? 0xFFFFFFFFu : 0x00FFFFFFu;
                }
            const SDL_Rect dst{u.penX, u.penY, gw, gh};
            SDL_UpdateTexture(u.pages.back(), &dst, px.data(), gw * 4);
            g.page = static_cast<int>(u.pages.size()) - 1;
            g.x = u.penX;
            g.y = u.penY;
            u.penX += gw + 1;
            u.rowH = std::max(u.rowH, gh);
        }
    }
    if (bmp) stbtt_FreeBitmap(bmp, nullptr);
    return &g;
}
// Draws a Unicode-font glyph into the 8-unit line: half its 16 px size.
void uniDraw(SDL_Renderer* r, const UniGlyph& g, float pen, float top, unsigned argb) {
    Unifont& u = uni();
    if (g.page < 0 || g.page >= static_cast<int>(u.pages.size())) return;
    SDL_Texture* t = u.pages[static_cast<size_t>(g.page)];
    setTextureTint(t, argb);
    const SDL_Rect src{g.x, g.y, g.w, g.h};
    const SDL_FRect dst{pen + g.ox * 0.5f, top + g.oy * 0.5f, g.w * 0.5f, g.h * 0.5f};
    SDL_RenderCopyF(r, t, &src, &dst);
    setTextureTint(t, 0xFFFFFFFF);
}
}  // namespace

void BitmapFont::setUnicodeFont(const std::string& path) {
    Unifont& u = uni();
    if (u.path == path) return;
    u.reset();
    u.path = path;
    u.tried = u.ok = false;
    u.data.clear();
}
bool BitmapFont::unicodeReady() { return uniLoad(); }

std::vector<unsigned> BitmapFont::codes(std::string_view line) const {
    std::vector<unsigned> out;
    if (text::hasMultibyte(line) && uniLoad()) {
        for (uint32_t cp : text::visual(line)) {
            if (cp < 0x80 || glyph::isGlyph(cp)) out.push_back(cp);
            else out.push_back(kUni | cp);
        }
        return out;
    }
    for (size_t i = 0; i < line.size();) out.push_back(nextCode(line, i));
    return out;
}

void setTextureTint(SDL_Texture* t, unsigned argb) {
    const unsigned a = argb >> 24;
    SDL_SetTextureColorMod(t, (argb >> 16) & 0xFF, (argb >> 8) & 0xFF, argb & 0xFF);
    SDL_SetTextureAlphaMod(t, a ? a : 255);
}

BitmapFont::BitmapFont(SpriteSheet sheet, bool proportional, std::string image)
    : sheet_(std::move(sheet)), proportional_(proportional) {
    sheet_.image = std::move(image);
}

BitmapFont BitmapFont::fixedGrid(std::string image) {
    SpriteSheet s;
    for (int i = 0; i < 256; ++i) {
        SpriteFrame f;
        f.x = (i % 16) * kCell; f.y = (i / 16) * kCell; f.w = kCell; f.h = kCell;
        s.frames.push_back(f);
    }
    return BitmapFont(std::move(s), false, std::move(image));
}

BitmapFont BitmapFont::load(const std::string& spriteDir, bool proportional) {
    if (!proportional) return fixedGrid();
    // FontPP's Rects are trimmed to the ink of the Font.png next to it, so the glyphs come from that very sheet. Bound by
    // name ("Font"), a level's style found its own Font.png first: Demo 2.1's GameThemes/SMB/Sprite/Font.png has capitals
    // in the lower-case cells, so 'o' (Rect 6 wide) cut the 7-wide 'O' and 'i' (Rect 4 wide, x 73) showed half an 'I' as a
    // 'J' in every SMB / SMB3 speech bubble. Demo 2.1 keeps Font / FontPP out of the per-style sprite reload (the list
    // Etc, Font, FontPP, UIElement, ... in FUN_005ee810 [C]). TextureCache::get takes the full path as the name.
    const std::filesystem::path png = std::filesystem::path(spriteDir) / "Font.png";
    return BitmapFont(loadSprite(spriteDir, "FontPP"), true,
                      vfs::exists(png) ? (std::filesystem::path(spriteDir) / "Font").string() : std::string("Font"));
}

const SpriteFrame* BitmapFont::glyph(unsigned code) const {
    code = remap(code);
    return code < sheet_.frames.size() ? &sheet_.frames[code] : nullptr;
}

namespace {
// A button glyph (engine/ui/ButtonGlyph.h) in a 7x7 box at (x, y), in PlayStation's colour (the shadow pass keeps its own).
void drawButtonGlyph(SDL_Renderer* r, unsigned cp, int x, int y, unsigned argb) {
    const unsigned c = argb == BitmapFont::kShadowArgb ? argb : glyph::colour(cp);
    const unsigned a = c >> 24;
    SDL_SetRenderDrawColor(r, (c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF, a ? a : 255);
    switch (cp) {
        case glyph::kCross:
            SDL_RenderDrawLine(r, x, y, x + 6, y + 6);
            SDL_RenderDrawLine(r, x + 6, y, x, y + 6);
            break;
        case glyph::kCircle: {
            static const SDL_Point ring[] = {{2, 0}, {3, 0}, {4, 0}, {1, 1}, {5, 1}, {0, 2}, {6, 2}, {0, 3}, {6, 3}, {0, 4}, {6, 4},
                                             {1, 5}, {5, 5}, {2, 6}, {3, 6}, {4, 6}};
            for (const SDL_Point& p : ring) SDL_RenderDrawPoint(r, x + p.x, y + p.y);
            break;
        }
        case glyph::kSquare: {
            const SDL_Rect box{x, y + 1, 6, 6};
            SDL_RenderDrawRect(r, &box);
            break;
        }
        case glyph::kCoin: {  // the font's coin (Font.png glyph 3, a level text's '$'): a gold oval with a darker slot
            const SDL_Rect body[] = {{x + 2, y, 3, 7}, {x + 1, y + 1, 5, 5}};
            for (const SDL_Rect& b : body) SDL_RenderFillRect(r, &b);
            if (argb != BitmapFont::kShadowArgb) {
                SDL_SetRenderDrawColor(r, 0xB0, 0x60, 0x10, a ? a : 255);
                SDL_RenderDrawLine(r, x + 3, y + 2, x + 3, y + 4);
            }
            break;
        }
        default:  // triangle
            SDL_RenderDrawLine(r, x + 3, y, x, y + 6);
            SDL_RenderDrawLine(r, x + 3, y, x + 6, y + 6);
            SDL_RenderDrawLine(r, x, y + 6, x + 6, y + 6);
            break;
    }
}
}  // namespace

int BitmapFont::advance(unsigned code) const {
    if (code & kUni) {  // half the Unicode font's 16 px advance: 4 for a narrow character, 8 for a wide (CJK) one
        const UniGlyph* g = uniGlyph(nullptr, code & ~kUni);
        return g ? static_cast<int>(std::lround(g->adv * 0.5f)) : advance('?');
    }
    if (glyph::isGlyph(code)) return 9;  // a 7 px shape and a gap
    if (!proportional_) return kCell;
    const SpriteFrame* g = glyph(code);
    if (!g) g = glyph('?');
    return g ? g->w + 1 : 0;
}

unsigned BitmapFont::nextCode(std::string_view s, size_t& i) {
    const auto c = static_cast<unsigned char>(s[i++]);
    if (c < 0x80) return c;
    // Two-byte UTF-8 (U+0080..U+07FF): keep Latin-1, the font's upper half.
    if ((c & 0xE0) == 0xC0 && i < s.size()) {
        const unsigned cp = ((c & 0x1Fu) << 6) | (static_cast<unsigned char>(s[i++]) & 0x3Fu);
        return cp <= 0xFF ? cp : '?';
    }
    // Button glyphs (U+E100..: engine/ui/ButtonGlyph.h) come through whole.
    if ((c & 0xF0) == 0xE0 && i + 1 < s.size()) {
        const unsigned cp = ((c & 0x0Fu) << 12) | ((static_cast<unsigned char>(s[i]) & 0x3Fu) << 6) | (static_cast<unsigned char>(s[i + 1]) & 0x3Fu);
        if (glyph::isGlyph(cp)) { i += 2; return cp; }
    }
    // Longer sequences: skip continuation bytes.
    while (i < s.size() && (static_cast<unsigned char>(s[i]) & 0xC0) == 0x80) ++i;
    return '?';
}

int BitmapFont::lineWidth(std::string_view line) const {
    int w = 0;
    for (unsigned code : codes(line)) w += advance(code);
    return w;
}

int BitmapFont::textWidth(std::string_view text) const {
    int best = 0;
    size_t start = 0;
    while (true) {
        const size_t nl = text.find('\n', start);
        best = std::max(best, lineWidth(text.substr(start, nl == std::string_view::npos ? nl : nl - start)));
        if (nl == std::string_view::npos) return best;
        start = nl + 1;
    }
}

int BitmapFont::textHeight(std::string_view text) const {
    if (text.empty()) return 0;
    return (static_cast<int>(std::count(text.begin(), text.end(), '\n')) + 1) * lineHeight();
}

namespace {
// Beta 6 (Anthony: moving text snaps to whole pixels, "text in general"): a fractional offset, in drawing units, added to every
// glyph of the next draws. In the free (non-pixel-perfect) world pass the glyphs go through the same one-rounding-per-edge
// transform as the sprites (snapWorldRect, to whole TARGET pixels), so text scrolls and moves like any other picture.
double gSubX = 0.0, gSubY = 0.0;
int copyGlyph(SDL_Renderer* r, SDL_Texture* t, const SDL_Rect* src, const SDL_Rect& dst) {
    if (gSubX != 0.0 || gSubY != 0.0) {
        float sx = 1, sy = 1;
        SDL_RenderGetScale(r, &sx, &sy);
        if (sx > 0 && sy > 0) {
            SDL_FRect f;
            snapWorldRect(static_cast<float>(dst.x), static_cast<float>(dst.y), static_cast<float>(dst.w), static_cast<float>(dst.h),
                          sx, sy, gSubX, gSubY, f.x, f.y, f.w, f.h);
            return SDL_RenderCopyF(r, t, src, &f);
        }
    }
    return SDL_RenderCopy(r, t, src, &dst);
}
}  // namespace
void BitmapFont::setSubpixel(double x, double y) { gSubX = x; gSubY = y; }

void BitmapFont::drawRun(SDL_Renderer* r, TextureCache& tex, std::string_view text, int x, int y,
                         unsigned argb, Align align) const {
    SDL_Texture* t = tex.get(sheet_.image);
    if (!t) return;
    setTextureTint(t, argb);
    size_t start = 0;
    while (true) {
        const size_t nl = text.find('\n', start);
        const std::string_view line = text.substr(start, nl == std::string_view::npos ? nl : nl - start);
        int pen = x;
        if (align == Align::Center) pen -= lineWidth(line) / 2;
        else if (align == Align::Right) pen -= lineWidth(line);
        for (const unsigned code : codes(line)) {
            if (code & kUni) {
                if (const UniGlyph* u = uniGlyph(r, code & ~kUni)) uniDraw(r, *u, static_cast<float>(pen), static_cast<float>(y), argb);
                pen += advance(code);
                continue;
            }
            if (glyph::isGlyph(code)) { drawButtonGlyph(r, code, pen, y, argb); pen += advance(code); continue; }
            const SpriteFrame* g = glyph(code);
            if (!g) g = glyph('?');
            if (g && code != ' ' && g->w > 0) {
                SDL_Rect src{g->x, g->y, g->w, g->h};
                SDL_Rect dst{pen - static_cast<int>(g->ox), y - static_cast<int>(g->oy), g->w, g->h};
                copyGlyph(r, t, &src, dst);
            }
            pen += advance(code);
        }
        if (nl == std::string_view::npos) break;
        start = nl + 1;
        y += lineHeight();
    }
    setTextureTint(t, 0xFFFFFFFF);
}

void BitmapFont::draw(SDL_Renderer* r, TextureCache& tex, std::string_view text, int x, int y, unsigned argb,
                      Align align, bool shadow) const {
    draw(r, tex, text, x, y, argb, align, shadow ? Style::Shadow : Style::Plain);
}

namespace {
bool gOutlineEnabled = true;  // Options > Text outline
}
void BitmapFont::setOutlineEnabled(bool on) { gOutlineEnabled = on; }
bool BitmapFont::outlineEnabled() { return gOutlineEnabled; }

void BitmapFont::draw(SDL_Renderer* r, TextureCache& tex, std::string_view text, int x, int y, unsigned argb,
                      Align align, Style style, unsigned outlineArgb) const {
    if (style == Style::Outline && !gOutlineEnabled) style = Style::Shadow;
    if (style == Style::Shadow) {
        drawRun(r, tex, text, x + 1, y + 1, kShadowArgb, align);
    } else if (style == Style::Outline) {
        // The outline keeps the text's own alpha (faded text gets a faded outline).
        const unsigned a = argb >> 24;
        const unsigned outline = ((a ? a : 0xFFu) << 24) | (outlineArgb & 0xFFFFFFu);
        if (!drawOutlineRun(r, tex, text, x, y, outline, align))
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx)
                    if (dx || dy) drawRun(r, tex, text, x + dx, y + dy, outline, align);
    }
    drawRun(r, tex, text, x, y, argb, align);
}

namespace {
// One outline atlas per (renderer, font texture, frame layout): every glyph's frame drawn at the 9 offsets
// -1..1 x -1..1 (white) into its own (w+2)x(h+2) slot, so drawing a slot tinted black gives a 1 px outline.
struct OutlineAtlas {
    SDL_Texture* tex = nullptr;
    int srcW = 0, srcH = 0;       // the font texture's size when it was made (a reloaded texture differs)
    std::vector<SDL_Rect> slots;  // per frame; w == 0 for an empty frame
};
// Keyed by the frame list's size and its first frame's place on the sheet (fixed grid vs FontPP on the same image).
using AtlasKey = std::tuple<SDL_Renderer*, SDL_Texture*, size_t, int, int, int>;
std::map<AtlasKey, OutlineAtlas>& atlases() {
    static std::map<AtlasKey, OutlineAtlas> m;
    return m;
}

const OutlineAtlas* outlineAtlas(SDL_Renderer* r, SDL_Texture* font, const std::vector<SpriteFrame>& frames) {
    if (frames.empty()) return nullptr;
    int fw = 0, fh = 0;
    if (SDL_QueryTexture(font, nullptr, nullptr, &fw, &fh) != 0) return nullptr;
    const AtlasKey key{r, font, frames.size(), frames[65 < frames.size() ? 65 : 0].x,
                       frames[65 < frames.size() ? 65 : 0].y, frames[65 < frames.size() ? 65 : 0].w};
    auto& m = atlases();
    if (auto it = m.find(key); it != m.end()) {
        if (it->second.tex && it->second.srcW == fw && it->second.srcH == fh) return &it->second;
        if (!it->second.tex && it->second.srcW == fw && it->second.srcH == fh) return nullptr;  // failed before
        if (it->second.tex) SDL_DestroyTexture(it->second.tex);
        m.erase(it);
    }
    // Slots in rows of 16; cell = the largest frame + 2.
    int cw = 1, ch = 1;
    for (const SpriteFrame& f : frames) { cw = std::max(cw, f.w + 2); ch = std::max(ch, f.h + 2); }
    const int cols = 16, rows = (static_cast<int>(frames.size()) + cols - 1) / cols;
    OutlineAtlas a;
    a.srcW = fw; a.srcH = fh;
    a.tex = SDL_CreateTexture(r, mvr::kRenderTargetFormat, SDL_TEXTUREACCESS_TARGET, cols * cw, std::max(1, rows) * ch);
    if (!a.tex) { m[key] = a; return nullptr; }
    SDL_SetTextureBlendMode(a.tex, SDL_BLENDMODE_BLEND);
    // Save the caller's target state (UI scale, menu-area viewport, clip, draw colour) and restore it after.
    SDL_Texture* prevTarget = SDL_GetRenderTarget(r);
    float sx = 1, sy = 1;
    SDL_RenderGetScale(r, &sx, &sy);
    SDL_Rect vp, clip;
    SDL_RenderGetViewport(r, &vp);
    SDL_RenderGetClipRect(r, &clip);
    const SDL_bool clipped = SDL_RenderIsClipEnabled(r);
    Uint8 cr = 0, cg = 0, cb = 0, ca = 0;
    SDL_GetRenderDrawColor(r, &cr, &cg, &cb, &ca);
    if (SDL_SetRenderTarget(r, a.tex) != 0) {
        SDL_DestroyTexture(a.tex);
        a.tex = nullptr;
        m[key] = a;
        return nullptr;
    }
    SDL_RenderSetScale(r, 1, 1);
    SDL_RenderSetViewport(r, nullptr);
    SDL_RenderSetClipRect(r, nullptr);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 0);
    SDL_RenderClear(r);
    setTextureTint(font, 0xFFFFFFFF);
    a.slots.assign(frames.size(), SDL_Rect{0, 0, 0, 0});
    for (size_t i = 0; i < frames.size(); ++i) {
        const SpriteFrame& f = frames[i];
        if (f.w <= 0 || f.h <= 0) continue;
        const SDL_Rect slot{static_cast<int>(i % cols) * cw, static_cast<int>(i / cols) * ch, f.w + 2, f.h + 2};
        const SDL_Rect src{f.x, f.y, f.w, f.h};
        for (int dy = 0; dy <= 2; ++dy)
            for (int dx = 0; dx <= 2; ++dx) {
                const SDL_Rect dst{slot.x + dx, slot.y + dy, f.w, f.h};
                SDL_RenderCopy(r, font, &src, &dst);
            }
        a.slots[i] = slot;
    }
    SDL_SetRenderTarget(r, prevTarget);
    SDL_RenderSetScale(r, sx, sy);
    SDL_RenderSetViewport(r, &vp);
    SDL_RenderSetClipRect(r, clipped ? &clip : nullptr);
    SDL_SetRenderDrawColor(r, cr, cg, cb, ca);
    m[key] = std::move(a);
    return &m[key];
}
}  // namespace

bool drawFrameOutline(SDL_Renderer* r, SDL_Texture* sheet, const std::vector<SpriteFrame>& frames, size_t index, int x,
                      int y, unsigned argb) {
    if (!gOutlineEnabled) return true;  // Options > Text outline off: no outline
    if (!sheet || index >= frames.size()) return true;
    const OutlineAtlas* a = outlineAtlas(r, sheet, frames);
    if (!a) return false;
    if (index >= a->slots.size()) return true;  // a stale cached atlas of another sheet (a freed texture's address reused): never index past it
    const SDL_Rect& slot = a->slots[index];
    if (slot.w <= 0) return true;
    setTextureTint(a->tex, argb);
    const SDL_Rect dst{x - 1, y - 1, slot.w, slot.h};
    copyGlyph(r, a->tex, &slot, dst);
    return true;
}

bool BitmapFont::drawOutlineRun(SDL_Renderer* r, TextureCache& tex, std::string_view text, int x, int y,
                                unsigned argb, Align align) const {
    SDL_Texture* t = tex.get(sheet_.image);
    if (!t) return true;  // no font texture: nothing to outline
    const OutlineAtlas* a = outlineAtlas(r, t, sheet_.frames);
    if (!a) return false;
    setTextureTint(a->tex, argb);
    size_t start = 0;
    while (true) {
        const size_t nl = text.find('\n', start);
        const std::string_view line = text.substr(start, nl == std::string_view::npos ? nl : nl - start);
        int pen = x;
        if (align == Align::Center) pen -= lineWidth(line) / 2;
        else if (align == Align::Right) pen -= lineWidth(line);
        for (const unsigned code : codes(line)) {
            if (code & kUni) {  // a Unicode-font glyph: its outline is the glyph itself at the 8 one-pixel offsets
                if (const UniGlyph* u = uniGlyph(r, code & ~kUni))
                    for (int dy = -1; dy <= 1; ++dy)
                        for (int dx = -1; dx <= 1; ++dx)
                            if (dx || dy) uniDraw(r, *u, static_cast<float>(pen + dx), static_cast<float>(y + dy), argb);
                pen += advance(code);
                continue;
            }
            if (glyph::isGlyph(code)) { pen += advance(code); continue; }  // shapes have no outline
            const SpriteFrame* g = glyph(code);
            if (!g) g = glyph('?');
            if (g && code != ' ' && g->w > 0) {
                const SDL_Rect& slot = a->slots[static_cast<size_t>(g - sheet_.frames.data())];
                if (slot.w > 0) {
                    const SDL_Rect dst{pen - static_cast<int>(g->ox) - 1, y - static_cast<int>(g->oy) - 1, slot.w,
                                       slot.h};
                    copyGlyph(r, a->tex, &slot, dst);
                }
            }
            pen += advance(code);
        }
        if (nl == std::string_view::npos) break;
        start = nl + 1;
        y += lineHeight();
    }
    return true;
}

}  // namespace mvr
