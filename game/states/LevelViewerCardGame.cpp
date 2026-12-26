// A character's card game (game/objects/PictureMatch.h): the stage waits while the three rows run.
#include <SDL.h>
#include <algorithm>

#include "engine/audio/Audio.h"
#include "engine/platform/Screen.h"
#include "engine/render/TextureCache.h"
#include "game/states/LevelViewer.h"

namespace mvr {

void LevelViewer::startCardGame(float x) {
    if (!textures_->get("MiniGame1")) return;  // a data set without the pictures: he only talks
    cardGame_.start(static_cast<uint32_t>(stageTick_) * 2654435761u ^ static_cast<uint32_t>(static_cast<int>(x)) * 40503u);
}

void LevelViewer::tickCardGame() {
    player_.slide(0.0f);
    switch (cardGame_.tick(input_.jump)) {
        case PictureMatch::Event::RowStopped: playSE("LineUpStop"); break;
        case PictureMatch::Event::Won:
            lives_ += cardGame_.lives();
            cc_.oneUps += cardGame_.lives();
            playSE("1UP");
            break;
        case PictureMatch::Event::Lost: playSE("NotCorrect"); break;
        case PictureMatch::Event::Closed: swallowJump_ = true; break;  // the press that closes it is no jump
        default: break;
    }
}

void LevelViewer::drawCardGame() {
    if (!cardGame_.on() || !playing_) return;
    SDL_Texture* tex = textures_->get("MiniGame1");
    if (!tex) return;
    using G = PictureMatch;
    const ScreenLayout& s = screenLayout();
    const float open = cardGame_.open();
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, static_cast<Uint8>(150 * open));
    const SDL_Rect all{-2, -2, s.worldW + 4, s.worldH + 4};
    SDL_RenderFillRect(renderer_, &all);
    const int px = (s.worldW - G::kPanelW) / 2;
    const int y1 = (s.worldH - G::kPanelH) / 2;
    const int py = y1 - static_cast<int>((1.0f - open) * static_cast<float>(y1 + G::kPanelH));  // it comes down from the top
    const auto part = [&](SDL_Rect from, SDL_Rect to) { SDL_RenderCopy(renderer_, tex, &from, &to); };
    part({0, 0, G::kPanelW, G::kPanelH}, {px, py, G::kPanelW, G::kPanelH});
    // The nine thirds in MiniGame1.png: [row][Mushroom, Flower, Star], and where a third's middle is.
    static constexpr int kSrc[3][3][3] = {{{4, 92, 44}, {104, 200, 48}, {208, 304, 48}},       // x0, x1, middle
                                          {{0, 96, 48}, {104, 200, 48}, {209, 303, 47}},
                                          {{20, 76, 28}, {110, 193, 41}, {215, 296, 40}}};
    static constexpr int kSrcY[3] = {289, 329, 383};
    const int left = px + G::kEdge, right = px + G::kPanelW - G::kEdge;
    for (int row = 0; row < 3; ++row)
        for (int pic = 0; pic < 3; ++pic) {
            const int* c = kSrc[row][pic];
            int sx = c[0], w = c[1] - c[0], x = px + G::kPanelW / 2 + cardGame_.offset(row, pic) - c[2];
            if (x < left) { sx += left - x; w -= left - x; x = left; }  // cut at the panel's border
            w = std::min(w, right - x);
            if (w > 0) part({sx, kSrcY[row], w, G::kRowH[static_cast<size_t>(row)]},
                            {x, py + G::kRowTop[static_cast<size_t>(row)], w, G::kRowH[static_cast<size_t>(row)]});
        }
    if (cardGame_.judged() && cardGame_.lives() > 0) {  // the sheet's own "2UP" ... "5UP", twice the size
        const int lift = 2 * ((static_cast<int>(tick_) / 8) % 2);
        const int tx = s.worldW / 2 - 22, ty = py + G::kPanelH - 24 - lift;
        SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 255);
        const SDL_Rect box{tx - 5, ty - 4, 54, 22};
        SDL_RenderFillRect(renderer_, &box);
        part({324, 192 + 8 * (cardGame_.lives() - 1), 20, 8}, {tx + 2, ty, 40, 16});
    }
}

}  // namespace mvr
