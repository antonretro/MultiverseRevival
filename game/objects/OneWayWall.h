#pragma once
#include <algorithm>
#include <cstdint>

namespace mvr {

// 6025 One-Way Wall: allows passing through in one direction, blocks in the opposite direction.
// Original: OneWayWall (v5.22 class name; EventFactory case 0x1789).
// ctor @ 0x005a0c50, size vf232 @ 0x005a0e00, frame vf223 @ 0x005a0e30, collision vf175 @ 0x005a0d70, draw vf40 @ 0x005a0e80.
// Status: confirmed unless marked.
//   size       32 x 32 px (0x20 x 0x20, vfunction232)                                       (confirmed)
//   direction  0: Right (0°), 1: Down (90°), 2: Left (180°), 3: Up (270°) (vfunction40)      (confirmed)
//   frames     Design.sprite 69..73 ((tick % 40) / 8 + 0x45, vfunction223)                  (confirmed)
//   collision  blocks opposite direction (vfunction175):
//              Dir 0 (Right): blocks moving left into right edge
//              Dir 1 (Down):  blocks moving up into bottom edge
//              Dir 2 (Left):  blocks moving right into left edge
//              Dir 3 (Up):    blocks falling into top edge (one-way floor)
class OneWayWall {
public:
    OneWayWall(float x, float y, int direction = 0)
        : x_(x), y_(y), dir_(std::clamp(direction, 0, 3)) {}

    float x() const { return x_; }
    float y() const { return y_; }
    int direction() const { return dir_; }
    float angle() const {
        static constexpr float kAngles[4] = {0.0f, 90.0f, 180.0f, 270.0f};
        return kAngles[dir_];
    }

    void box(float& l, float& t, float& r, float& b) const {
        l = x_ - 16.0f;
        r = x_ + 16.0f;
        t = y_ - 32.0f;
        b = y_;
    }

    int frame(uint64_t tick) const {
        return 0x45 + static_cast<int>((tick % 40) / 8);
    }

    // GH-34, Revival feedback only. Displace the picture into the blocked side
    // once per impact, never the collision box or the editor's saved coordinates.
    void contact(bool blocked, float vx, float vy) {
        if (bumpTicks_) --bumpTicks_;
        const float inward = dir_ == 0 ? -vx : dir_ == 1 ? -vy : dir_ == 2 ? vx : vy;
        if (blocked && !touching_ && inward > 0) bumpTicks_ = 6;
        touching_ = blocked;
    }
    int bumpX() const { return (dir_ == 0 ? -1 : dir_ == 2 ? 1 : 0) * ((bumpTicks_ + 1) / 2); }
    int bumpY() const { return (dir_ == 1 ? -1 : dir_ == 3 ? 1 : 0) * ((bumpTicks_ + 1) / 2); }

    // Resolves contact against Mario. Returns true if Mario was blocked / stood on.
    bool resolveMario(float& px, float& py, float& vx, float& vy, float hw, float h, float prevX, float prevY) const {
        float wl, wt, wr, wb;
        box(wl, wt, wr, wb);
        const float ml = px - hw, mr = px + hw, mt = py - h, mb = py;
        if (mr <= wl || ml >= wr || mb <= wt || mt >= wb) return false;

        switch (dir_) {
            case 0:  // Arrow points right -> blocks leftward motion into right edge
                if (vx < 0 || prevX - hw >= wr - 2.0f) {
                    px = wr + hw;
                    if (vx < 0) vx = 0;
                    return true;
                }
                break;
            case 1:  // Arrow points down -> blocks upward motion into bottom edge
                if (vy < 0 || prevY - h >= wb - 2.0f) {
                    py = wb + h;
                    if (vy < 0) vy = 0;
                    return true;
                }
                break;
            case 2:  // Arrow points left -> blocks rightward motion into left edge
                if (vx > 0 || prevX + hw <= wl + 2.0f) {
                    px = wl - hw;
                    if (vx > 0) vx = 0;
                    return true;
                }
                break;
            case 3:  // Arrow points up -> blocks downward motion onto top edge
                if (vy >= 0 && prevY <= wt + 4.0f) {
                    py = wt;
                    vy = 0;
                    return true;
                }
                break;
        }
        return false;
    }

private:
    float x_, y_;
    int dir_;
    uint8_t bumpTicks_ = 0;
    bool touching_ = false;
};

}  // namespace mvr
