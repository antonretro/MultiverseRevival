#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace mvr {

// 6041 Light Block: portable glowing block that illuminates dark levels.
// Original: Demo 2.1 LightBlock [C] (recovery/export/MarioDemo21/decomp/_vtables/LightBlock.c: light tick vf45 @004f7430,
// draw vf55 @004f72a0, light radius getter vf334 @004bb2e0 read by the stage light pass FUN_005840b0).
// v7.8: ctor @ 0x006a77d0, vf43 (lighting) @ 0x006a7980, vf2 (properties) @ 0x006a7820.
// Status: confirmed unless marked.
//   Radius     light radius while on (96 px in our darkness pass; 2.1's own scale is 40 + a small wobble [I])
//   SubType    0 "Small & Carriable" 16 x 16: falls, is picked up and kicked like the POW block and the P-Switch (v7.8
//              vfunction53 / 101 / 131: the same messages and the same bounce); 1 "Big & Static" 32 x 32 at twice the size,
//              never moves (vf203 / vf248; both names are 2.1's own) [C]
//   Held       lights 50 px further, the big one 10 px further (v7.8 vf43: + 0x32 in the held state 0x6b, + 10) [C]
//   Solid      Mario stands on both (vf201 / vf193, the P-Switch's answer) [C]
class LightBlock {
public:
    LightBlock(float x, float y, float radius = 96.0f)
        : x_(x), y_(y), radius_(radius) {}

    float x() const { return x_; }
    float y() const { return y_; }
    float radius() const { return radius_; }
    bool isCarried() const { return carried_; }

    void setCarried(bool c) { carried_ = c; if (c) vx_ = vy_ = 0.0f; }
    void setBig(bool b) { big_ = b; }
    bool big() const { return big_; }
    float half() const { return big_ ? 16.0f : 8.0f; }
    float left() const { return x_ - half(); }
    float right() const { return x_ + half(); }
    float top() const { return y_ - half() * 2.0f; }
    float bottom() const { return y_; }
    float vx() const { return vx_; }
    void stopX() { vx_ = 0.0f; }
    void release(float vx, float vy) { carried_ = false; vx_ = vx; vy_ = vy; }
    void setPosition(float x, float y) { x_ = x; y_ = y; }

    // Glow (Demo 2.1 LightBlock vf45 @004f7430 / draw vf55 @004f72a0 [C]; v7.8 vf43 @ 0x00460790 / vf48 @ 0x004605d0 is the
    // same). `lit` 0..100 starts at 0 and each tick moves 30 % of the way (DAT_00c325bc = 0.3 [C]) to 100 while the block is
    // on, to 0 while off, truncated to a whole number. LightingCycle (the object's own field +0x144, default 0 [C]) picks
    // when it is on from the stage frame counter t (+0x36c, from 0 each stage run): 0 always; 1 t % 240 < 120;
    // 2 t % 240 >= 120; 3..6 the quarter (t % 480) / 120 == cycle - 3; anything else never [C].
    // Light radius (+0x13c, starts at 0): eases each tick toward the on radius while on and toward 0 while off; a gap
    // under 22 moves 1 px, a larger one 10 % of the gap (DAT_00c32590 = 0.1) [C]. So an off block lights nothing.
    // Drawn: below 100 the dark frame 0x83 and over it the lit frame 0x82 at alpha lit * 255 / 100; at 100 only 0x82 [C].
    void setCycle(int c) { cycle_ = c; }
    int lit() const { return lit_; }
    bool on(int64_t t) const {
        if (t < 0) t = 0;
        switch (cycle_) {
        case 0: return true;
        case 1: return t % 240 < 120;
        case 2: return t % 240 >= 120;
        case 3: case 4: case 5: case 6: return (t % 480) / 120 == cycle_ - 3;
        default: return false;
        }
    }
    int lightRadius() const { return lightRadius_; }
    void tickLight(int64_t t) {
        const bool isOn = on(t);
        if (isOn) {
            if (lit_ <= 99) lit_ = static_cast<int>(static_cast<float>(100 - lit_) * 0.3f + static_cast<float>(lit_));
        } else if (lit_ >= 1) {
            lit_ = static_cast<int>(static_cast<float>(lit_) - static_cast<float>(lit_) * 0.3f);
        }
        const int target = isOn ? static_cast<int>(radius_) + (carried_ ? 50 : 0) + (big_ ? 10 : 0) : 0;
        const int gap = target - lightRadius_;
        if (gap != 0) {
            if ((gap < 0 ? -gap : gap) < 22) lightRadius_ += gap > 0 ? 1 : -1;
            else lightRadius_ = static_cast<int>(static_cast<float>(gap) * 0.1f + static_cast<float>(lightRadius_));
        }
    }

