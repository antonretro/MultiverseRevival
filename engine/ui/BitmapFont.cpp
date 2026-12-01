#include "engine/ui/BitmapFont.h"
#include <algorithm>
#include <map>
#include <tuple>
#include <vector>
#include <SDL.h>
#include "engine/render/TextureCache.h"
#include "engine/ui/ButtonGlyph.h"

namespace mvr {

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
    return BitmapFont(loadSprite(spriteDir, "FontPP"), true, "Font");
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
        default:  // triangle
            SDL_RenderDrawLine(r, x + 3, y, x, y + 6);
            SDL_RenderDrawLine(r, x + 3, y, x + 6, y + 6);
            SDL_RenderDrawLine(r, x, y + 6, x + 6, y + 6);
            break;
    }
}
}  // namespace

int BitmapFont::advance(unsigned code) const {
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
    for (size_t i = 0; i < line.size();) w += advance(nextCode(line, i));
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
        for (size_t i = 0; i < line.size();) {
            const unsigned code = nextCode(line, i);
            if (glyph::isGlyph(code)) { drawButtonGlyph(r, code, pen, y, argb); pen += advance(code); continue; }
            const SpriteFrame* g = glyph(code);
            if (!g) g = glyph('?');
            if (g && code != ' ' && g->w > 0) {
                SDL_Rect src{g->x, g->y, g->w, g->h};
                SDL_Rect dst{pen - static_cast<int>(g->ox), y - static_cast<int>(g->oy), g->w, g->h};
                SDL_RenderCopy(r, t, &src, &dst);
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
                      Align align, Style style) const {
    if (style == Style::Outline && !gOutlineEnabled) style = Style::Shadow;
    if (style == Style::Shadow) {
        drawRun(r, tex, text, x + 1, y + 1, kShadowArgb, align);
    } else if (style == Style::Outline) {
        // The outline keeps the text's own alpha (faded text gets a faded outline).
        const unsigned a = argb >> 24;
        const unsigned outline = ((a ? a : 0xFFu) << 24) | (kOutlineArgb & 0xFFFFFFu);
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
    a.tex = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, cols * cw, std::max(1, rows) * ch);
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
    SDL_RenderCopy(r, a->tex, &slot, &dst);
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
        for (size_t i = 0; i < line.size();) {
            const unsigned code = nextCode(line, i);
            if (glyph::isGlyph(code)) { pen += advance(code); continue; }  // shapes have no outline
            const SpriteFrame* g = glyph(code);
            if (!g) g = glyph('?');
            if (g && code != ' ' && g->w > 0) {
                const SDL_Rect& slot = a->slots[static_cast<size_t>(g - sheet_.frames.data())];
                if (slot.w > 0) {
                    const SDL_Rect dst{pen - static_cast<int>(g->ox) - 1, y - static_cast<int>(g->oy) - 1, slot.w,
                                       slot.h};
                    SDL_RenderCopy(r, a->tex, &slot, &dst);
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
