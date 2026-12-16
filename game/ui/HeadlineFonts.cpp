#include "game/ui/HeadlineFonts.h"
#include <SDL.h>
#include <algorithm>
#include <filesystem>
#include "engine/assets/StyleCatalog.h"
#include "engine/assets/Theme.h"
#include "engine/platform/Vfs.h"
#include "engine/render/TextureCache.h"

namespace mvr {

namespace fs = std::filesystem;

HeadlineFonts::~HeadlineFonts() = default;

const HeadlineFonts::Loaded* HeadlineFonts::load(SDL_Renderer* r, const std::string& spriteDir) {
    auto it = fonts_.find(spriteDir);
    if (it == fonts_.end()) {
        Loaded l;
        const fs::path png = fs::path(spriteDir) / "Font.png";
        if (vfs::exists(png))
            if (SDL_Surface* raw = vfs::loadSurface(png)) {
                if (SDL_Surface* s = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_RGBA32, 0)) {
                    // Which 8 x 8 cells have any pixel: an empty cell falls back to the Demo font (kit::headline).
                    SDL_LockSurface(s);
                    const auto* px = static_cast<const Uint8*>(s->pixels);
                    for (int code = 0; code < 256; ++code) {
                        const int cx = (code % 16) * 8, cy = (code / 16) * 8;
                        bool any = false;
                        int top = 8, bottom = 0;  // the inked rows, for centring the letters (kit::headline)
                        for (int y = cy; y < cy + 8 && y < s->h; ++y) {
                            bool row = false;
                            for (int x = cx; x < cx + 8 && x < s->w && !row; ++x) row = px[y * s->pitch + x * 4 + 3] != 0;
                            if (row) { top = std::min(top, y - cy); bottom = y - cy + 1; any = true; }
                        }
                        l.has[static_cast<size_t>(code)] = any && code != ' ';
                        if (any) {
                            l.inkTop[static_cast<size_t>(code)] = static_cast<uint8_t>(top);
                            l.inkBottom[static_cast<size_t>(code)] = static_cast<uint8_t>(bottom);
                        }
                    }
                    SDL_UnlockSurface(s);
                    SDL_FreeSurface(s);
                    l.tex = std::make_unique<TextureCache>(r);
                    l.tex->setSearchPaths({spriteDir});
                    l.font = BitmapFont::fixedGrid("Font");
                    l.ok = true;
                }
                SDL_FreeSurface(raw);
            }
        it = fonts_.emplace(spriteDir, std::move(l)).first;
    }
    return it->second.ok ? &it->second : nullptr;
}

void HeadlineFonts::select(SDL_Renderer* r, const StyleCatalog& catalog, const std::vector<std::string>& roots,
                           const std::string& style) {
    if (style == current_) return;
    current_ = style;
    std::vector<kit::HeadlineFont> chain;
    auto add = [&](const std::string& st) {
        if (st.empty()) return;
        for (const fs::path& dir : StyleCatalog::styleFolders(roots, st))
            if (const Loaded* l = load(r, (dir / "Sprite").string())) {
                chain.push_back({&l->font, l->tex.get(), l->has, l->inkTop, l->inkBottom});
                return;  // the newest folder that has one
            }
    };
    add(style);
    const auto& raw = catalog.settings(style).raw();
    if (raw.is_object()) {
        const std::string base = catalog.settings(style).rawValue("BaseTheme", std::string());  // a non-string: none (A-86)
        if (base != style) add(base);
    }
    kit::setHeadlineFonts(std::move(chain));
}

}  // namespace mvr
