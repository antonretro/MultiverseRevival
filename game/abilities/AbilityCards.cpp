#include "game/abilities/AbilityCards.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <map>
#include <tuple>
#include <utility>
#include "engine/assets/AbilityFlag.h"
#include "engine/platform/Vfs.h"

namespace mvr::abilities {

namespace {
ArtDrawer g_art;

// One card frame copied 1:1 into a texture of its own (Anthony, ship 62: "green lines on the ability cards"). Drawn straight from the
// sheet, a scaled card (the 1/k art scale, the kit canvas's fractional render scale, the insert animation) samples the neighbouring
// frame's edge pixels: thin green lines along the borders. A frame that is alone in its texture has no neighbour to bleed in.
// Cached per (sheet texture, frame rect); a render-target copy at scale 1, so the copy itself is exact.
SDL_Texture* isolatedFrame(SDL_Renderer* r, SDL_Texture* sheet, const SDL_Rect& src) {
    struct Key {
        SDL_Renderer* r; SDL_Texture* t; int x, y, w, h;
        bool operator<(const Key& o) const { return std::tie(r, t, x, y, w, h) < std::tie(o.r, o.t, o.x, o.y, o.w, o.h); }
    };
    static std::map<Key, SDL_Texture*> cache;
    const Key k{r, sheet, src.x, src.y, src.w, src.h};
    if (auto it = cache.find(k); it != cache.end()) return it->second;
    SDL_Texture* out = nullptr;
    if (SDL_RenderTargetSupported(r)) out = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, src.w, src.h);
    if (out) {
        SDL_Texture* prevTarget = SDL_GetRenderTarget(r);
        float sx = 1, sy = 1;
        SDL_RenderGetScale(r, &sx, &sy);
        SDL_Rect vp, clip;
        SDL_RenderGetViewport(r, &vp);
        SDL_RenderGetClipRect(r, &clip);
        const SDL_bool clipped = SDL_RenderIsClipEnabled(r);
        SDL_BlendMode sheetBlend = SDL_BLENDMODE_BLEND;
        SDL_GetTextureBlendMode(sheet, &sheetBlend);
        Uint8 am = 255, cr = 255, cg = 255, cb = 255;
        SDL_GetTextureAlphaMod(sheet, &am);
        SDL_GetTextureColorMod(sheet, &cr, &cg, &cb);
        SDL_SetRenderTarget(r, out);
        SDL_RenderSetScale(r, 1, 1);
        SDL_RenderSetViewport(r, nullptr);
        SDL_RenderSetClipRect(r, nullptr);
        SDL_SetRenderDrawColor(r, 0, 0, 0, 0);
        SDL_RenderClear(r);
        SDL_SetTextureBlendMode(sheet, SDL_BLENDMODE_NONE);  // copy the pixels as they are, alpha included
        SDL_SetTextureAlphaMod(sheet, 255);
        SDL_SetTextureColorMod(sheet, 255, 255, 255);
        const SDL_Rect dst{0, 0, src.w, src.h};
        SDL_RenderCopy(r, sheet, &src, &dst);
        SDL_SetTextureBlendMode(sheet, sheetBlend);
        SDL_SetTextureAlphaMod(sheet, am);
        SDL_SetTextureColorMod(sheet, cr, cg, cb);
        SDL_SetRenderTarget(r, prevTarget);
        SDL_RenderSetScale(r, sx, sy);
        SDL_RenderSetViewport(r, &vp);
        SDL_RenderSetClipRect(r, clipped ? &clip : nullptr);
        SDL_SetTextureBlendMode(out, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(out, SDL_ScaleModeNearest);
    }
    cache[k] = out;  // null: no render targets here, the caller draws from the sheet
    return out;
}

SDL_Rect box(int x, int y, float u0, float v0, float uw, float vh, float s) {
    return SDL_Rect{x + static_cast<int>(std::lround(u0 * s)), y + static_cast<int>(std::lround(v0 * s)),
                    std::max(1, static_cast<int>(std::lround(uw * s))), std::max(1, static_cast<int>(std::lround(vh * s)))};
}
void fill(SDL_Renderer* r, const SDL_Rect& b, Uint8 R, Uint8 G, Uint8 B, Uint8 A = 255) {
    SDL_SetRenderDrawBlendMode(r, A == 255 ? SDL_BLENDMODE_NONE : SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, R, G, B, A);
    SDL_RenderFillRect(r, &b);
}
}  // namespace

CardKind kindOf(int bit) {
    switch (bit) {
        case ability::ItemBox: case ability::GetItemByShell: case ability::HealthPoint:
        case ability::NoJump: case ability::NoAccel: return CardKind::Rule;
        default: return CardKind::Movement;
    }
}

std::vector<Card> cardsForFlags(int flags) {
    std::vector<Card> out;
    for (CardKind k : {CardKind::Movement, CardKind::Rule})
        for (const ability::Info& a : ability::kAll)
            if (ability::has(flags, a.bit) && kindOf(a.bit) == k) out.push_back({a.bit, k, a.label});
    return out;
}

std::vector<Card> stageCards(const Level& level) {
    return cardsForFlags(ability::read(level.raw).value_or(ability::defaultFlags(false)));
}

bool loadImprovedSheet(const std::vector<std::string>& dataDirs, SpriteSheet& out) {
    for (const std::string& d : dataDirs) {
        try {
            const std::filesystem::path dir = std::filesystem::path(d) / "Resources" / "Sprite";
            SpriteSheet s = loadSprite(dir.string(), "AbilityFlag");
            s.image = (dir / s.image).generic_string();  // absolute, so the texture cache finds THIS folder's PNG, not the first one's
            bool all = !s.frames.empty();
            for (const ability::Info& a : ability::kAll)
                if (a.bit <= ability::SuperJump) all = all && s.animation(a.anim) != nullptr;
            if (all) { out = std::move(s); return true; }
        } catch (...) {}
    }
    return false;
}

Size cartridgeSize() { return {40, 52}; }

bool drawImprovedCard(SDL_Renderer* r, SDL_Texture* tex, const SpriteSheet& sheet, const Card& c, int x, int y, float uiScale,
                      float scale, float turn) {
    const char* anim = nullptr;
    for (const ability::Info& a : ability::kAll)
        if (a.bit == c.id) anim = a.anim;
    const SpriteAnimation* an = anim ? sheet.animation(anim) : nullptr;
    const char* revivalCard = c.id == ability::SlopeSlide ? "SlopeSlide" : c.id == ability::DoubleJump ? "DoubleJump"
                            : c.id == ability::LongJump ? "LongJump" : c.id == ability::TripleJump ? "TripleJump" : nullptr;
    if ((!an || an->frames.empty()) && revivalCard) {
        // Revival pixel-art cards (34x42, drawn by tools/make_ability_cards.py to sit with AbilityFlag.png), cached per renderer + card.
        static std::map<std::pair<SDL_Renderer*, int>, SDL_Texture*> cardCache;
        SDL_Texture* stex = nullptr;
        if (auto it = cardCache.find({r, c.id}); it != cardCache.end()) {
            stex = it->second;
        } else {
            const std::string file = std::string("AbilityCard") + revivalCard + ".png";
            std::vector<std::filesystem::path> tries;
            if (char* base = SDL_GetBasePath()) {
                tries.push_back(std::filesystem::path(base) / "Ours" / "Resources" / "Sprite" / file);
                tries.push_back(std::filesystem::path(base) / ".." / "data" / "ours" / "Resources" / "Sprite" / file);
                SDL_free(base);
            }
            tries.push_back(std::filesystem::path("data") / "ours" / "Resources" / "Sprite" / file);
            for (const auto& p : tries) {
                if (SDL_Surface* s = vfs::loadSurface(p.string())) {
                    stex = SDL_CreateTextureFromSurface(r, s);
                    SDL_FreeSurface(s);
                    if (stex) {
                        SDL_SetTextureBlendMode(stex, SDL_BLENDMODE_BLEND);
                        SDL_SetTextureScaleMode(stex, SDL_ScaleModeNearest);
                        break;
                    }
                }
            }
            cardCache[{r, c.id}] = stex;
        }
        if (stex) {
            int tw = 34, th = 42;
            SDL_QueryTexture(stex, nullptr, nullptr, &tw, &th);
            const Size cell = cartridgeSize();
            const int w = std::max(1, static_cast<int>(std::lround(tw * scale)));
            const int h = std::max(1, static_cast<int>(std::lround(th * scale)));
            SDL_Rect dst{x + (static_cast<int>(std::lround(cell.w * uiScale)) - w) / 2,
                         y + (static_cast<int>(std::lround(cell.h * uiScale)) - h) / 2, w, h};
            Uint8 am = 255;
            if (tex) SDL_GetTextureAlphaMod(tex, &am);
            SDL_SetTextureAlphaMod(stex, am);
            SDL_RenderCopy(r, stex, nullptr, &dst);
            return true;
        }
    }
    if (!tex || !an || an->frames.empty()) return false;
    const size_t n = an->frames.size();
    const int idx = an->frames[std::min(n - 1, static_cast<size_t>(std::max(0.0f, turn) * static_cast<float>(n)))];
    if (idx < 0 || idx >= static_cast<int>(sheet.frames.size())) return false;
    const SpriteFrame& f = sheet.frames[static_cast<size_t>(idx)];
    const Size cell = cartridgeSize();
    SDL_Rect src{f.x, f.y, f.w, f.h};
    const int w = std::max(1, static_cast<int>(std::lround(f.w * scale))), h = std::max(1, static_cast<int>(std::lround(f.h * scale)));
    SDL_Rect dst{x + (static_cast<int>(std::lround(cell.w * uiScale)) - w) / 2, y + (static_cast<int>(std::lround(cell.h * uiScale)) - h) / 2, w, h};
    if (SDL_Texture* own = isolatedFrame(r, tex, src)) {  // no neighbour frame to bleed in (green lines)
        Uint8 am = 255;
        SDL_GetTextureAlphaMod(tex, &am);  // the caller's fade (insert animation) is set on the sheet
        SDL_SetTextureAlphaMod(own, am);
        SDL_ScaleMode sm = SDL_ScaleModeNearest;
        SDL_GetTextureScaleMode(tex, &sm);
        SDL_SetTextureScaleMode(own, sm);
        SDL_RenderCopy(r, own, nullptr, &dst);
    } else {
        SDL_RenderCopy(r, tex, &src, &dst);
    }
    return true;
}

void setArtDrawer(ArtDrawer fn) { g_art = std::move(fn); }

void drawCartridge(SDL_Renderer* r, const Card& c, int x, int y, float s) {
    const bool move = c.kind == CardKind::Movement;
    fill(r, box(x, y, 0, 0, 40, 52, s), 0, 0, 0);                                    // 1 u black outline
    fill(r, box(x, y, 1, 1, 38, 50, s), 236, 232, 220);                              // card face
    fill(r, box(x, y, 1, 1, 38, 2, s), 255, 255, 255);                               // 2 u light bevel (top)
    fill(r, box(x, y, 1, 1, 2, 50, s), 255, 255, 255);                               // (left)
    if (move) fill(r, box(x, y, 1, 1, 38, 8, s), 52, 110, 214);                      // 8 u header band: blue = movement
    else fill(r, box(x, y, 1, 1, 38, 8, s), 232, 140, 28);                           // orange = rule
    // Header glyph: a small run chevron (movement) or a "!" bar + dot (rule), in white.
    if (move) {
        fill(r, box(x, y, 4, 3, 6, 2, s), 255, 255, 255);
        fill(r, box(x, y, 8, 5, 6, 2, s), 255, 255, 255);
    } else {
        fill(r, box(x, y, 6, 2, 2, 4, s), 255, 255, 255);
        fill(r, box(x, y, 6, 7, 2, 1, s), 255, 255, 255);
    }
    const SDL_Rect art = box(x, y, 2, 12, 36, 36, s);
    if (g_art) g_art(r, c.id, art);
    else {
        const SDL_Rect g = box(x, y, 12, 22, 16, 16, s);  // placeholder glyph: a plain diamond-ish block in the band's colour
        if (move) fill(r, g, 52, 110, 214); else fill(r, g, 232, 140, 28);
    }
}

void drawEmptySlot(SDL_Renderer* r, int x, int y, float s) {
    fill(r, box(x, y, 0, 0, 40, 52, s), 20, 20, 28, 200);
    fill(r, box(x, y, 1, 1, 38, 50, s), 40, 42, 56, 200);
    for (int i = 0; i < 38; i += 4) {  // dashed top and bottom edge
        fill(r, box(x, y, 1 + i, 1, 2, 1, s), 96, 100, 120, 220);
        fill(r, box(x, y, 1 + i, 50, 2, 1, s), 96, 100, 120, 220);
    }
}

}  // namespace mvr::abilities
