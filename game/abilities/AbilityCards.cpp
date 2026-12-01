#include "game/abilities/AbilityCards.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <utility>
#include "engine/assets/AbilityFlag.h"

namespace mvr::abilities {

namespace {
ArtDrawer g_art;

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
            for (const ability::Info& a : ability::kAll) all = all && s.animation(a.anim) != nullptr;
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
    if (!tex || !an || an->frames.empty()) return false;
    const size_t n = an->frames.size();
    const int idx = an->frames[std::min(n - 1, static_cast<size_t>(std::max(0.0f, turn) * static_cast<float>(n)))];
    if (idx < 0 || idx >= static_cast<int>(sheet.frames.size())) return false;
    const SpriteFrame& f = sheet.frames[static_cast<size_t>(idx)];
    const Size cell = cartridgeSize();
    SDL_Rect src{f.x, f.y, f.w, f.h};
    const int w = std::max(1, static_cast<int>(std::lround(f.w * scale))), h = std::max(1, static_cast<int>(std::lround(f.h * scale)));
    SDL_Rect dst{x + (static_cast<int>(std::lround(cell.w * uiScale)) - w) / 2, y + (static_cast<int>(std::lround(cell.h * uiScale)) - h) / 2, w, h};
    SDL_RenderCopy(r, tex, &src, &dst);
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