    // Fall. Demo 2.1 builds the Light Block with the Crate's physics flags (EventFactory case 0x1799: +0x128 = 1, +0x129 = 1,
    // +0x2d = 0, the same as the Crate, case 0x17b1; Rain / Snow use 0x101) [C], so it falls like a crate: gravity, capped at
    // 4 px a tick (StageGizmo::kCrateMaxFall [guess]), and it lands on the first solid tile under its 16 px box. x / y are the
    // bottom centre. solid(tx, ty) says whether a tile blocks (the crate rule: solid or one-way). N-15: it used to fall
    // through every tile to the stage bottom. Without a tile test (solid empty) only the stage floor stops it.
    template <class SolidFn>
    void tick(float gravity, float floorY, const SolidFn& solid) { tick(gravity, floorY, solid, [](int, int) { return false; }); }
    // `wall(tx, ty)`: the tiles that stop a kicked block sideways and from below (not the one-way ones).
    template <class SolidFn, class WallFn>
    void tick(float gravity, float floorY, const SolidFn& solid, const WallFn& wall) {
        if (carried_ || big_) return;
        const auto cell = [](float v) { return static_cast<int>(std::floor(v / 16.0f)); };
        if (vx_ != 0.0f) {
            const int side = cell(x_ + vx_ + (vx_ > 0 ? 7.99f : -8.0f));
            if (wall(side, cell(y_ - 0.01f)) || wall(side, cell(y_ - 15.0f))) vx_ = 0.0f;
            else x_ += vx_;
        }
        vy_ = std::min(vy_ + gravity, kMaxFall);
        onGround_ = false;
        float ny = y_ + vy_;
        if (vy_ < 0.0f && (wall(cell(x_ - 7.0f), cell(ny - 16.0f)) || wall(cell(x_ + 7.0f), cell(ny - 16.0f)))) {
            vy_ = 0.0f;
            ny = y_;
        }
        if (vy_ > 0.0f) {
            const int row = static_cast<int>(std::floor(ny / 16.0f));
            const int c0 = static_cast<int>(std::floor((x_ - 8.0f) / 16.0f)), c1 = static_cast<int>(std::floor((x_ + 8.0f - 0.01f) / 16.0f));
            // Only a row the bottom enters this tick: a block placed inside a tile does not snap up out of it.
            if (row * 16.0f >= y_ - 0.01f)
                for (int c = c0; c <= c1; ++c)
                    if (solid(c, row)) {
                        y_ = row * 16.0f;
                        land();
                        return;
                    }
        }
        y_ = ny;
        if (y_ >= floorY) {
            y_ = floorY;
            land();
        }
    }
    void tick(float gravity, float floorY) {
        tick(gravity, floorY, [](int, int) { return false; });
    }
    // Stack on a solid box (another Light Block, a Crate) the block's bottom entered this tick from above; the 81fbc680 crate
    // rule: no settle without a vertical move, and boxes it already overlapped before the move (placed overlapping) are left
    // alone. prevY = y before this tick's tick().
    void settleOn(float prevY, float l, float t, float r, float b) {
        if (carried_ || big_ || y_ == prevY) return;
        if (!(x_ - 8.0f < r - 0.01f && x_ + 8.0f > l + 0.01f && y_ - 16.0f < b && y_ > t)) return;
        if (std::min(prevY, b) - std::max(prevY - 16.0f, t) > 0.01f) return;  // inside it already
        if (y_ - 8.0f < (t + b) * 0.5f) {
            y_ = t;
            if (vy_ > 0.0f) land();
            onGround_ = true;
        }
    }
    bool onGround() const { return onGround_; }
    void restOn(float top) { y_ = top; vy_ = 0.0f; onGround_ = true; }  // carried by what it stands on
    static constexpr float kMaxFall = 4.0f;

private:
    // A kicked block bounces, one that only fell stops (v7.8 vfunction131, the law of CarryBody::bounce) [C].
    void land() {
        if (vx_ != 0.0f && vy_ > 1.0f) {
            vx_ *= 0.7f;
            vy_ *= -0.5f;
        } else {
            vx_ = vy_ = 0.0f;
        }
        onGround_ = true;
    }

    float x_ = 0;
    float y_ = 0;
    float vx_ = 0;
    bool big_ = false;
    float vy_ = 0;
    float radius_ = 96.0f;
    bool carried_ = false;
    bool onGround_ = false;
    int cycle_ = 0;
    int lit_ = 0;
    int lightRadius_ = 0;
};

}  // namespace mvr
