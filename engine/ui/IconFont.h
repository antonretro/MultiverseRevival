#pragma once
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

struct SDL_Renderer;
struct SDL_Texture;

namespace mvr {

// An icon font (Phosphor, data/ours/Resources/Font) drawn crisply at any UI scale (D16, ours).
// Each icon is rasterised once per device-pixel size and placed on whole device pixels, so a 16 px icon is 16 real
// pixels with no filtering blur. `crisp` turns the anti-aliased edge into 1-bit pixels for the pixel-font look
// (the 3DS at 1 px per unit). Icons are centred on the font's em square, so every icon shares one optical box.
class IconFont {
public:
    ~IconFont();
    // From file bytes (vfs::read: disk or the 3DS pack). Null when the data is not a font.
    static std::unique_ptr<IconFont> load(std::vector<uint8_t> data);
    bool has(uint32_t codepoint) const;
    // Draws `codepoint` centred on (cx, cy) in render units, `px` device pixels tall, with `scale` device pixels per
    // render unit (the renderer's current scale). argb = 0xAARRGGBB.
    void draw(SDL_Renderer* r, uint32_t codepoint, float cx, float cy, int px, float scale, uint32_t argb, bool crisp);
    // Frees the baked textures (the renderer is going away).
    void clear();

private:
    IconFont() = default;
    struct Impl;
    struct Baked {
        SDL_Texture* tex = nullptr;
        int w = 0, h = 0, x0 = 0, y0 = 0;  // bitmap size and top-left offset from the em centre, device pixels
    };
    std::unique_ptr<Impl> impl_;
    std::unordered_map<uint64_t, Baked> cache_;
    SDL_Renderer* owner_ = nullptr;
};

}  // namespace mvr
