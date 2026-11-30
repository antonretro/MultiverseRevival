// Options > LIVE PREVIEW (ours): the real game in the preview box. See OptionsPreview.h.
#include "game/ui/OptionsPreview.h"
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include "engine/platform/Screen.h"
#include "game/states/LevelViewer.h"
#include "game/states/MenuScreens.h"

namespace mvr {

void drawOptionsPreview(SDL_Renderer* r, SDL_Texture* wt, LevelViewer& viewer, const SDL_Rect& box, int item) {
    if (!wt || box.w <= 0 || box.h <= 0) return;
    const ScreenLayout& s = screenLayout();
    int tw = 0, th = 0;
    SDL_QueryTexture(wt, nullptr, nullptr, &tw, &th);
    const double texPerWorld = s.worldW > 0 ? static_cast<double>(tw) / s.worldW : 1.0;
    SDL_RenderSetViewport(r, nullptr);
    SDL_RenderSetScale(r, 1, 1);
    SDL_RenderSetClipRect(r, &box);
    using O = OptionsScreen;
    const bool whole = item == O::kZoom || item == O::kView || item == O::kFullscreen;
    int m = std::max(1, static_cast<int>(std::lround(box.h / 170.0)));  // screen pixels per game pixel
    if (item == O::kPixelPerfect || item == O::kHdTextures) m = std::max(2, m * 2);
    SDL_Rect src{0, 0, tw, th}, dst = box;
    if (whole) {  // the whole view, fitted (its shape follows View / Window size)
        const double k = std::min(static_cast<double>(box.w) / tw, static_cast<double>(box.h) / th);
        dst.w = static_cast<int>(tw * k);
        dst.h = static_cast<int>(th * k);
        dst.x = box.x + (box.w - dst.w) / 2;
        dst.y = box.y + (box.h - dst.h) / 2;
        m = std::max(1, static_cast<int>(k * texPerWorld));
    } else {  // a crop round the middle of the view, near the ground
        const int regW = std::min(s.worldW, box.w / m), regH = std::min(s.worldH, box.h / m);
        // Centred on the player when they are in view (the zoomed Pixel grid crop then shows Mario's pixels), else the
        // middle of the view.
        const double px = viewer.playerX() + 8 - viewer.cameraX(), py = viewer.playerY() + 8 - viewer.cameraY();
        const bool onScreen = px >= 0 && py >= 0 && px < s.worldW && py < s.worldH;
        const int rx = onScreen ? std::clamp(static_cast<int>(px) - regW / 2, 0, s.worldW - regW) : (s.worldW - regW) / 2;
        const int ry = onScreen ? std::clamp(static_cast<int>(py) - regH / 2, 0, s.worldH - regH)
                                : (s.worldH - regH) / 2;
        src = {static_cast<int>(rx * texPerWorld), static_cast<int>(ry * texPerWorld), static_cast<int>(regW * texPerWorld),
               static_cast<int>(regH * texPerWorld)};
        dst = {box.x + (box.w - regW * m) / 2, box.y + (box.h - regH * m) / 2, regW * m, regH * m};
    }
    SDL_RenderCopy(r, wt, &src, &dst);
    if (item != O::kPixelPerfect && item != O::kHdTextures) {
        // HUD: as big against the game as in play (UI scale / world scale), anchored to the box's top-left.
        SDL_RenderSetClipRect(r, nullptr);  // the clip rect is relative to the viewport set below
        const double ws = s.pixelPerfect ? std::max(1, s.worldScale) : std::max(1.0, s.viewScale);
        const float hs = static_cast<float>(std::max(0.5, m * s.uiScale / ws));
        SDL_RenderSetViewport(r, &dst);
        SDL_RenderSetScale(r, hs, hs);
        viewer.renderHudPreview(static_cast<int>(dst.w / hs));
        SDL_RenderSetScale(r, 1, 1);
        SDL_RenderSetViewport(r, nullptr);
    }
    SDL_RenderSetClipRect(r, nullptr);
    }

}  // namespace mvr
