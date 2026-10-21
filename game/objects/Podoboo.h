#pragma once
#include <cstdint>
#include <random>

namespace mvr {

// 3007 Podoboo: a lava fireball that leaps up from below the stage, turns over at the top and falls back.
// Original: Podoboo (v5.22 class name; EnemyFactory case 0xbbf). ctor @ 0x00565090, state change vf45 @ 0x00565200,
// fall vf112 @ 0x00565db0, rise vf111 @ 0x00565ec0, init vf49 @ 0x00565c60, frame vf223 @ 0x00565660.
// States (vfunction45 ids): 0x44 rising, 0x45 falling (drawn upside down: flag +0xc1). Status: confirmed unless marked.
//   start        falling from the placed point, vy 0                                                    (confirmed)
//   fall         vy += 0.1 while vy < 4 (it is not the stage gravity)                                    (confirmed)
//   below stage  once y > stage height + 16: stops (vx = vy = 0) and leaps again with vy = -4.6:
//                Classic pack: 1 in 16 per tick (rand() & 15 == 0); otherwise every 72nd tick of the
//                stage timer                                                                              (confirmed; "Game+0x60 == 0
//                                                                                                           is the Classic pack" inferred)
//   rise (Classic) vy += 0.0625 per tick, turns over when vy >= 0                                         (confirmed)
//   rise (other)   x0.9 on vy once within 40 px below the placed y; turns over at the placed y             (confirmed)
//   harm         always (cannot be stomped: vf45 case 0x38 only plays "Pressed" / "YoshiStompImmune")      (confirmed)
//   frames       Enemy.sprite 77 + (t & 7) / 4 (77, 78)                                                    (confirmed)
//   hitbox       12 x 14 around the 14 x 16 frame                                                          (placed by eye)
//   Winged (+0x61) hovering variant: not rebuilt.
class Podoboo {
public:
    enum class State { Rising, Falling };
    Podoboo(float homeX, float homeY, bool classic, unsigned seed = 3007);

    // stageTick: the stage's tick counter (the 72-tick leap rhythm); levelHeight: stage height in pixels.
    void tick(float levelHeight, uint64_t stageTick);

    float x() const { return x_; }
    float y() const { return y_; }  // feet
    float vy() const { return vy_; }
    State state() const { return state_; }
    bool flipped() const { return state_ == State::Falling; }
    int frame() const { return 77 + static_cast<int>((timer_ & 7) >> 2); }
    static constexpr float kHalfWidth = 6.0f, kHeight = 14.0f;

    static constexpr float kLeapSpeed = -4.6f, kFallStep = 0.1f, kFallMax = 4.0f, kClassicRise = 0.0625f;
    static constexpr int kModernPeriod = 72;

private:
    float x_, y_, homeY_, vy_ = 0;
    bool classic_;
    State state_ = State::Falling;
    int timer_ = 0;
    std::minstd_rand rng_;
};

}  // namespace mvr
