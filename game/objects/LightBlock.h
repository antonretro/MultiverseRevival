#pragma once
#include <algorithm>
#include <cstdint>

namespace mvr {

// 6041 Light Block: portable glowing block that illuminates dark levels.
// Original: LightBlock (v7.8 class name; EventObjectFactory case 0x1799).
// ctor @ 0x006a77d0, vf43 (lighting) @ 0x006a7980, vf2 (properties) @ 0x006a7820.
// Status: confirmed unless marked.
//   Radius     circular light radius (default 96 px)                                 (confirmed)
//   Carry      Pick up and throw mechanics matching POW blocks                       (confirmed)
class LightBlock {
public:
    LightBlock(float x, float y, float radius = 96.0f)
        : x_(x), y_(y), radius_(radius) {}

    float x() const { return x_; }
    float y() const { return y_; }
    float radius() const { return radius_; }
    bool isCarried() const { return carried_; }

    void setCarried(bool c) { carried_ = c; }
    void setPosition(float x, float y) { x_ = x; y_ = y; }

    void tick(float gravity, float floorY) {
        if (carried_) return;
        if (y_ < floorY) {
            vy_ += gravity;
            y_ += vy_;
            if (y_ >= floorY) {
                y_ = floorY;
                vy_ = 0.0f;
            }
        }
    }

private:
    float x_ = 0;
    float y_ = 0;
    float vy_ = 0;
    float radius_ = 96.0f;
    bool carried_ = false;
};

}  // namespace mvr
