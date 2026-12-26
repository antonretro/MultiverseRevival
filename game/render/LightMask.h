#pragma once
#include <algorithm>
#include <array>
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

// The soft light edge of a style with ThemeSettings "GradationLightInDarkStage". Demo 2.1's circle writer FUN_00528e70 [C]: two
// rings of 8 px outside the fully lit middle, black at 80 / 255 (0x50000000 a step) and 160 / 255, then the dark layer itself.
// The outer edge stays at the light's radius, as its Direct3D pass FUN_00646160 has it (its OpenGL pass is 8 px smaller).
// Layers to draw one over the other: everything outside radius - inset, at alpha. A ring is never darker than the dark layer.
struct LightLayer {
    float inset;
    int alpha;
};
inline std::array<LightLayer, 3> softLightLayers(int dark) {
    std::array<LightLayer, 3> out{{{16.0f, 0}, {8.0f, 0}, {0.0f, 0}}};
    const int want[3] = {std::min(80, dark), std::min(160, dark), dark};
    float through = 1.0f;  // how much of the picture the layers so far let through
    for (int i = 0; i < 3; ++i) {
        const float target = 1.0f - static_cast<float>(want[i]) / 255.0f;
        out[static_cast<size_t>(i)].alpha = through <= 0 ? 0 : static_cast<int>(std::lround((1.0f - target / through) * 255.0f));
        through = target;
    }
    return out;
}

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
