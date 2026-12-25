#pragma once
#include <vector>
#include "game/objects/GroundBody.h"

namespace mvr {

// 6008 Trampoline and 6017 Spring: Mario stands on it, it squashes for 8 ticks and throws him up.
// Original: Trampolin (EventFactory case 0x1778 = 6008) ctor @ 0x005965d0, state vf45 @ 0x005968b0, size vf232
// @ 0x00596a90, frame vf223 @ 0x00596b10, rider step vf36 @ 0x00596c80, idle vf49 @ 0x00596e90, squash vf93 @ 0x00596ed0,
// release vf105 @ 0x00597000, rider hold FUN_00596b80, launch FUN_00597040; TrampolinMini (case 0x1781 = 6017) ctor
// @ ~0x0059c5xx, vf45 @ 0x0059c6xx, size vf232 @ 0x0059cd50, frame vf223 @ 0x0059ce00; the rider's launch is
// ControllableObject state 0x30 / 0x31 (vf45 handlers, update @ 3948..). Status: confirmed unless marked.
//   Trampoline   16 x 32 (a squash makes it 32 - 2 * age tall for 8 ticks, then 24 tall for 4); frames MapObject.sprite
//                16 standing, 17 for age < 4, 18 for age 4..7 while squashing; anchored bottom-centre                  (confirmed)
//   Spring       16 x 16 (squash: 16 - (age + 1) for age < 4, age + 7 for age 4..7); frames 19 standing, 20 / 21 while
//                squashing (table 1 1 2 2 1 1 1 1 + 19)                                                               (confirmed)
//   squash       starts the moment something stands on it; while it squashes the rider is pressed down to its top
//                (Mario's state 0x30: vy = 2.0, DAT_007899f8)                                                         (confirmed)
//   launch       after the 8 ticks the rider is lifted 6 px (DAT_007a22f4) and gets state 0x31: vy = -7.4
//                (DAT_007eb4f0), -10.7 (DAT_007eb4f8) while the jump button is held, x 0.3 under water (DAT_00790e88)   (confirmed)
//   horizontal   the Spring with IsHorizontal set squashes and shoves Mario sideways from the wall side it was touched
//                from, at the same speeds                                                                              (property confirmed; the shove is ours)
class Spring {
public:
    enum class Kind { Trampoline, Spring };
    Spring(Kind kind, float x, float y, bool horizontal = false) : kind_(kind), x_(x), y_(y), horizontal_(horizontal) {}

    // One tick. riderOn: something stands on it (or, horizontal, pushes into it). Returns true on the launch tick.
    bool tick(bool riderOn);
    float x() const { return x_; }
    float y() const { return y_; }
    void setPosition(float x, float y) { x_ = x; y_ = y; }  // a crate lets it out (LevelViewer::releaseCrate)
    // Falls to the floor when nothing is under it: the Spring (6017, FUN_004db950) [C]. The Trampoline (6008) stays where it is
    // put (FUN_004dc2d0 has no floor check) [C]; so does a sideways one, held by its wall [I].
    template <typename CollisionFn>
    void fall(const CollisionFn& at, const std::vector<SolidBox>* boxes, float gravity, float levelBottom) {
        if (carriable()) feet_.move(at, boxes, x_, y_, x_, 7.0f, 15.0f, gravity, levelBottom);
    }
    float halfWidth() const { return 7.0f; }
    bool carriable() const { return kind_ == Kind::Spring && !horizontal_ && !feet_.gone; }
    void carry(float dx, float feetY) { x_ += dx; y_ = feetY; feet_.carried(); }
    Kind kind() const { return kind_; }
    bool horizontal() const { return horizontal_; }
    bool squashing() const { return state_ == 1; }
    int age() const { return age_; }
    // Current height in px (the top of the box is y - height()).
    float height() const;
    int frame() const;
    // Which way the horizontal one pushes (set by the viewer when it is touched).
    int pushDir() const { return pushDir_; }
    void setPushDir(int d) { pushDir_ = d; }
    static constexpr float kHalfWidth = 8.0f, kLaunch = -7.4f, kLaunchHeld = -10.7f, kLift = 6.0f, kPress = 2.0f;
    static constexpr int kSquashTicks = 8, kRecoverTicks = 8;

private:
    Kind kind_;
    float x_, y_;
    bool horizontal_;
    int state_ = 0;  // 0 rest, 1 squash (0x38), 2 recover (0x3e)
    int age_ = 0;
    int pushDir_ = 0;
    FallingFeet feet_;
};

}  // namespace mvr
