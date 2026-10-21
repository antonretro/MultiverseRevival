#pragma once
#include <cstdint>

namespace mvr {

// 3048 Grinder (V2; 3027 is GrinderV1): a spinning saw that stays where it is placed.
// Original: Grinder (v7.8 class name; EnemyFactory case 0xbe8, functions @ 0x00492730..0x00492b70: draw vf48,
// messages vf53 @ 0x00492890, vf54, frame vf238, hitbox vf245 @ 0x00492b70).
//   movement     none of its own (vx = vy = 0 from the ctor); no rail / line system in 7.8             (confirmed)
//   gravity      the generic enemy base could pull it down; placed Grinders hang in the air in the
//                levels (NSMBWii Super World), so it is kept in place here                             (inferred)
//   spin         drawn rotated 3 deg per tick (DAT_008ca4c4)                                           (confirmed)
//   hitbox       circle centred at (x, y - 18), 13 x 15 box (DAT_008ca538 / 540) -> radius ~7         (size confirmed,
//                                                                                                        circle inferred)
//   stomp        not hurt by a stomp ("Pressed"); always harmful; ignores fire (msg 0x6f)              (confirmed calls;
//                                                                                                        meaning inferred)
//   frames       Enemy.sprite 0x5f (95); E_Grinder "Idle"                                               (confirmed)
class Grinder {
public:
    Grinder(float feetX, float feetY) : x_(feetX), y_(feetY) {}

    void tick() { ++timer_; }
    float x() const { return x_; }
    float y() const { return y_; }
    float centreY() const { return y_ - 18.0f; }
    float angle() const { return timer_ * 3.0f; }
    static constexpr float kRadius = 7.0f;
    static constexpr int kFrame = 0x5f;
    // Does a box (Mario) touch the saw?
    bool touches(float l, float t, float r, float b) const;

private:
    float x_, y_;
    int timer_ = 0;
};

}  // namespace mvr
