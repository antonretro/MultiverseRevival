#include "engine/ui/IconFont.h"
#include <SDL.h>
#include <cmath>
#include "engine/third_party/stb_truetype.h"

namespace mvr {

struct IconFont::Impl {
    std::vector<uint8_t> data;
    stbtt_fontinfo info{};
    int ascent = 0, descent = 0;
};

IconFont::~IconFont() { clear(); }

void IconFont::clear() {
    for (auto& [k, b] : cache_)
        if (b.tex) SDL_DestroyTexture(b.tex);
    cache_.clear();
}

std::unique_ptr<IconFont> IconFont::load(std::vector<uint8_t> data) {
    if (data.size() < 1024) return nullptr;
    auto f = std::unique_ptr<IconFont>(new IconFont());
    f->impl_ = std::make_unique<Impl>();
    f->impl_->data = std::move(data);
    const unsigned char* d = f->impl_->data.data();
    const int offset = stbtt_GetFontOffsetForIndex(d, 0);
    if (offset < 0 || !stbtt_InitFont(&f->impl_->info, d, offset)) return nullptr;
    int gap = 0;
    stbtt_GetFontVMetrics(&f->impl_->info, &f->impl_->ascent, &f->impl_->descent, &gap);
    return f;
}

bool IconFont::has(uint32_t cp) const { return impl_ && stbtt_FindGlyphIndex(&impl_->info, static_cast<int>(cp)) != 0; }

void IconFont::draw(SDL_Renderer* r, uint32_t cp, float cx, float cy, int px, float scale, uint32_t argb, bool crisp) {
    if (!impl_ || px <= 0 || (argb >> 24) == 0) return;
    if (owner_ != r) { clear(); owner_ = r; }
    const uint64_t key = (static_cast<uint64_t>(cp) << 20) | (static_cast<uint64_t>(px) << 1) | (crisp ? 1u : 0u);
    auto it = cache_.find(key);
    if (it == cache_.end()) {
        Baked b;
        const stbtt_fontinfo& info = impl_->info;
        const float s = stbtt_ScaleForMappingEmToPixels(&info, static_cast<float>(px));
        int x0 = 0, y0 = 0, x1 = 0, y1 = 0, adv = 0, lsb = 0;
        stbtt_GetCodepointBitmapBox(&info, static_cast<int>(cp), s, s, &x0, &y0, &x1, &y1);
        stbtt_GetCodepointHMetrics(&info, static_cast<int>(cp), &adv, &lsb);
        b.w = x1 - x0;
        b.h = y1 - y0;
        // The em square's centre: half the advance across, halfway between ascent and descent (y down from the
        // baseline). Offsets are rounded so the bitmap lands on whole pixels.
        const float emCx = adv * s / 2, emCy = -(impl_->ascent + impl_->descent) * s / 2;
        b.x0 = static_cast<int>(std::lround(x0 - emCx));
        b.y0 = static_cast<int>(std::lround(y0 - emCy));
        if (b.w > 0 && b.h > 0) {
            std::vector<unsigned char> mono(static_cast<size_t>(b.w) * b.h);
            stbtt_MakeCodepointBitmap(&info, mono.data(), b.w, b.h, b.w, s, s, static_cast<int>(cp));
            std::vector<uint32_t> pixels(mono.size());
            for (size_t i = 0; i < mono.size(); ++i) {
                uint32_t a = mono[i];
                if (crisp) a = a >= 112 ? 255 : 0;  // 1-bit edge for the pixel look
                pixels[i] = (a << 24) | 0xFFFFFF;
            }
            b.tex = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, b.w, b.h);
            if (b.tex) {
                SDL_UpdateTexture(b.tex, nullptr, pixels.data(), b.w * 4);
                SDL_SetTextureBlendMode(b.tex, SDL_BLENDMODE_BLEND);
                SDL_SetTextureScaleMode(b.tex, SDL_ScaleModeNearest);
            }
        }
        it = cache_.emplace(key, b).first;
    }
    const Baked& b = it->second;
    if (!b.tex) return;
    // Whole device pixels: the em centre rounded, then the integer offset.
    const float dx = std::round(cx * scale) + b.x0, dy = std::round(cy * scale) + b.y0;
    SDL_SetTextureColorMod(b.tex, (argb >> 16) & 0xFF, (argb >> 8) & 0xFF, argb & 0xFF);
    SDL_SetTextureAlphaMod(b.tex, (argb >> 24) & 0xFF);
    const SDL_FRect dst{dx / scale, dy / scale, b.w / scale, b.h / scale};
    SDL_RenderCopyF(r, b.tex, nullptr, &dst);
}

}  // namespace mvr
