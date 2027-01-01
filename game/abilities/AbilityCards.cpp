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
// Each frame is cut from the sheet's PNG on the CPU and uploaded as a STATIC texture, cached per (renderer, PNG path, frame rect).
// Anthony (Beta 6): card pictures went blank after a death / respawn while the names still drew; only cards first drawn after
// that still had pictures. The old copies were render-target textures (SDL_TEXTUREACCESS_TARGET) keyed on the sheet's
// SDL_Texture*: Direct3D 9 wipes target textures on every reset (resize, fullscreen, alt-tab: SDL_RENDER_TARGETS_RESET), a
// Direct3D 11 device loss drops every texture (SDL_RENDER_DEVICE_RESET), and a freed sheet's address gets reused by the next
// texture. Now: static textures, keyed on the PNG path, and thrown away on either reset (forgetCardTextures) so they are rebuilt.
std::string sheetPng(const SpriteSheet& sheet) {
    std::string p = sheet.image;
    if (std::filesystem::path(p).extension() != ".png") p += ".png";
    return p;
}
struct FrameKey {
    SDL_Renderer* r; std::string png; int x, y, w, h;
    bool operator<(const FrameKey& o) const { return std::tie(r, png, x, y, w, h) < std::tie(o.r, o.png, o.x, o.y, o.w, o.h); }
};
std::map<FrameKey, SDL_Texture*>& frameCache() { static std::map<FrameKey, SDL_Texture*> m; return m; }
std::map<std::string, SDL_Surface*>& sheetSurfaces() { static std::map<std::string, SDL_Surface*> m; return m; }  // RGBA32, null = unreadable
std::map<std::pair<SDL_Renderer*, int>, SDL_Texture*>& revivalCards() { static std::map<std::pair<SDL_Renderer*, int>, SDL_Texture*> m; return m; }
}  // namespace

void forgetCardTextures() {
    for (auto& [k, t] : frameCache()) if (t) SDL_DestroyTexture(t);
    frameCache().clear();
    for (auto& [k, t] : revivalCards()) if (t) SDL_DestroyTexture(t);
    revivalCards().clear();
}

SDL_Texture* cardFrameTexture(SDL_Renderer* r, SDL_Texture* sheetTex, const SpriteSheet& sheet, const SDL_Rect& src) {
    if (!r || src.w <= 0 || src.h <= 0) return nullptr;
    const std::string png = sheetPng(sheet);
    auto& cache = frameCache();
    auto& surfaces = sheetSurfaces();
    FrameKey k{r, png, src.x, src.y, src.w, src.h};
    if (auto it = cache.find(k); it != cache.end()) return it->second;
    auto sit = surfaces.find(png);
    if (sit == surfaces.end()) {
        SDL_Surface* conv = nullptr;
        if (SDL_Surface* raw = vfs::loadSurface(png)) {
            conv = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_RGBA32, 0);
            SDL_FreeSurface(raw);
        }
        sit = surfaces.emplace(png, conv).first;
    }
    SDL_Surface* full = sit->second;
    SDL_Texture* out = nullptr;
    int tw = 0, th = 0;
    if (sheetTex) SDL_QueryTexture(sheetTex, nullptr, nullptr, &tw, &th);
    // The PNG must be the sheet as drawn (3DS packs store big pictures smaller): otherwise the caller draws from the sheet.
    const bool sameSize = full && (!sheetTex || (full->w == tw && full->h == th));
    if (sameSize && src.x >= 0 && src.y >= 0 && src.x + src.w <= full->w && src.y + src.h <= full->h) {
        if (SDL_Surface* cut = SDL_CreateRGBSurfaceWithFormat(0, src.w, src.h, 32, SDL_PIXELFORMAT_RGBA32)) {
            SDL_SetSurfaceBlendMode(full, SDL_BLENDMODE_NONE);  // copy the pixels as they are, alpha included
            SDL_Rect s = src;
            SDL_BlitSurface(full, &s, cut, nullptr);
            out = SDL_CreateTextureFromSurface(r, cut);
            SDL_FreeSurface(cut);
            if (out) {
                SDL_SetTextureBlendMode(out, SDL_BLENDMODE_BLEND);
                SDL_SetTextureScaleMode(out, SDL_ScaleModeNearest);
            }
        }
    }
    cache.emplace(std::move(k), out);  // null: the caller draws from the sheet
    return out;
}

