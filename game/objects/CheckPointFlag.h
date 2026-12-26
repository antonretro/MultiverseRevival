#pragma once
#include <cstdint>

namespace mvr {

// 6018 Checkpoint (EventObject 0x1782, class CheckPointFlag; the palette / map object 1008 places it).
// Original: CheckPointFlag (v5.22 class name). ctor @ 0x0059f770, size vf232 @ 0x0059f9e0, frame vf223 @ 0x0059fa70,
// touch vf32 @ 0x0059fb30. Status: confirmed unless marked.
//   property     Direction (0, 1, 2 = which flag animation; BonusType below)                                  (confirmed)
//   touch box    32 x 32 on the placed point (y = bottom); in the Classic pack 32 x 256 (a tall trigger
//                line)                                                                                         (confirmed; "Classic = Game+0x60 == 0" inferred)
//   touching     once: the object's timer restarts, Mario's respawn point becomes this object (vf27c of the
//                player), sound "CheckPoint" (not in the editor)                                               (confirmed)
//   frames       MapObject.sprite: Direction 0 -> 36 + (t % 12) / 4, 1 -> 39 + t % 3, 2 -> 42 + (t & 15) / 4;
//                the pole is part of the 19 x 32 frame; other values draw nothing (still works)               (confirmed)
//                ours: the 36 / 42 runs step half as often (kWaveSlow); the touched run follows the character (below)
class CheckPointFlag {
public:
    CheckPointFlag(float x, float y, int direction = 0, int bonus = 0) : x_(x), y_(y), dir_(direction), bonus_(bonus) {}

    // BonusType (Demo 2.1 FUN_005e3500 case 0x1782, on the first touch) [C]: a Mushroom's effect when he is small, one HP, all HP
    // (stages with HP), a Star's effect.
    enum Bonus { NoBonus = 0, Mushroom = 1, OneHp = 2, FullHp = 3, Star = 4 };
    int bonus() const { return bonus_; }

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
    // Demo 2.1 (FUN_004e6ca0) draws the touched flag in the toucher's colours: Luigi 158, Toad (blue) 162, a worn costume
    // 166, Peach 188, anyone else (Mario) 42; each a 4-frame run. Which character touched it is kept here (setToucherBase).
    static constexpr int kTouchedMario = 42, kTouchedLuigi = 158, kTouchedToad = 162, kTouchedCostume = 166, kTouchedPeach = 188;
    // Waving speed (ours, Anthony: "way too fast"): the original steps the idle (36..38) and touched (42..45) frames every 4
    // ticks (Demo 2.1 FUN_004e6ca0, 7.8 vf238, v5.22 vf223 - the same formula), but Demo 2.1's own MapObject.sprite has one
    // picture in each run, so its flags stand still; the 7.8 / 2019 style sheets that do wave looked hurried at that pace.
    // Each step lasts kWaveSlow times as long; the 5-tick flip (39..41) keeps the original pace.
    static constexpr int kWaveSlow = 2;
    void setToucherBase(int base) { touchedBase_ = base; }
    int touchedBase() const { return touchedBase_; }
    int frame(uint64_t tick) const {
        const int t = static_cast<int>(tick);
        const int w = t / kWaveSlow;
        const int state = touched_ ? (flipTicks_ > 0 ? 1 : 2) : dir_;
        switch (state) {
            case 1: return 39 + t % 3;
            case 2: return touchedBase_ + (w & 15) / 4;
            case 0: return 36 + (w % 12) / 4;
            default: return -1;  // any other Direction: nothing is drawn (vf223 returns -1; confirmed)
        }
    }

private:
    float x_, y_;
    int dir_;
    int bonus_ = 0;
    bool touched_ = false;
    int flipTicks_ = 0;
    int touchedBase_ = kTouchedMario;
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
