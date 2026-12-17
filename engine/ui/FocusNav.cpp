#include "engine/ui/FocusNav.h"

#include <algorithm>
#include <cmath>

namespace mvr::kit {

int nearestInDirection(const std::vector<FRect>& items, int from, NavDir dir) {
    if (from < 0 || from >= static_cast<int>(items.size())) return -1;
    const FRect& c = items[static_cast<size_t>(from)];
    if (c.w <= 0 || c.h <= 0) return -1;
    const bool horiz = dir == NavDir::Left || dir == NavDir::Right;
    const float sign = (dir == NavDir::Right || dir == NavDir::Down) ? 1.0f : -1.0f;
    int best = -1;
    float bestScore = 0;
    for (int i = 0; i < static_cast<int>(items.size()); ++i) {
        const FRect& o = items[static_cast<size_t>(i)];
        if (i == from || o.w <= 0 || o.h <= 0) continue;
        // How far it lies that way (centre to centre), and whether it is past the focused item's edge at all.
        const float main = horiz ? (o.cx() - c.cx()) * sign : (o.cy() - c.cy()) * sign;
        const float edge = horiz ? (sign > 0 ? o.r() - c.r() : c.x - o.x) : (sign > 0 ? o.b() - c.b() : c.y - o.y);
        if (main <= 0.5f || edge <= 0.0f) continue;
        // Sideways: 0 when the two overlap across the move (same row for Left / Right, same column for Up / Down).
        const float lo = horiz ? std::max(c.y, o.y) : std::max(c.x, o.x);
        const float hi = horiz ? std::min(c.b(), o.b()) : std::min(c.r(), o.r());
        const float side = hi > lo ? 0.0f : (horiz ? std::fabs(o.cy() - c.cy()) : std::fabs(o.cx() - c.cx()));
        if (horiz && side > 0) continue;  // Left / Right stay on the row (the bottom row never jumps to the top-left Back)
        const float score = main + side * 3.0f + (side > 0 ? 1000.0f : 0.0f);  // overlapping ones first
        if (best < 0 || score < bestScore - 0.01f) { best = i; bestScore = score; }
    }
    return best;
}

}  // namespace mvr::kit
