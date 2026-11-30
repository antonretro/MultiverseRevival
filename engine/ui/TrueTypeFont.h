#pragma once
#include <array>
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
    void drawF(SDL_Renderer* r, std::string_view text, float x, float y, float size, unsigned argb) const;

private:
    struct Glyph {
        float u0 = 0, v0 = 0, u1 = 0, v1 = 0;
        int xoff = 0, yoff = 0, w = 0, h = 0, advance = 0;
    };
    void drawOnce(SDL_Renderer* r, std::string_view text, float x, float y, float size, unsigned argb) const;

    SDL_Texture* texture_ = nullptr;
    int atlasW_ = 0, atlasH_ = 0, atlasPx_ = 40;
    float emToHeight_ = 1.33f, scale_ = 1, ascent_ = 0, descent_ = 0, lineGap_ = 0;
    std::array<Glyph, 128> glyphs_{};
};

}  // namespace mvr
