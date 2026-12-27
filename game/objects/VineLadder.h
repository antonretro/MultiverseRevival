#pragma once
#include <algorithm>

namespace mvr {

// 6019 Vine (the placed climbing vine; class VineLadder, EventObject 0x1783).
// Original: VineLadder (v5.22 class name). ctor @ 0x0059ee10, size vf232 @ 0x0059f150, touch box vf230 @ 0x0059f020,
// draw vf40 @ 0x0059f3a0; Mario's grab: ControllableObject::vf159 @ 0x00600c.. (the 0x1783 / 0x7e1 branch).
// Status: confirmed unless marked.
//   property     Length (tiles, default 3)                                                                   (confirmed)
//   size         16 wide, Length * 16 tall, standing on the placed point (y = bottom)                         (confirmed)
//   touch box    x -/+ 8, from y - height down to y - 4 in play (to y in the editor)                          (confirmed)
//   frames       MapObject.sprite 46 on top, 48 in between, 50 at the bottom (row i drawn with its bottom
//                at y - height + 16 + 16 i); a 1-tile vine is just 46                                        (confirmed)
//   climbing     Mario takes hold when he touches it and presses Up. Demo 2.1 FUN_005e4a60 (state 0x24): Up 1 px per tick,
//                Down 2 px (1.125 with UseClimbBackForVine), Jump = state 7, the plain jump                    (confirmed)
//                The snap onto the centre line and the ticks before he can take hold again are ours.          (inferred)
class VineLadder {
public:
    VineLadder(float x, float y, int length = 3) : x_(x), y_(y), length_(std::max(1, length)) {}

    float x() const { return x_; }
    float y() const { return y_; }
    int length() const { return length_; }
    float height() const { return static_cast<float>(length_ * 16); }
    float left() const { return x_ - 8; }
    float right() const { return x_ + 8; }
    float top() const { return y_ - height(); }
    float bottom() const { return y_ - 4.0f; }
    // MapObject.sprite frame of row i (0 = top).
    int frame(int row) const { return row == 0 ? 46 : row == length_ - 1 ? 50 : 48; }
    // Feet position of the sprite of row i.
    float rowY(int row) const { return y_ - height() + 16.0f + 16.0f * static_cast<float>(row); }
    bool touches(float l, float t, float r, float b) const { return l <= right() && left() <= r && t <= bottom() && top() <= b; }

    static constexpr float kClimbSpeed = 1.0f;         // up: vy -1.0
    static constexpr float kDownSpeed = 2.0f;          // DAT_00c326e0
    static constexpr float kDownSpeedBack = 1.125f;    // DAT_00c32640, with UseClimbBackForVine

private:
    float x_, y_;
    int length_;
};

}  // namespace mvr
