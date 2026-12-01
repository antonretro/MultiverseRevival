#include "engine/ui/TrueTypeFont.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#define STB_TRUETYPE_IMPLEMENTATION
#include "engine/third_party/stb_truetype.h"

namespace mvr {

namespace {
// Typographic marks outside Latin-1 / Extended-A that player text and our own strings use.
constexpr uint32_t kExtraCps[] = {0x2013, 0x2014, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2026, 0x20AC, 0x2122};

// Next codepoint of UTF-8 text; malformed bytes are read as Latin-1 (old saves stored single bytes).
uint32_t nextCp(std::string_view s, size_t& i) {
    const unsigned char c = static_cast<unsigned char>(s[i++]);
    if (c < 0x80) return c;
    const int n = (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : (c & 0xF8) == 0xF0 ? 3 : -1;
    if (n < 0 || i + static_cast<size_t>(n) > s.size()) return c;
    uint32_t cp = c & (0x3F >> n);
    for (int k = 0; k < n; ++k) {
        const unsigned char d = static_cast<unsigned char>(s[i + static_cast<size_t>(k)]);
        if ((d & 0xC0) != 0x80) return c;
        cp = (cp << 6) | (d & 0x3F);
    }
    i += static_cast<size_t>(n);
    return cp;
}
}  // namespace

TrueTypeFont::~TrueTypeFont() {
    if (texture_) SDL_DestroyTexture(texture_);
}

std::unique_ptr<TrueTypeFont> TrueTypeFont::load(SDL_Renderer* r, const std::vector<std::string>& files, int atlasPx) {
    for (const std::string& file : files) {
        std::ifstream in(file, std::ios::binary);
        if (!in) continue;
        std::vector<unsigned char> data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        if (data.size() < 1024) continue;

        stbtt_fontinfo info;
        const int offset = stbtt_GetFontOffsetForIndex(data.data(), 0);
        if (offset < 0 || !stbtt_InitFont(&info, data.data(), offset)) continue;

        auto font = std::unique_ptr<TrueTypeFont>(new TrueTypeFont());
        font->atlasPx_ = std::max(16, atlasPx);
        font->scale_ = stbtt_ScaleForPixelHeight(&info, static_cast<float>(font->atlasPx_));
        font->emToHeight_ = stbtt_ScaleForMappingEmToPixels(&info, 1.0f) / stbtt_ScaleForPixelHeight(&info, 1.0f);
        int asc = 0, desc = 0, gap = 0;
        stbtt_GetFontVMetrics(&info, &asc, &desc, &gap);
        font->ascent_ = asc * font->scale_;
        font->descent_ = desc * font->scale_;
        font->lineGap_ = gap * font->scale_;

        std::vector<uint32_t> cps;
        for (uint32_t c = 32; c < 127; ++c) cps.push_back(c);
        for (uint32_t c = 0xA0; c < kDirect; ++c) cps.push_back(c);
        for (uint32_t c : kExtraCps) cps.push_back(c);
        const int W = 1024;
        int H = 1024;
        std::vector<unsigned char> atlas;
        bool failed = true;
        for (int attempt = 0; attempt < 2 && failed; ++attempt) {  // grows to 1024 x 2048 for big atlas sizes
            if (attempt) H *= 2;
            font->glyphs_ = {};
            font->extra_.clear();
            // Linear filtering must blend white coverage with transparent white, not black.
            atlas.assign(static_cast<size_t>(W) * H * 4, 255);
            for (size_t i = 3; i < atlas.size(); i += 4) atlas[i] = 0;
            int penX = 1, penY = 1, rowH = 0;
            failed = false;
            for (uint32_t c : cps) {
                if (failed) break;
                if (c >= 0x80 && !stbtt_FindGlyphIndex(&info, static_cast<int>(c))) continue;  // not in this face
                int gw = 0, gh = 0, xoff = 0, yoff = 0;
                unsigned char* bmp = stbtt_GetCodepointBitmap(&info, 0, font->scale_, static_cast<int>(c), &gw, &gh, &xoff, &yoff);
                int adv = 0, lsb = 0;
                stbtt_GetCodepointHMetrics(&info, static_cast<int>(c), &adv, &lsb);
                Glyph& g = c < kDirect ? font->glyphs_[c] : font->extra_[c];
                g.baked = true;
                g.advance = static_cast<int>(std::lround(adv * font->scale_));
                g.xoff = xoff;
                g.yoff = yoff;
                g.w = gw;
                g.h = gh;
                if (gw > 0 && gh > 0 && bmp) {
                    if (penX + gw + 1 > W) {
                        penX = 1;
                        penY += rowH + 1;
                        rowH = 0;
                    }
                    if (penY + gh + 1 > H) {
                        failed = true;
                    } else {
                        for (int y = 0; y < gh; ++y)
                            for (int x = 0; x < gw; ++x) {
                                const unsigned char al = bmp[static_cast<size_t>(y) * gw + x];
                                unsigned char* d = &atlas[(static_cast<size_t>(penY + y) * W + (penX + x)) * 4];
                                d[0] = d[1] = d[2] = 255;
                                d[3] = al;
                            }
                        g.u0 = static_cast<float>(penX) / W;
                        g.v0 = static_cast<float>(penY) / H;
                        g.u1 = static_cast<float>(penX + gw) / W;
                        g.v1 = static_cast<float>(penY + gh) / H;
                        penX += gw + 2;
                        rowH = std::max(rowH, gh);
                    }
                }
                if (bmp) stbtt_FreeBitmap(bmp, nullptr);
            }
        }
        font->atlasW_ = W;
        font->atlasH_ = H;
        if (failed) continue;

        font->texture_ = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, W, H);
        if (!font->texture_) continue;
        SDL_UpdateTexture(font->texture_, nullptr, atlas.data(), W * 4);
        SDL_SetTextureBlendMode(font->texture_, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(font->texture_, SDL_ScaleModeLinear);
        return font;
    }
    return nullptr;
}

const TrueTypeFont::Glyph* TrueTypeFont::glyph(uint32_t cp) const {
    if (cp < kDirect) return cp >= 32 && glyphs_[cp].baked ? &glyphs_[cp] : nullptr;
    const auto it = extra_.find(cp);
    return it == extra_.end() ? nullptr : &it->second;
}

int TrueTypeFont::width(std::string_view text, int size) const {
    if (!texture_ || size <= 0) return 0;
    const float s = static_cast<float>(size) / atlasPx_;
    float w = 0;
    for (size_t i = 0; i < text.size();)
        if (const Glyph* g = glyph(nextCp(text, i))) w += g->advance * s;
    return static_cast<int>(std::lround(w));
}

void TrueTypeFont::draw(SDL_Renderer* r, std::string_view text, int x, int y, int size, unsigned argb, bool shadow) const {
    if (!texture_ || size <= 0) return;
    if (shadow) {
        const unsigned a = (argb >> 24) & 0xFF;
        drawOnce(r, text, static_cast<float>(x + 1), static_cast<float>(y + 1), static_cast<float>(size), 0x00000000u | (a << 24));
    }
    drawOnce(r, text, static_cast<float>(x), static_cast<float>(y), static_cast<float>(size), argb);
}

float TrueTypeFont::widthF(std::string_view text, float size) const {
    if (!texture_ || size <= 0) return 0;
    const float s = size / atlasPx_;
    float w = 0;
    for (size_t i = 0; i < text.size();)
        if (const Glyph* g = glyph(nextCp(text, i))) w += g->advance * s;
    return w;
}

void TrueTypeFont::drawF(SDL_Renderer* r, std::string_view text, float x, float y, float size, unsigned argb) const {
    if (!texture_ || size <= 0) return;
    drawOnce(r, text, x, y, size, argb);
}

void TrueTypeFont::drawOnce(SDL_Renderer* r, std::string_view text, float x, float y, float size, unsigned argb) const {
    const float s = size / atlasPx_;
    const float baseline = y + ascent_ * s;
    SDL_SetTextureColorMod(texture_, (argb >> 16) & 0xFF, (argb >> 8) & 0xFF, argb & 0xFF);
    SDL_SetTextureAlphaMod(texture_, (argb >> 24) & 0xFF);
    float pen = x;
    for (size_t i = 0; i < text.size();) {
        const Glyph* gp = glyph(nextCp(text, i));
        if (!gp) continue;
        const Glyph& g = *gp;
        if (g.w > 0 && g.h > 0) {
            const SDL_Rect src{static_cast<int>(std::lround(g.u0 * atlasW_)), static_cast<int>(std::lround(g.v0 * atlasH_)),
                               g.w, g.h};
            // Keep glyph geometry fractional until SDL applies the physical UI scale.
            // Rounding at UI-unit resolution deforms small letters and their spacing.
            const SDL_FRect dst{pen + g.xoff * s, baseline + g.yoff * s, g.w * s, g.h * s};
            SDL_RenderCopyF(r, texture_, &src, &dst);
        }
        pen += g.advance * s;
    }
    SDL_SetTextureColorMod(texture_, 255, 255, 255);
    SDL_SetTextureAlphaMod(texture_, 255);
}

}  // namespace mvr
