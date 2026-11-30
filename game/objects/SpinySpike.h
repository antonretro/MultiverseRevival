#pragma once
#include <array>

namespace mvr {

// Spiny's spike burst (SpinySpike, BulletFactory case 0xfa6 = 4006), the 8 spikes a Spiny fires.
// Original: SpinySpike ctor @ 0x005bb180 (v5.22), move vf52 @ 0x005bb720 (angle), update vf32 @ 0x005bb9b0,
// draw vf40 @ 0x005bba80, frame vf223 @ 0x005bb290; fired from Spiny vf40 (Spiny.c, launcher FUN_0048b910).
// The Demo 2.1 exe has the class but its decomp is unnamed, so the numbers are from v5.22. Status per line.
//   frame         Bullet.sprite 14 (0xe)                                                              (confirmed)
//   launch        Spiny: every 160 ticks of age (age % 160 == 80) a 80-tick countdown starts; when it reaches
//                 30 the burst leaves: 4 spikes N/S/E/W at 1.5 px/tick, then next time 4 diagonals at
//                 (+-1, +-1); the two patterns alternate                                               (confirmed)
//   motion        straight line at the launch velocity, no gravity                                      (inferred: state 4 has no fall)
//   angle         drawn rotated clockwise: up 0, up-right 45, right 90, down-right 135, down 180,
//                 down-left 225, left 270, up-left 315 (vf52 table)                                    (confirmed)
//   hits Mario    hurts on touch (state 4 vf247 touch test)                                            (inferred; a stomp / star
//                 knock-away, state 0x3a, vy -2.0 and a random vx of +-1, is not rebuilt)
//   removal       leaves the screen                                                                     (confirmed: vf169 off-screen)
class SpinySpike {
public:
    static constexpr int kFrame = 14;
    static constexpr float kSpeed = 1.5f, kHalf = 4.0f;  // half size: [placed by eye] the 8 px spike
    static constexpr int kPeriod = 160, kPhase = 80, kFireAt = 30;

    SpinySpike(float x, float y, float vx, float vy) : x_(x), y_(y), vx_(vx), vy_(vy) {}

    void tick() { x_ += vx_; y_ += vy_; }
    void pop() { alive_ = false; }
    bool alive() const { return alive_; }
    float x() const { return x_; }
    float y() const { return y_; }
    float vx() const { return vx_; }
    float vy() const { return vy_; }

    // Clockwise degrees from the velocity (vf52).
    float angle() const {
        if (vx_ == 0) return vy_ > 0 ? 180.0f : 0.0f;
        if (vx_ > 0) return vy_ < 0 ? 45.0f : vy_ == 0 ? 90.0f : 135.0f;
        return vy_ < 0 ? 315.0f : vy_ == 0 ? 270.0f : 225.0f;
    }

    // The 4 velocities of one burst: cardinal (1.5 up / down / right / left) or diagonal (+-1, +-1).
    static std::array<std::array<float, 2>, 4> burst(bool diagonal) {
        if (diagonal) return {{{1, 1}, {-1, 1}, {1, -1}, {-1, -1}}};
        return {{{kSpeed, 0}, {-kSpeed, 0}, {0, kSpeed}, {0, -kSpeed}}};
    }

private:
    float x_, y_, vx_, vy_;
    bool alive_ = true;
};

}  // namespace mvr
