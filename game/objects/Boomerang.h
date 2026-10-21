#pragma once
#include <cstdint>

namespace mvr {

// Boomerang Mario's boomerang (bullet 4009, 0xfa9). Flies out, turns at tick 28, comes back to be caught.
// Original (v7.8): Boomerang vfunction60 @ 0x00437290, throw FUN_0068bbe0, frames Boomerang::vfunction238
// (decomp/Boomerang.c). Power state 0x12 (18).
//   at most 1 per thrower                                                                      (confirmed)
//   throw      vx = (3 + Mario's forward speed) * dir, vy = -3                                 (confirmed; "forward
//                                                                                               speed only" inferred)
//   arc        t < 12: vy += 0.25; 20 < t < 28: vy += 0.25; t = 28: vx = -2.9 * dir, vy = 1;
//              41 <= t <= 47: vy -= 0.1; t = 48: vy = 0; while |vx| < 3 accelerate 0.15 toward
//              the return side (cap 3)                                                         (confirmed)
//   catch      Mario touches it when t > 20                                                    (confirmed)
//   gone       off-screen (no other lifetime)                                                  (confirmed)
//   sound      "BoomerangSpin" every 20 ticks                                                  (confirmed)
//   frames     Bullet.sprite 0x15 + (t % 16) / 4 (21-24)                                        (confirmed)
class Boomerang {
public:
    Boomerang(float x, float y, int dir, float marioVx);
    void tick();
    void pop() { alive_ = false; }
    bool alive() const { return alive_; }
    bool catchable() const { return t_ > 20; }
    bool spinSound() const { return t_ % 20 == 0; }
    float x() const { return x_; }
    float y() const { return y_; }  // centre
    float vx() const { return vx_; }
    float vy() const { return vy_; }
    int ticks() const { return t_; }
    int frame() const { return 0x15 + (t_ % 16) / 4; }

private:
    float x_, y_, vx_, vy_;
    int dir_, t_ = 0;
    bool alive_ = true;
};

}  // namespace mvr
