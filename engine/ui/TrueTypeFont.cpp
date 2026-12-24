#include "engine/ui/TrueTypeFont.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <mutex>
#include "engine/platform/Vfs.h"
#include "engine/ui/TextShape.h"
#define STB_TRUETYPE_IMPLEMENTATION
#include "engine/third_party/stb_truetype.h"

namespace mvr {

// Where a pixel's alpha is in an ARGB8888 picture filled byte by byte: last on a PC, first on the Wii U and Wii (big-endian).
// Always "last" gave every letter there a solid yellow box.
static constexpr int kAlphaByte = SDL_BYTEORDER == SDL_BIG_ENDIAN ? 0 : 3;

struct TrueTypeFont::Face {
    std::vector<uint8_t> data;
    stbtt_fontinfo info{};
    int unitsPerEm = 1000;
    bool has(uint32_t cp) { return stbtt_FindGlyphIndex(&info, static_cast<int>(cp)) != 0; }
};

namespace {
using FacePtr = std::shared_ptr<TrueTypeFont::Face>;

// "path" or "path#index" (a face inside a .ttc). Through the VFS, so fonts can ship in the data pak.
FacePtr openFace(const std::string& spec) {
    std::string path = spec;
    int index = 0;
    if (const size_t h = spec.rfind('#'); h != std::string::npos && h + 1 < spec.size()) {
        path = spec.substr(0, h);
        index = std::atoi(spec.c_str() + h + 1);
    }
    auto f = std::make_shared<TrueTypeFont::Face>();
    if (!vfs::read(path, f->data)) {
        std::ifstream in(path, std::ios::binary);  // a system font outside the VFS (WINDIR/Fonts)
        if (!in) return nullptr;
        f->data.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    if (f->data.size() < 1024) return nullptr;
    const int offset = stbtt_GetFontOffsetForIndex(f->data.data(), index);
    if (offset < 0 || !stbtt_InitFont(&f->info, f->data.data(), offset)) return nullptr;
    const int hhea = stbtt__find_table(f->info.data, static_cast<stbtt_uint32>(f->info.fontstart), "head");
    if (hhea) f->unitsPerEm = ttUSHORT(f->info.data + hhea + 18);
    return f;
}

// The fallback sets (0 regular, 1 bold): file specs, and the faces opened from them on first need.
struct Fallbacks {
    std::mutex m;
    std::vector<std::string> specs[2];
    std::vector<FacePtr> faces[2];
    bool opened[2] = {false, false};
    unsigned gen = 1;
};
Fallbacks& fallbacks() {
    static Fallbacks f;
    return f;
}
const std::vector<FacePtr>& fallbackFaces(int set) {
    Fallbacks& f = fallbacks();
    std::lock_guard<std::mutex> lock(f.m);
    if (!f.opened[set]) {
        f.opened[set] = true;
        for (const std::string& s : f.specs[set])
            if (FacePtr p = openFace(s)) f.faces[set].push_back(std::move(p));
    }
    return f.faces[set];
}
}  // namespace

void TrueTypeFont::setFallbacks(int set, const std::vector<std::string>& files) {
    if (set < 0 || set > 1) return;
    Fallbacks& f = fallbacks();
    std::lock_guard<std::mutex> lock(f.m);
    if (f.specs[set] == files) return;
    f.specs[set] = files;
    f.faces[set].clear();
    f.opened[set] = false;
    ++f.gen;
}

namespace {
// Typographic marks outside Latin-1 / Extended-A that player text and our own strings use.
constexpr uint32_t kExtraCps[] = {0x2013, 0x2014, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2026, 0x20AC, 0x2122};

// UTF-8 decoding (malformed bytes read as Latin-1, as old saves stored single bytes) is text::decode / text::visual.
}  // namespace

TrueTypeFont::~TrueTypeFont() {
    if (texture_) SDL_DestroyTexture(texture_);
    for (SDL_Texture* m : mips_)
        if (m) SDL_DestroyTexture(m);
    for (SDL_Texture* p : pages_) SDL_DestroyTexture(p);
}

std::unique_ptr<TrueTypeFont> TrueTypeFont::load(SDL_Renderer* r, const std::vector<std::string>& files, int atlasPx) {
    for (const std::string& file : files) {
        FacePtr face = openFace(file);
        if (!face) continue;
        stbtt_fontinfo& info = face->info;

        auto font = std::unique_ptr<TrueTypeFont>(new TrueTypeFont());
        font->renderer_ = r;
        font->face_ = face;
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
        // Small atlas sizes (the 3DS / Wii use 22 px, Kit.cpp kAtlasPx) fit the ~330 baked glyphs in 512 x 512 (1 MB ARGB
        // instead of 4); the 56 px desktop atlas keeps 1024 x 1024.
        const int W = font->atlasPx_ <= 32 ? 512 : 1024;
        int H = W;
        std::vector<unsigned char> atlas;
        bool failed = true;
        for (int attempt = 0; attempt < 2 && failed; ++attempt) {  // grows to W x 2W when the glyphs do not fit
            if (attempt) H *= 2;
            font->glyphs_ = {};
            font->extra_.clear();
            // Linear filtering must blend white coverage with transparent white, not black.
            atlas.assign(static_cast<size_t>(W) * H * 4, 255);
            for (size_t i = 3; i < atlas.size(); i += 4) atlas[i] = 0;
            // Glyphs start on multiples of 4 with 8+ texels between them: at the 1/4 mip every glyph keeps its own cells plus
            // the transparent border texel drawOnce draws around it.
            constexpr int kPad = 8;
            auto up4 = [](int v) { return (v + 3) & ~3; };
            int penX = kPad, penY = kPad, rowH = 0;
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
                    if (penX + gw + kPad > W) {
                        penX = kPad;
                        penY = up4(penY + rowH + kPad);
                        rowH = 0;
                    }
                    if (penY + gh + kPad > H) {
                        failed = true;
                    } else {
                        for (int y = 0; y < gh; ++y)
                            for (int x = 0; x < gw; ++x) {
                                const unsigned char al = bmp[static_cast<size_t>(y) * gw + x];
                                unsigned char* d = &atlas[(static_cast<size_t>(penY + y) * W + (penX + x)) * 4];
                                d[0] = d[1] = d[2] = d[3] = 255;
                                d[kAlphaByte] = al;
                            }
                        g.u0 = static_cast<float>(penX) / W;
                        g.v0 = static_cast<float>(penY) / H;
                        g.u1 = static_cast<float>(penX + gw) / W;
                        g.v1 = static_cast<float>(penY + gh) / H;
                        penX = up4(penX + gw + kPad);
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
        // Mips (desktop atlases only; the 3DS / Wii 22 px atlas is never shrunk much and memory is tight there).
        if (font->atlasPx_ > 32) {
            std::vector<unsigned char> level = atlas;
            int lw = W, lh = H;
            for (SDL_Texture*& mip : font->mips_) {
                const int nw = lw / 2, nh = lh / 2;
                std::vector<unsigned char> next(static_cast<size_t>(nw) * nh * 4, 255);
                for (int y = 0; y < nh; ++y)
                    for (int x = 0; x < nw; ++x) {
                        auto al = [&](int px, int py) { return static_cast<int>(level[(static_cast<size_t>(py) * lw + px) * 4 + kAlphaByte]); };
                        next[(static_cast<size_t>(y) * nw + x) * 4 + kAlphaByte] = static_cast<unsigned char>(
                            (al(2 * x, 2 * y) + al(2 * x + 1, 2 * y) + al(2 * x, 2 * y + 1) + al(2 * x + 1, 2 * y + 1) + 2) / 4);
                    }
                mip = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, nw, nh);
                if (!mip) break;
                SDL_UpdateTexture(mip, nullptr, next.data(), nw * 4);
                SDL_SetTextureBlendMode(mip, SDL_BLENDMODE_BLEND);
                SDL_SetTextureScaleMode(mip, SDL_ScaleModeLinear);
                level.swap(next);
                lw = nw;
                lh = nh;
            }
        }
        return font;
    }
    return nullptr;
}

const TrueTypeFont::Glyph* TrueTypeFont::glyph(uint32_t cp) const {
    if (cp < kDirect) {
        if (cp < 32) return nullptr;
        if (glyphs_[cp].baked) return &glyphs_[cp];
    } else if (const auto it = extra_.find(cp); it != extra_.end()) {
        return &it->second;
    }
    if (cp < 0x80 && cp != 0xA0) return nullptr;  // ASCII the face lacks stays missing (as before)
    const unsigned gen = fallbacks().gen;
    if (cacheGen_ != gen) {  // the fallback faces changed (a language switch): drop the old fallback glyphs
        dynamic_.clear();
        for (SDL_Texture* p : pages_) SDL_DestroyTexture(p);
        pages_.clear();
        penX_ = penY_ = 1;
        rowH_ = 0;
        cacheGen_ = gen;
    }
    if (const auto it = dynamic_.find(cp); it != dynamic_.end()) return it->second.baked ? &it->second : nullptr;
    return rasterise(cp);
}

// A character outside the baked set: from this face if it has it, else the first fallback face that does, at the same
// em size, into a 1024 x 1024 page (a new page when one fills up). Kept until the fallbacks change.
const TrueTypeFont::Glyph* TrueTypeFont::rasterise(uint32_t cp) const {
    Glyph& g = dynamic_[cp];
    Face* face = face_ && face_->has(cp) ? face_.get() : nullptr;
    if (!face)
        for (const FacePtr& f : fallbackFaces(bold_ ? 1 : 0))
            if (f->has(cp)) { face = f.get(); break; }
    if (!face || !renderer_) return nullptr;  // missing everywhere: remembered as not baked
    const float emPx = face_ ? scale_ * static_cast<float>(face_->unitsPerEm) : static_cast<float>(atlasPx_);
    const float sc = face == face_.get() ? scale_ : stbtt_ScaleForMappingEmToPixels(&face->info, emPx);
    int gw = 0, gh = 0, xoff = 0, yoff = 0, adv = 0, lsb = 0;
    unsigned char* bmp = stbtt_GetCodepointBitmap(&face->info, 0, sc, static_cast<int>(cp), &gw, &gh, &xoff, &yoff);
    stbtt_GetCodepointHMetrics(&face->info, static_cast<int>(cp), &adv, &lsb);
    g.baked = true;
    g.advance = static_cast<int>(std::lround(adv * sc));
    g.xoff = xoff;
    g.yoff = yoff;
    g.w = gw;
    g.h = gh;
    const int W = atlasPx_ <= 32 ? 512 : 1024, H = W;  // small atlases (3DS / Wii): small pages too
    if (gw > 0 && gh > 0 && bmp && gw < W - 2 && gh < H - 2) {
        if (penX_ + gw + 1 > W) { penX_ = 1; penY_ += rowH_ + 1; rowH_ = 0; }
        if (pages_.empty() || penY_ + gh + 1 > H) {
            SDL_Texture* t = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, W, H);
            if (t) {
                std::vector<uint32_t> clear(static_cast<size_t>(W) * H, 0x00FFFFFFu);  // transparent white (linear filtering)
                SDL_UpdateTexture(t, nullptr, clear.data(), W * 4);
                SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
                SDL_SetTextureScaleMode(t, SDL_ScaleModeLinear);
                pages_.push_back(t);
            }
            penX_ = penY_ = 1;
            rowH_ = 0;
        }
        if (!pages_.empty()) {
            std::vector<uint32_t> px(static_cast<size_t>(gw) * gh);
            for (int i = 0; i < gw * gh; ++i) px[static_cast<size_t>(i)] = (static_cast<uint32_t>(bmp[i]) << 24) | 0x00FFFFFFu;
            const SDL_Rect dst{penX_, penY_, gw, gh};
            SDL_UpdateTexture(pages_.back(), &dst, px.data(), gw * 4);
            g.page = static_cast<int>(pages_.size()) - 1;
            g.u0 = static_cast<float>(penX_) / W;
            g.v0 = static_cast<float>(penY_) / H;
            g.u1 = static_cast<float>(penX_ + gw) / W;
            g.v1 = static_cast<float>(penY_ + gh) / H;
            penX_ += gw + 2;
            rowH_ = std::max(rowH_, gh);
        } else {
            g.w = g.h = 0;
        }
    }
    if (bmp) stbtt_FreeBitmap(bmp, nullptr);
    return &g;
}

int TrueTypeFont::width(std::string_view text, int size) const {
    if (!texture_ || size <= 0) return 0;
    return static_cast<int>(std::lround(widthF(text, static_cast<float>(size))));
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
    for (uint32_t cp : text::visual(text))  // shaped (Arabic forms) and in display order
        if (const Glyph* g = glyph(cp)) w += g->advance * s;
    return w;
}

bool TrueTypeFont::inkF(std::string_view text, float size, float& top, float& bottom) const {
    if (!texture_ || size <= 0) return false;
    const float s = size / atlasPx_;
    bool any = false;
    for (uint32_t cp : text::visual(text)) {
        const Glyph* g = glyph(cp);
        if (!g || g->w <= 0 || g->h <= 0) continue;
        const float t = g->yoff * s, b = (g->yoff + g->h) * s;
        top = any ? std::min(top, t) : t;
        bottom = any ? std::max(bottom, b) : b;
        any = true;
    }
    return any;
}

void TrueTypeFont::drawF(SDL_Renderer* r, std::string_view text, float x, float y, float size, unsigned argb) const {
    if (!texture_ || size <= 0) return;
    drawOnce(r, text, x, y, size, argb);
}

void TrueTypeFont::drawOnce(SDL_Renderer* r, std::string_view text, float x, float y, float size, unsigned argb) const {
    const float s = size / atlasPx_;
    const float baseline = y + ascent_ * s;
    const std::vector<uint32_t> cps = text::visual(text);  // shaped (Arabic forms) and in display order
    for (uint32_t cp : cps) glyph(cp);                     // rasterise first: a new page gets the colour below too
    auto tint = [&](SDL_Texture* t, unsigned c) {
        SDL_SetTextureColorMod(t, (c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF);
        SDL_SetTextureAlphaMod(t, (c >> 24) & 0xFF);
    };
    // Mip level: atlas texels per drawn device pixel (the kit draws with the renderer scale = the UI scale). 1/2 from 2x
    // shrink, 1/4 from 4x, so linear filtering never skips more than about one texel (thin stems keep their ink).
    float rsx = 1, rsy = 1;
    SDL_RenderGetScale(r, &rsx, &rsy);
    const float shrink = static_cast<float>(atlasPx_) / std::max(0.01f, size * std::max(rsx, rsy));
    const int mip = shrink >= 4.0f && mips_[1] ? 2 : shrink >= 2.0f && mips_[0] ? 1 : 0;
    SDL_Texture* const mainTex = mip == 0 ? texture_ : mips_[mip - 1];
    tint(mainTex, argb);
    for (SDL_Texture* p : pages_) tint(p, argb);
    float pen = x;
    for (uint32_t cp : cps) {
        const Glyph* gp = glyph(cp);
        if (!gp) continue;
        const Glyph& g = *gp;
        if (g.w > 0 && g.h > 0) {
            SDL_Texture* tex = g.page < 0 ? mainTex : pages_[static_cast<size_t>(g.page)];
            const int lv = g.page < 0 ? mip : 0;
            const int page = atlasPx_ <= 32 ? 512 : 1024;  // fallback pages (rasterise): never mipped
            const int tw = g.page < 0 ? atlasW_ : page, th = g.page < 0 ? atlasH_ : page;
            // At a mip level the glyph's cells are the baked ones >> level (they start on multiples of 4), rounded out.
            const int sx0 = static_cast<int>(std::lround(g.u0 * tw)), sy0 = static_cast<int>(std::lround(g.v0 * th));
            SDL_Rect src{sx0 >> lv, sy0 >> lv, ((sx0 + g.w + (1 << lv) - 1) >> lv) - (sx0 >> lv),
                         ((sy0 + g.h + (1 << lv) - 1) >> lv) - (sy0 >> lv)};
            // Main atlas: one transparent texel around the glyph. A thin letter (l, i) drawn small is a quad about one device
            // pixel wide; one that covers no pixel centre is not drawn at all (GPU fill rule; the software renderer rounds it
            // to nothing): "The  anguage" at 720p. The border keeps the quad wide enough; the ink stays where it was.
            const int bd = g.page < 0 ? 1 : 0;
            src.x -= bd;
            src.y -= bd;
            src.w += 2 * bd;
            src.h += 2 * bd;
            // Keep glyph geometry fractional until SDL applies the physical UI scale.
            // Rounding at UI-unit resolution deforms small letters and their spacing.
            // (a mip cell rounded out covers (src << lv) baked texels: the destination grows by the same part, so ink stays put)
            const float cw = static_cast<float>(src.w << lv), ch = static_cast<float>(src.h << lv);
            const float edge = static_cast<float>(bd << lv);  // the border, in baked texels
            const SDL_FRect dst{pen + (g.xoff - edge) * s, baseline + (g.yoff - edge) * s,
                                (lv || bd ? cw : static_cast<float>(g.w)) * s, (lv || bd ? ch : static_cast<float>(g.h)) * s};
            SDL_RenderCopyF(r, tex, &src, &dst);
        }
        pen += g.advance * s;
    }
    tint(mainTex, 0xFFFFFFFFu);
    for (SDL_Texture* p : pages_) tint(p, 0xFFFFFFFFu);
}

}  // namespace mvr
