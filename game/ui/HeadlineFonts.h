#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>
#include "engine/ui/Kit.h"

struct SDL_Renderer;

namespace mvr {

class StyleCatalog;
class TextureCache;

// Each theme's own letter font for the in-game headlines (Anthony, 2026-12-01: headers "in each theme's own font";
// kit::headline). A style's font is <style folder>/Sprite/Font.png in the Demo 2.1 Font.png layout (128 x 128, a 16 x 16
// grid of 8 x 8 white cells by character code; extracted from his ROMs by the HUD session). select() hands the kit the
// style's font, then its BaseTheme's; characters neither has fall back to the Demo font (kit side, per cell).
// Fonts load once per file and stay for the run.
class HeadlineFonts {
public:
    ~HeadlineFonts();
    // Call once per frame (cheap when the style has not changed).
    void select(SDL_Renderer* r, const StyleCatalog& catalog, const std::vector<std::string>& roots, const std::string& style);

private:
    struct Loaded {
        std::unique_ptr<TextureCache> tex;
        BitmapFont font;
        std::array<bool, 256> has{};
        std::array<uint8_t, 256> inkTop{}, inkBottom{};  // per cell: first inked row, one past the last (0..8)
        bool ok = false;
    };
    const Loaded* load(SDL_Renderer* r, const std::string& spriteDir);  // nullptr: no Font.png there

    std::map<std::string, Loaded> fonts_;  // by Sprite folder
    std::string current_ = "\x01";         // the style the chain was made for
};

}  // namespace mvr
