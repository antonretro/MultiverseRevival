#pragma once
#include <algorithm>
#include <cstdint>

namespace mvr {

// 6030 Conveyor Belt: directional motorized surface pushing Mario and objects.
// Original: ConveyorBelt (v7.8 class name; EventObjectFactory case 0x178e).
// ctor @ 0x0045b5e0, vf248 (size) @ 0x0045be80, vf262 (bounds) @ 0x0045bea0, vf44 (motion) @ 0x0045b760.
// Status: confirmed unless marked.
//   Length     width in tiles (>= 2)                                                 (confirmed)
//   Direction  0: Left, 1: Right                                                     (confirmed)
//   Speed      0: Slow (1.0 px/frame), 1: Normal (1.75 px/frame), 2: Fast (2.5 px/f) (confirmed)
//   Design     a picture key read in the draw call (ConveyorBelt vf @0x0045baxx, L"Design"): the belt look, no physics  (confirmed)
//   Collision  Solid top; imparts surface velocity to any standing entity            (confirmed)
class ConveyorBelt {
public:
    ConveyorBelt(float x, float y, int length = 2, int direction = 0, int speed = 1, int design = 0)
        : design_(design), x_(x), y_(y), length_(std::max(2, length)),
          dir_(direction == 1 ? 1 : 0),
          speed_(std::clamp(speed, 0, 2)) {}

    float x() const { return x_; }
    float y() const { return y_; }
    int length() const { return length_; }
    int design() const { return design_; }
    int direction() const { return dir_; }
    int speed() const { return speed_; }

    float width() const { return length_ * 16.0f; }
    float height() const { return 16.0f; }

    // X is the belt's CENTRE (504 shipped belts: X mod 16 always matches Length * 8 mod 16, and an absent Length sits like 3).
    // Before, X was taken as the left edge, so every belt drew and collided half its length too far right (#99).
    float left() const { return x_ - width() / 2.0f; }
    float right() const { return x_ + width() / 2.0f; }
    float top() const { return y_ - 16.0f; }
    float bottom() const { return y_; }

    float velocityX() const {
        static constexpr float kSpeeds[3] = {1.0f, 1.75f, 2.5f};
        const float spd = kSpeeds[speed_];
        return (dir_ == 1) ? spd : -spd;
    }

    // Checks if an actor with feet at (ax, ay) is resting on this conveyor belt
    bool carries(float ax, float ay, float tolerance = 2.0f) const {
        if (ax < left() - 4.0f || ax > right() + 4.0f) return false;
        return (ay >= top() - tolerance && ay <= top() + tolerance);
    }

    // Applies horizontal conveyor belt displacement to an actor standing on top
    bool applyMotion(float& ax, float ay) const {
        if (carries(ax, ay)) {
            ax += velocityX();
            return true;
        }
        return false;
    }

    // Animation frame offset for belt texture scrolling
    int animOffset(uint64_t tick) const {
        const int dirMul = (dir_ == 1) ? 1 : -1;
        const int speedMul = speed_ + 1;
        return static_cast<int>((tick * speedMul * dirMul) % 16);
    }

private:
    int design_ = 0;
    float x_ = 0;
    float y_ = 0;
    int length_ = 2;
    int dir_ = 0;
    int speed_ = 1;
};

}  // namespace mvr
