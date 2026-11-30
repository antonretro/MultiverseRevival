#pragma once
#include <cmath>

namespace mvr {

// FollowingCloud (map object / companion 0x7f3 = 2035): the little cloud that trails a player.
// Original: FollowingCloud ctor @ 0x0055bd10 (v5.22), follow vf125 @ 0x0055c080, scale vf225 @ 0x0055bf00,
// frame vf223 @ 0x0055bfe0, draw vf40 @ 0x0055c2f0; created by Player vf22 (for each local player, state 0x4a).
// The Demo 2.1 exe has the same factory case (0x7f3) with unnamed code; numbers are from v5.22. Status per line.
//   target        first cloud follows the player at (x -+ 4 by the player's facing, y - half the player height);
//                 each next cloud follows the one before it directly, so they trail in a chain       (confirmed)
//   follow        distance to the target <= 16: velocity *= 0.9; otherwise velocity = 0.05 * delta, and the cloud
//                 moves by that velocity every tick (an ease-out chase)                              (confirmed)
//   bob           drawn y + 3 * sin((age + phase) * 0.05), phase is the object's address (any value)   (confirmed formula)
//   frame         Enemy-style sheet frame 50 + ((age & 63) >> 4): four frames, 16 ticks each          (confirmed; sheet unknown)
//   grow          scale = age / 16 for the first 16 ticks, then 1                                      (confirmed)
//   gone          when the target is no longer alive (state 0x76)                                      (confirmed)
class FollowingCloud {
public:
    static constexpr float kNear = 16.0f, kDamp = 0.9f, kChase = 0.05f, kSideOffset = 4.0f, kBob = 3.0f;
    static constexpr int kFirstFrame = 50;

    FollowingCloud(float x, float y, float phase = 0.0f) : x_(x), y_(y), phase_(phase) {}

    // targetX/Y: where the cloud heads (use followPlayer / followCloud to build it). Returns false once the cloud is gone.
    void tick(float targetX, float targetY, bool targetAlive = true) {
        ++age_;
        if (!targetAlive) { gone_ = true; return; }
        const float dx = targetX - x_, dy = targetY - y_;
        if (std::sqrt(dx * dx + dy * dy) <= kNear) { vx_ *= kDamp; vy_ *= kDamp; }
        else { vx_ = dx * kChase; vy_ = dy * kChase; }
        x_ += vx_;
        y_ += vy_;
    }
    // Target point for the first cloud behind a player (feet x, centre y; facingRight = the player's facing flag).
    static void playerTarget(float px, float pyCentre, bool facingRight, float& tx, float& ty) {
        tx = facingRight ? px + kSideOffset : px - kSideOffset;
        ty = pyCentre;
    }

    float x() const { return x_; }
    float y() const { return y_; }
    float vx() const { return vx_; }
    float vy() const { return vy_; }
    bool gone() const { return gone_; }
    float drawY() const { return y_ + kBob * std::sin((static_cast<float>(age_) + phase_) * kChase); }
    int frame() const { return kFirstFrame + ((age_ & 63) >> 4); }
    float scale() const { return age_ < 16 ? static_cast<float>(age_) * 0.0625f : 1.0f; }

private:
    float x_, y_, vx_ = 0, vy_ = 0, phase_;
    int age_ = 0;
    bool gone_ = false;
};

}  // namespace mvr
