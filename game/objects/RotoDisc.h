#pragma once
#include <cstdint>

namespace mvr {

// 3064 Roto Disc: a disc that circles the placed point. No centre block, no chain.
// Original: RotoDisc (v7.8 class name; EnemyFactory @ 0x00464610 case 0xbf8). v7.8: Update vf57 @ 0x00493090,
// CalcPos FUN_004933a0, anim vf238 @ 0x00493170, hitbox vf245 @ 0x004932c0. Demo 2.1: class block ~0x004996a0.
//   properties   Length (int, clamped 0..30, default 3), Speed (deg/tick, clamped ±30, default 2.25),
//                InitialAngle (deg, default 45)                                              (confirmed)
//   position     pivot + (cos a, sin a) * 16 Length, truncated to whole pixels                (confirmed)
//   update       position from last tick's angle, then angle += Speed, -360 once past 360    (confirmed)
//   frames       Enemy.sprite 183,184,185 at 4 ticks each; E_RotoDisc "Idle"                 (confirmed)
//   hitbox       feet-anchored sprite box; 16x16                                             (shape confirmed, size inferred)
class RotoDisc {
public:
    RotoDisc(float pivotX, float pivotY, int length = 3, float speed = 2.25f, float initialAngle = 45.0f);

    void tick();

    float x() const { return x_; }  // disc feet
    float y() const { return y_; }
    float angle() const { return angle_; }
    static constexpr float kSize = 16.0f;
    int frame(uint64_t tick) const { return 183 + static_cast<int>(tick % 12) / 4; }

private:
    void calcPos();
    float pivotX_, pivotY_;
    int length_;
    float speed_, angle_;
    float x_ = 0, y_ = 0;
};

}  // namespace mvr