namespace {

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
        case ability::MagnetStar: case ability::NoSlide: case ability::NoJump: case ability::NoAccel: return CardKind::Rule;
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
                      float scale, float turn, SDL_Rect* drawn) {
    const char* anim = nullptr;
    for (const ability::Info& a : ability::kAll)
        if (a.bit == c.id) anim = a.anim;
    const SpriteAnimation* an = anim ? sheet.animation(anim) : nullptr;
    const char* revivalCard = c.id == ability::SlopeSlide ? "SlopeSlide" : c.id == ability::DoubleJump ? "DoubleJump"
                            : c.id == ability::LongJump ? "LongJump" : c.id == ability::TripleJump ? "TripleJump" : nullptr;
    if ((!an || an->frames.empty()) && revivalCard) {
        // Revival pixel-art cards (34x42, drawn by tools/make_ability_cards.py to sit with AbilityFlag.png), cached per renderer + card.
        auto& cardCache = revivalCards();  // emptied by forgetCardTextures on a render reset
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
            if (drawn) *drawn = dst;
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
    if (drawn) *drawn = dst;
    if (SDL_Texture* own = cardFrameTexture(r, tex, sheet, src)) {  // no neighbour frame to bleed in (green lines)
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
        // No card art (Beta 7 base game: the art comes with MarioCore): our own glyph per move, in the band's colour, so
        // a card still says what it is. Up chevrons = jumps (one per jump), an arrow = long jump, steps = slope slide.
        const Uint8 R = move ? 52 : 232, G = move ? 110 : 140, B = move ? 214 : 28;
        auto chevron = [&](int cy) {  // 12 u wide "^" at row cy
            for (int k = 0; k < 6; ++k) {
                fill(r, box(x, y, 14 + k, cy - k, 2, 2, s), R, G, B);
                fill(r, box(x, y, 24 - k, cy - k, 2, 2, s), R, G, B);
            }
        };
        if (c.id == ability::MagnetStar) {
            for (int u : {10, 24}) {
                fill(r, box(x,y,u,19,6,16,s), R,G,B);
                fill(r, box(x,y,u,18,6,4,s), 56,101,206);
            }
            fill(r, box(x,y,12,34,16,5,s), R,G,B);
        } else if (c.id == ability::NoSlide) {
            for (int i=0; i<18; ++i) {
                fill(r,box(x,y,10+i,19+i,3,3,s),R,G,B);
                fill(r,box(x,y,27-i,19+i,3,3,s),R,G,B);
            }
        } else if (c.id == ability::SwimExpert) {
            for (int row : {22,29,36})
                for (int i=0; i<24; ++i) fill(r,box(x,y,8+i,row+std::abs(4-i%8),2,2,s),R,G,B);
        } else if (c.id == ability::DoubleJump) { chevron(32); chevron(40); }
        else if (c.id == ability::TripleJump) { chevron(28); chevron(35); chevron(42); }
        else if (c.id == ability::LongJump) {
            fill(r, box(x, y, 8, 29, 20, 3, s), R, G, B);  // shaft
            for (int k = 0; k < 6; ++k) fill(r, box(x, y, 26 + k, 25 + k, 2, 11 - 2 * k, s), R, G, B);  // head
        } else if (c.id == ability::SlopeSlide) {
            for (int k = 0; k < 5; ++k) fill(r, box(x, y, 8 + 5 * k, 22 + 4 * k, 5, 24 - 4 * k, s), R, G, B);  // steps down
        } else {
            fill(r, box(x, y, 12, 22, 16, 16, s), R, G, B);  // any other card: a plain block
        }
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
