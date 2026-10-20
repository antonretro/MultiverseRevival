#include "engine/ui/BitmapFont.h"
#include <algorithm>
#include <SDL.h>
#include "engine/render/TextureCache.h"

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

int BitmapFont::advance(unsigned code) const {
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
    if (shadow) drawRun(r, tex, text, x + 1, y + 1, kShadowArgb, align);
    drawRun(r, tex, text, x, y, argb, align);
}

}  // namespace mvr
