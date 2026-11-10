#pragma once
#include <cstdint>

namespace mvr {

// 6018 Checkpoint (EventObject 0x1782, class CheckPointFlag; the palette / map object 1008 places it).
// Original: CheckPointFlag (v5.22 class name). ctor @ 0x0059f770, size vf232 @ 0x0059f9e0, frame vf223 @ 0x0059fa70,
// touch vf32 @ 0x0059fb30. Status: confirmed unless marked.
//   property     Direction (0, 1, 2 = which flag animation; the editor also has BonusType)                    (confirmed; BonusType not read)
//   touch box    32 x 32 on the placed point (y = bottom); in the Classic pack 32 x 256 (a tall trigger
//                line)                                                                                         (confirmed; "Classic = Game+0x60 == 0" inferred)
//   touching     once: the object's timer restarts, Mario's respawn point becomes this object (vf27c of the
//                player), sound "CheckPoint" (not in the editor)                                               (confirmed)
//   frames       MapObject.sprite: Direction 0 -> 36 + (t % 12) / 4, 1 -> 39 + t % 3, 2 -> 42 + (t & 15) / 4;
//                the pole is part of the 19 x 32 frame; other values draw nothing (still works)               (confirmed)
class CheckPointFlag {
public:
    CheckPointFlag(float x, float y, int direction = 0) : x_(x), y_(y), dir_(direction) {}

    float x() const { return x_; }
    float y() const { return y_; }
    int direction() const { return dir_; }
    bool touched() const { return touched_; }
    void touch() {
        if (!touched_) {
            touched_ = true;
            flipTicks_ = 5;
        }
    }
    void activate() {
        touched_ = true;
        flipTicks_ = 0;
    }
    void tick() {
        if (flipTicks_ > 0) --flipTicks_;
    }
    float boxTop(bool classic) const { return y_ - (classic ? 256.0f : 32.0f); }
    bool touches(float l, float t, float r, float b, bool classic) const {
        return l <= x_ + 16 && x_ - 16 <= r && t <= y_ && boxTop(classic) <= b;
    }
    int frame(uint64_t tick) const {
        const int t = static_cast<int>(tick);
        const int state = touched_ ? (flipTicks_ > 0 ? 1 : 2) : dir_;
        switch (state) {
            case 1: return 39 + t % 3;
            case 2: return 42 + (t & 15) / 4;
            case 0: return 36 + (t % 12) / 4;
            default: return -1;  // any other Direction: nothing is drawn (vf223 returns -1; confirmed)
        }
    }

private:
    float x_, y_;
    int dir_;
    bool touched_ = false;
    int flipTicks_ = 0;
};

// 6021 Start Point Sign and 6022 Sign: arrow signs, decoration only.
// Original: StartPointSignArrow (EventObject 0x1785, draw vf40 @ 0x0059e9f0) and SignArrow (0x1786, draw vf40 @
// 0x0059ece0). Status: confirmed unless marked.
//   Start Point Sign   MapObject.sprite 64 (a post with a banner, 37 x 43) on the placed point        (confirmed)
//   Sign               MapObject.sprite 65 (the 28 x 18 arrow), turned SignDirection * 45 degrees; the
//                      property is read as "SignDirection" (default 0)                                  (confirmed; turning around the
//                                                                                                         sprite's own origin inferred)
struct SignArrow {
    float x, y;
    int direction;  // SignDirection 0..7
    float angle() const { return static_cast<float>(direction) * 45.0f; }
    static constexpr int kFrame = 65, kStartFrame = 64;
};

}  // namespace mvr
