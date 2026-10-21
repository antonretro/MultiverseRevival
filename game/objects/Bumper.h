#pragma once
#include <cstdint>

namespace mvr {

// 6045 Bumper (V2; 6034 BumperV1 is the same class at 40 px). A round bumper that pushes Mario away from its centre.
// Original: Bumper (v7.8 class name). v7.8: ctor @ 0x0045cd00, hit test vf57 @ 0x0045d030, player response
// ControllableObject::vf168 @ 0x00679c20, size vf248 @ 0x0045d400, hitbox vf245 @ 0x0045d350, draw vf48 @ 0x0045cdb0.
// Demo 2.1: event factory case 0x179d -> ctor FUN_004efe10.
//   size           48 x 48 (DAT_008ca590; V1 40, DAT_008ca584), bottom-centred box x ± w/2, y - h + 1 .. y  (confirmed)
//   push           d = Mario centre - bumper centre, only while Mario moves toward the centre
//                  (|d + v| <= |d|)                                                                     (confirmed test;
//                                                                                                        meaning inferred)
//     side/below   dy >= -8: vx = dx / 12, vy = min(dy / 4, 3), sound "JumpBumper"                    (confirmed)
//     above        dy < -8: vx = dx / 16 then ±1 toward Mario's facing, vy = -4 (bounce jump)          (confirmed; the
//                                                                                                        sign of the ±1 inferred)
//   squash         30-tick timer, scale = 1 + |sin(t * 0.25)| * 0.25, bottom-anchored                 (confirmed; sin inferred)
//   blink          MapObject.sprite 0x72 (114) normal, 0x73 (115) for 20 ticks; starts at random,
//                  1 in 200 per tick idle, 1 in 60 while squashing                                    (confirmed)
//   no cooldown    the approach test alone stops repeats                                              (inferred)
class Bumper {
public:
    Bumper(float feetX, float feetY, bool v1 = false) : x_(feetX), y_(feetY), size_(v1 ? 40.0f : 48.0f) {}

    struct Push { float vx, vy; bool fromAbove; };
    // Mario's centre and velocity. Returns true (and the new velocity) when the bumper pushes him.
    bool touch(float cx, float cy, float vx, float vy, int facing, Push& out);
    // rnd: a random number per tick (the original calls rand()).
    void tick(unsigned rnd);

    float x() const { return x_; }
    float y() const { return y_; }
    float size() const { return size_; }
    float scale() const;
    int frame() const { return blink_ > 0 ? 115 : 114; }
    int squashTicks() const { return squash_; }
    void hitbox(float& l, float& t, float& r, float& b) const {
        l = x_ - size_ / 2; r = x_ + size_ / 2 - 1; t = y_ - size_ + 1; b = y_;
    }

private:
    float x_, y_, size_;
    int squash_ = 0, blink_ = 0;
};

}  // namespace mvr
