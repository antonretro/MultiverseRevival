// The running-Mario loading bar (see RunBar.h).
#include "game/ui/RunBar.h"
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <exception>
#include "engine/assets/Sprite.h"
#include "engine/render/TextureCache.h"

namespace mvr::runbar {

Runner::Runner() = default;
Runner::~Runner() = default;
Runner::Runner(Runner&&) noexcept = default;
Runner& Runner::operator=(Runner&&) noexcept = default;

Runner load(TextureCache& tex, const std::string& spriteDir) {
    Runner out;
    try {  // the shared SMB MarioSmall sheet; any frame index out of range = no Mario, never a stand-in
        auto sheet = std::make_unique<SpriteSheet>(loadSprite(spriteDir, "MarioSmall"));
        const SpriteAnimation* run = sheet->animation("Run");
        bool ok = run && !run->frames.empty();
        if (ok)
            for (int f : run->frames) ok = ok && f >= 0 && f < static_cast<int>(sheet->frames.size());
        SDL_Texture* t = ok ? tex.get(sheet->image.empty() ? std::string("MarioSmall") : sheet->image) : nullptr;
        if (t) {
            SDL_SetTextureScaleMode(t, SDL_ScaleModeNearest);  // sharp pixels at any whole scale
            out.sheet = std::move(sheet);
            out.tex = t;
        }
    } catch (const std::exception&) {
        out = Runner{};
    }
    return out;
}

void draw(SDL_Renderer* r, const kit::FRect& bar, float progress, float runSec, const Runner& mario, kit::Argb area) {
    const kit::Canvas cv = kit::canvas();
    const float cs = std::max(0.01f, cv.scale);
    // Whole device pixels for the box, so the pill's ends and Mario's feet line up on every UI scale.
    auto snap = [cs](float v) { return std::round(v * cs) / cs; };
    const kit::FRect track{snap(bar.x), snap(bar.y), snap(bar.w), snap(bar.h)};
    const float rad = track.h / 2;
    // The groove: a soft light pill (no dark bar, no frame), so the empty part reads on any backdrop.
    kit::roundFill(r, track, rad, kit::argb(0xFFFFFF, 0x48));
    const float pad = std::max(1.0f, std::round(track.h * 0.18f * cs) / cs);
    const kit::FRect inner{track.x + pad, track.y + pad, track.w - 2 * pad, track.h - 2 * pad};
    const bool unknown = progress < 0;
    const float p = unknown ? 1.0f : std::clamp(progress, 0.0f, 1.0f);
    // The fill: the PRESS ANY KEY pill (area colour + slow darker diagonal stripes, all four corners round). A fill narrower
    // than its own height is drawn at that height (a round dot), so the very start is a pill too, not a sliver.
    const float fillW = inner.w * p;
    if (p > 0) {
        const float w = std::max(inner.h, snap(fillW));
        kit::stripedHeader(r, {inner.x, inner.y, std::min(inner.w, w), inner.h}, area, inner.h / 2, inner.h / 2);
    }
    if (!mario.ok()) return;
    const SpriteAnimation* run = mario.sheet->animation("Run");
    if (!run || run->frames.empty()) return;
    const int delay = run->delay > 0 ? run->delay : 4;  // ticks per frame; the sheet gives none here [I]
    const int idx = static_cast<int>(std::max(0.0f, runSec) * 60.0f / static_cast<float>(delay)) % static_cast<int>(run->frames.size());
    const SpriteFrame& f = mario.sheet->frames[static_cast<size_t>(run->frames[static_cast<size_t>(idx)])];
    // Whole device pixels per sprite pixel (crisp): the largest whole number at or under one unit per sprite pixel.
    const float k = std::max(1.0f, std::floor(cs + 0.01f));
    const float half = f.w * k / cs / 2;
    float footX;
    if (unknown) {
        // Progress unknown: he runs across the bar left to right, then starts again (about 2.5 s a lap).
        const float lap = std::fmod(std::max(0.0f, runSec) / 2.5f, 1.0f);
        footX = track.x + half + (track.w - 2 * half) * lap;
    } else {
        // At the fill edge, a little behind its round end, as if he pushes it along.
        footX = std::clamp(inner.x + std::max(inner.h, fillW) - inner.h * 0.5f, track.x + half, track.r() - half);
    }
    // Feet ON the pill's top edge (one sprite pixel sunk into it, so he stands on it instead of hovering above it).
    const float feetY = track.y + k / cs;
    const float dx = std::round(footX * cs - f.ox * k), dy = std::round(feetY * cs - f.oy * k);
    const SDL_Rect src{f.x, f.y, f.w, f.h};
    const SDL_FRect dst{dx / cs, dy / cs, f.w * k / cs, f.h * k / cs};
    SDL_RenderCopyF(r, mario.tex, &src, &dst);
}

}  // namespace mvr::runbar
