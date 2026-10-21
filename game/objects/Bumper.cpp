#include "game/objects/Bumper.h"
#include <algorithm>
#include <cmath>

namespace mvr {

bool Bumper::touch(float cx, float cy, float vx, float vy, int facing, Push& out) {
    float l, t, r, b;
    hitbox(l, t, r, b);
    const float bx = (r - l) * 0.5f + l, by = (b - t) * 0.5f + t;
    const float dx = cx - bx, dy = cy - by;
    // Only while Mario is not moving away from the centre.
    if (std::hypot(dx + vx, dy + vy) > std::hypot(dx, dy)) return false;
    if (dy >= -8.0f) {
        out = {dx / 12.0f, std::min(dy / 4.0f, 3.0f), false};
    } else {
        out = {dx / 16.0f + (facing < 0 ? -1.0f : 1.0f), -4.0f, true};
    }
    squash_ = 30;
    return true;
}

void Bumper::tick(unsigned rnd) {
    if (squash_ > 0) --squash_;
    if (blink_ > 0) --blink_;
    else if (rnd % (squash_ > 0 ? 60u : 200u) == 0) blink_ = 20;
}

float Bumper::scale() const {
    if (squash_ <= 0) return 1.0f;
    return 1.0f + std::fabs(std::sin(squash_ * 0.25f)) * 0.25f;
}

}  // namespace mvr
