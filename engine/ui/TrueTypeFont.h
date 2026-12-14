#pragma once
#include <array>
#include <cstdint>
#include <unordered_map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>
#include <SDL.h>

namespace mvr {

// Editor / desktop UI text: a real TrueType face rasterised once into a white alpha atlas and drawn at any UI size.
// The game's BitmapFont stays for the in-game HUD and the Classic ribbon; the modern editor uses this so labels are
// smooth (anti-aliased) instead of the pixel font. Falls back to nothing when no font file is found (callers should
// then keep using UiSkin::text).
class TrueTypeFont {
public:
    ~TrueTypeFont();
    // Tries each file in order. atlasPx is the baked size (larger than the drawn size = crisp at high UI scales).
    static std::unique_ptr<TrueTypeFont> load(SDL_Renderer* r, const std::vector<std::string>& files, int atlasPx = 40);
    bool valid() const { return texture_ != nullptr; }

    int width(std::string_view text, int size) const;
    int lineHeight(int size) const { return static_cast<int>((ascent_ - descent_ + lineGap_) * size / atlasPx_ + 0.5f); }
    // (x, y) is the top-left of the line box (the atlas ascent is added to find the baseline).
    void draw(SDL_Renderer* r, std::string_view text, int x, int y, int size, unsigned argb, bool shadow = false) const;
    // Fractional versions for the UI kit (engine/ui/Kit.h), which lays out in design units at any scale.
    float widthF(std::string_view text, float size) const;
    float lineHeightF(float size) const { return (ascent_ - descent_ + lineGap_) * size / atlasPx_; }
    // Pixel height for a CSS-style em size: em * this (Segoe UI ~1.33).
    float emToHeight() const { return emToHeight_; }
    float ascentF(float size) const { return ascent_ * size / atlasPx_; }
    // The ink (drawn pixels) of `text` at `size`, from the baseline: top is negative (above it), bottom positive below it.
    // False when nothing in it has pixels (spaces, an empty string).
    bool inkF(std::string_view text, float size, float& top, float& bottom) const;
    void drawF(SDL_Renderer* r, std::string_view text, float x, float y, float size, unsigned argb) const;

    // World languages (ours): characters this face lacks come from fallback faces, rasterised on first use into extra
    // atlas pages and kept. `files` are tried in order, each "path" or "path#index" for a face inside a .ttc collection
    // (Noto Sans CJK: 0 JP, 1 KR, 2 SC, 3 TC). Set 0 is for regular text, set 1 for bold; every font drops its cached
    // fallback glyphs when the sets change (a language switch picks the CJK face).
    static void setFallbacks(int set, const std::vector<std::string>& files);
    // True when some face (own or fallback) has the character.
    bool hasGlyph(uint32_t cp) const { return glyph(cp) != nullptr; }
    void setBold(bool b) { bold_ = b; }
    struct Face;  // a loaded font file (stb_truetype); defined in TrueTypeFont.cpp

private:
    struct Glyph {
        float u0 = 0, v0 = 0, u1 = 0, v1 = 0;
        int xoff = 0, yoff = 0, w = 0, h = 0, advance = 0;
        bool baked = false;
        int page = -1;  // -1: the main atlas; else a fallback page
    };
    void drawOnce(SDL_Renderer* r, std::string_view text, float x, float y, float size, unsigned argb) const;
    // The glyph for a codepoint, or nullptr when no face has it (rasterised on first use if it is not baked).
    const Glyph* glyph(uint32_t cp) const;
    const Glyph* rasterise(uint32_t cp) const;

    SDL_Renderer* renderer_ = nullptr;
    std::shared_ptr<Face> face_;  // the main face, kept for characters outside the baked set
    bool bold_ = false;
    mutable std::unordered_map<uint32_t, Glyph> dynamic_;  // rasterised on demand (fallback faces, rare own glyphs)
    mutable std::vector<SDL_Texture*> pages_;
    mutable int penX_ = 1, penY_ = 1, rowH_ = 0;
    mutable unsigned cacheGen_ = 0;
    SDL_Texture* texture_ = nullptr;
    // The baked atlas at 1/2 and 1/4 size (same layout, 2x2 coverage averages): SDL2 has no mipmaps, and linear filtering of
    // the 56 px atlas drawn ~8 px tall reads only 2x2 of every ~7x7 texels, so thin stems (l, t, i) vanished ("The who e
    // game", Options preview caption, b65 review). drawOnce picks the level nearest the drawn pixel size. Desktop atlases only.
    SDL_Texture* mips_[2] = {nullptr, nullptr};
    int atlasW_ = 0, atlasH_ = 0, atlasPx_ = 40;
    float emToHeight_ = 1.33f, scale_ = 1, ascent_ = 0, descent_ = 0, lineGap_ = 0;
    // Baked: ASCII 32-126, Latin-1 (U+00A0-00FF) and Latin Extended-A (U+0100-017F) by index, so names with
    // accents (Café, Señor, Über) and the (c) / (tm) signs draw; plus a few typographic marks in extra_.
    static constexpr uint32_t kDirect = 0x180;
    std::array<Glyph, kDirect> glyphs_{};
    std::unordered_map<uint32_t, Glyph> extra_;
};

}  // namespace mvr
