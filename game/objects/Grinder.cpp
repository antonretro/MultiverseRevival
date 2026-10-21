#include "game/objects/Grinder.h"
#include <algorithm>

namespace mvr {

bool Grinder::touches(float l, float t, float r, float b) const {
    const float cx = std::clamp(x_, l, r), cy = std::clamp(centreY(), t, b);
    const float dx = cx - x_, dy = cy - centreY();
    return dx * dx + dy * dy <= kRadius * kRadius;
}

}  // namespace mvr
