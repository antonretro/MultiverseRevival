#include "game/ui/SceneTransition.h"
#include <algorithm>
#include <cmath>
#include <SDL.h>

namespace mvr {

namespace {
constexpr double kCircleStart = 2.5;  // diameter at the open end, in screen widths (float 2.5 @ 0x007B8D90, confirmed)
}

void SceneTransition::start(Kind k, int frames, int delay) {
    kind_ = k;
    frames_ = std::max(1, frames);
    delay_ = std::max(0, delay);
    frame_ = 0;
    cx_ = cy_ = 0.5;
}

void SceneTransition::tick() {
    if (kind_ == Kind::None) return;
    if (frame_ < delay_ + frames_) ++frame_;
    else if (kind_ == Kind::FadeIn || kind_ == Kind::CircleOpen) kind_ = Kind::None;
}

double SceneTransition::progress() const {
    return std::clamp(static_cast<double>(frame_ - delay_) / frames_, 0.0, 1.0);
}

int SceneTransition::fadeAlpha() const {
    const double u = progress() - 1.0;
    const int v = static_cast<int>(255.0 * (u * u * u + 1.0));  // FUN_00450E70(0, 255, d, t)
    if (kind_ == Kind::FadeOut) return v;
    if (kind_ == Kind::FadeIn) return 255 - v;
    return 0;
}

double SceneTransition::circleDiameter(int w) const {
    const double t = progress(), big = kCircleStart * w;
    const double ease = -t * (t - 2.0);  // FUN_00450ED0: ease-out quad, 0 -> 1
    if (kind_ == Kind::CircleClose) return big + (0.0 - big) * ease;
    if (kind_ == Kind::CircleOpen) return big * ease;
    return big;
}

void SceneTransition::draw(SDL_Renderer* r, int w, int h) const {
    if (kind_ == Kind::None) return;
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    if (kind_ == Kind::FadeOut || kind_ == Kind::FadeIn) {
        const int a = fadeAlpha();
        if (a <= 0) return;
        SDL_SetRenderDrawColor(r, 0, 0, 0, static_cast<Uint8>(a));
        SDL_Rect all{0, 0, w, h};
        SDL_RenderFillRect(r, &all);
        return;
    }
    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
    // Off-centre circles start large enough to cover the far corner too.
    const double reach = 1.0 + 2.0 * std::max(std::fabs(cx_ - 0.5), std::fabs(cy_ - 0.5));
    const double radius = circleDiameter(w) / 2.0 * reach, cx = w * cx_, cy = h * cy_;
    for (int y = 0; y < h; ++y) {
        const double dy = y + 0.5 - cy;
        if (std::fabs(dy) >= radius) {
            SDL_Rect row{0, y, w, 1};
            SDL_RenderFillRect(r, &row);
            continue;
        }
        const double half = std::sqrt(radius * radius - dy * dy);
        const int left = static_cast<int>(std::lround(cx - half)), right = static_cast<int>(std::lround(cx + half));
        if (left > 0) { SDL_Rect a{0, y, left, 1}; SDL_RenderFillRect(r, &a); }
        if (right < w) { SDL_Rect b{right, y, w - right, 1}; SDL_RenderFillRect(r, &b); }
    }
}

}  // namespace mvr
