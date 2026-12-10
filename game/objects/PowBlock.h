#pragma once
#include <cstdint>
#include "game/objects/CarryBody.h"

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
    using SolidFn = CarryBody::SolidFn;

    PowBlock(float x, float y, Color color = Color::Blue)
        : color_(color), hitsLeft_(color == Color::Red ? 3 : 1) { body_.x = x; body_.y = y; }

    float x() const { return body_.x; }
    float y() const { return body_.y; }
    Color color() const { return color_; }
    int hitsLeft() const { return hitsLeft_; }
    bool isSpent() const { return hitsLeft_ <= 0; }
    bool isCarried() const { return body_.carried; }
    bool isAirborne() const { return body_.airborne(); }

    void setCarried(bool c) { if (c) { body_.hold(); thrown_ = false; } else body_.carried = false; }
    void setPosition(float x, float y) { body_.x = x; body_.y = y; }
    bool thrown() const { return thrown_; }

    // Lets go of the POW. `slam` is the throw flag `this[1].field_0x4` of v7.8 PowBlock::vfunction53 @00459660: set by
    // the kick messages 0x37 / 0x6d / 0x56, cleared by 0x6b [C]; a put-down never sets it [I]. Only a POW with the flag
    // set slams when it lands (vfunction131 sends 0x70 when the flag is set [C]).
    void throwBlock(float vx, float vy, bool slam = true) {
        body_.release(vx, vy);
        thrown_ = slam;
    }

    // Motion: CarryBody (v7.8 PowBlock vfunction101 / 131 [C]). On landing with the throw flag set it enters state 0x70
    // (vfunction54: vx = vy = 0) whose tick vfunction158 @00459e50 plays "Cannon" and hits every grounded enemy [C];
    // without it, it bounces. Before the tile probe it fell to `floorY` only, so a placed or put-down POW dropped to
    // the stage bottom and slammed there (contact-fixes hand-over, 2026-12-02).
    // Returns true when a landing triggered the quake.
    bool tick(float gravity, float floorY, const SolidFn& solid = nullptr) {
        if (isSpent() || !body_.move(gravity, floorY, solid)) return false;
        if (thrown_) {  // state 0x70: stop and slam
            thrown_ = false;
            body_.vx = body_.vy = 0.0f;
            return triggerQuake();
        }
        body_.bounce();
        return false;
    }

    // Triggered on ground impact or head bonk from below
    // Demo 2.1's POW quake [C]: its n-th kill in one quake scores this (FUN_005cb060; table at 0xc32f80 / 0xc33070, the
    // 9th and later are the 10000 entry, which gives a 1UP here [I]).
    static int comboScore(int n) {
        constexpr int kScore[] = {100, 200, 400, 500, 1000, 2000, 4000, 8000};
        return n < 8 ? kScore[n] : 10000;
    }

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
    CarryBody body_;
    Color color_ = Color::Blue;
    int hitsLeft_ = 1;
    bool thrown_ = false;
};

}  // namespace mvr
