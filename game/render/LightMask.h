#pragma once
#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace mvr {

// Dark-cave lighting (ours). A dark layer covers the play view and each light cuts a disc out of it. The original
// builds the same kind of layer as its "LightOverlay" buffer (RenderManager); the Light Block radius (96 px) is
// confirmed [C]. The darkness strength and Mario's radius are [guess].
struct LightSource {
    float x = 0, y = 0, radius = 0;  // view pixels
};

// The dark spans [x0, x1) of one view row (row y, width w): what no light disc covers. Pure, so it is testable.
using LightSpans = std::vector<std::pair<int, int>>;
inline void darkSpans(int y, int w, const std::vector<LightSource>& lights, LightSpans& lit, LightSpans& dark) {
    lit.clear();
    dark.clear();
    const float cy = static_cast<float>(y) + 0.5f;
    for (const LightSource& l : lights) {
        const float dy = cy - l.y;
        const float r2 = l.radius * l.radius - dy * dy;
        if (r2 < 0) continue;
        const float half = std::sqrt(r2);
        lit.push_back({static_cast<int>(std::floor(l.x - half)), static_cast<int>(std::ceil(l.x + half))});
    }
    std::sort(lit.begin(), lit.end());
    int at = 0;
    for (const auto& [a, b] : lit) {
        if (at >= w) break;
        if (a > at) dark.push_back({at, std::min(a, w)});
        at = std::max(at, b);
    }
    if (at < w) dark.push_back({at, w});
}

inline LightSpans darkSpans(int y, int w, const std::vector<LightSource>& lights) {
    LightSpans lit, dark;
    darkSpans(y, w, lights, lit, dark);
    return dark;
}

// Reuse row storage across the frame. Identical adjacent rows can share
// rectangles without blending a translucent pixel more than once.
template<class Emit>
void darkRects(int w, int h, const std::vector<LightSource>& lights, Emit emit) {
    LightSpans lit, row, previous;
    int top = 0;
    for (int y = 0; y < h; ++y) {
        darkSpans(y, w, lights, lit, row);
        if (row == previous) continue;
        for (const auto& [a, b] : previous) emit(a, top, b - a, y - top);
        previous.swap(row);
        top = y;
    }
    for (const auto& [a, b] : previous) emit(a, top, b - a, h - top);
}

}  // namespace mvr
