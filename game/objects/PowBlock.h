#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>

namespace mvr {

// 6026 POW Block / 6047 Red POW / 6048 Yellow POW: portable seismic earthquake weapon.
// Original: PowBlock (v7.8 class name; EventObjectFactory case 0x178a / 0x179f / 0x17a0).
// ctor @ 0x00632680, vf158 (ground slam) @ 0x0045c710, vf53 (hit) @ 0x0045c110.
// Status: confirmed unless marked.
//   Variants   6026: Blue (1 hit)                                                    (confirmed)
//              6047: Red  (3 hits)                                                   (confirmed)
//              6048: Yellow (continuous/special)                                     (confirmed)
//   Slam       Plays "Cannon" sound on ground impact                                 (confirmed)
//              Triggers screen-wide quake, defeats all grounded enemies              (confirmed)
class PowBlock {
public:
    enum class Color { Blue = 6026, Red = 6047, Yellow = 6048 };

    PowBlock(float x, float y, Color color = Color::Blue)
        : x_(x), y_(y), color_(color),
          hitsLeft_(color == Color::Red ? 3 : 1) {}

    float x() const { return x_; }
    float y() const { return y_; }
    Color color() const { return color_; }
    int hitsLeft() const { return hitsLeft_; }
    bool isSpent() const { return hitsLeft_ <= 0; }
    bool isCarried() const { return carried_; }
    bool isAirborne() const { return vy_ != 0.0f || vx_ != 0.0f; }

    void setCarried(bool c) { carried_ = c; if (c) { vx_ = 0; vy_ = 0; thrown_ = false; } }
    void setPosition(float x, float y) { x_ = x; y_ = y; }
    bool thrown() const { return thrown_; }

    // Lets go of the POW. `slam` is the throw flag `this[1].field_0x4` of v7.8 PowBlock::vfunction53 @00459660: set by
    // the kick messages 0x37 / 0x6d / 0x56, cleared by 0x6b [C]; a put-down never sets it [I]. Only a POW with the flag
    // set slams when it lands (vfunction131 sends 0x70 when the flag is set [C]).
    void throwBlock(float vx, float vy, bool slam = true) {
        carried_ = false;
        vx_ = vx;
        vy_ = vy;
        thrown_ = slam;
    }

    // Motion (v7.8 PowBlock from the Mario78 decomp; numbers read from v7.8-2023 Mario.exe):
    //   in the air    vfunction101 @00459840: vy += gravity * 1.0, capped at 4.0 (GameObjectBase::vfunction70(1.0, 4.0)) [C]
    //   landing       vfunction131 @00459db0: y snaps to the ground; |vy| <= 1.0 (DAT_008ca428) stops it, otherwise it
    //                 bounces: vx *= 0.7 (DAT_008ca404), vy *= -0.5 (DAT_008ca658) [C]; with the throw flag set it enters
    //                 state 0x70 (vfunction54: vx = vy = 0) whose tick vfunction158 @00459e50 plays "Cannon" and hits every
    //                 grounded enemy [C]
    // Ground = a Solid / one-way tile under the feet (`solid(tx, ty)`, same probe as YoshiVehicle::tick), else the stage
    // floor `floorY`. Before this it fell to `floorY` only, so a placed or put-down POW dropped to the stage bottom and
    // slammed there (contact-fixes hand-over, 2026-12-02). Walls stop vx and a ceiling stops a rise [I].
    // Returns true when a landing triggered the quake.
    using SolidFn = std::function<bool(int tx, int ty)>;
    bool tick(float gravity, float floorY, const SolidFn& solid = nullptr) {
        if (carried_ || isSpent()) return false;
        auto solidAt = [&](float px, float py) {
            return solid && solid(static_cast<int>(std::floor(px / 16.0f)), static_cast<int>(std::floor(py / 16.0f)));
        };
        const bool grounded = y_ >= floorY || (solidAt(x_, y_) && std::fmod(y_, 16.0f) == 0.0f);
        if (grounded && vy_ >= 0.0f && vx_ == 0.0f) { vy_ = 0.0f; return false; }  // resting

        if (vx_ != 0.0f) {
            const float front = x_ + vx_ + (vx_ > 0 ? kHalf : -kHalf);
            if (solidAt(front, y_ - 8.0f)) vx_ = 0.0f;  // wall [I]
            else x_ += vx_;
        }
        const float prev = y_;
        vy_ = std::min(vy_ + gravity * kFallAccel, kFallMax);
        y_ += vy_;
        if (vy_ < 0.0f && solidAt(x_, y_ - 16.0f)) {  // ceiling: head just under that tile [I]
            y_ = std::floor((y_ - 16.0f) / 16.0f) * 16.0f + 32.0f;
            vy_ = 0.0f;
        }
        bool landed = false;
        if (vy_ >= 0.0f) {
            const int ty = static_cast<int>(std::floor(y_ / 16.0f));
            if (solidAt(x_, y_) && prev <= ty * 16.0f + 1.0f) { y_ = ty * 16.0f; landed = true; }
            else if (y_ >= floorY) { y_ = floorY; landed = true; }
        }
        if (!landed) return false;
        if (thrown_) {  // state 0x70: stop and slam
            thrown_ = false;
            vx_ = vy_ = 0.0f;
            return triggerQuake();
        }
        if (std::fabs(vy_) <= kBounceStop) { vx_ = vy_ = 0.0f; }
        else { vx_ *= kBounceX; vy_ *= kBounceY; }
        return false;
    }

    // Triggered on ground impact or head bonk from below
    bool triggerQuake() {
        if (hitsLeft_ <= 0) return false;
        if (color_ != Color::Yellow) {
            hitsLeft_--;
        }
        return true;
    }

    // Frame index: 0 = Blue, 1 = Red, 2 = Yellow
    int frameIndex() const {
        switch (color_) {
            case Color::Red: return 1;
            case Color::Yellow: return 2;
            case Color::Blue:
            default: return 0;
        }
    }

private:
    float x_ = 0;
    float y_ = 0;
    float vx_ = 0;
    float vy_ = 0;
    Color color_ = Color::Blue;
    int hitsLeft_ = 1;
    bool carried_ = false;
    bool thrown_ = false;
    static constexpr float kHalf = 8.0f, kFallAccel = 1.0f, kFallMax = 4.0f;               // [C] / half width [I]
    static constexpr float kBounceStop = 1.0f, kBounceX = 0.7f, kBounceY = -0.5f;          // [C] v7.8-2023 exe
};

}  // namespace mvr
