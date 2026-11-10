#pragma once
#include <algorithm>
#include <cstdint>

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

    void setCarried(bool c) { carried_ = c; if (c) { vx_ = 0; vy_ = 0; } }
    void setPosition(float x, float y) { x_ = x; y_ = y; }

    // Throws the POW block with initial horizontal and vertical velocity
    void throwBlock(float vx, float vy) {
        carried_ = false;
        vx_ = vx;
        vy_ = vy;
    }

    // Ticks physics and checks for ground impact. Returns true if ground impact triggered earthquake.
    bool tick(float gravity, float floorY) {
        if (carried_ || isSpent()) return false;

        bool slammed = false;
        if (vx_ != 0.0f || vy_ != 0.0f || y_ < floorY) {
            x_ += vx_;
            vy_ += gravity;
            y_ += vy_;

            if (y_ >= floorY) {
                y_ = floorY;
                vx_ = 0.0f;
                vy_ = 0.0f;
                // Ground impact triggers quake!
                slammed = triggerQuake();
            }
        }
        return slammed;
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
};

}  // namespace mvr
