#pragma once

namespace mvr {

// 6029 Goal Post: two posts with a bar that slides up and down between them; touching the bar ends the stage, worth more
// the higher it is.
// Original: GoalPost (EventFactory case 0x178d) ctor @ 0x005a3730, size vf232 @ 0x005a3820, touch vf208 @ 0x005a3850,
// bar move vf49 @ 0x005a3a50, tick vf32 @ 0x005a3b10, draw vf40 @ 0x005a3d10; GameStateHitGoalPost (0x28) vf3
// @ 0x005094f0, vf4 @ 0x005095e0. Status: confirmed unless marked.
//   size         48 x 144 (0x30 x 0x90); posts are 9 segments of MapObject.sprite 77 (left) / 79 (right), 16 px from the
//                centre, with caps 76 / 78 on top (at y - 144); the bar is frame 80                                  (confirmed)
//   bar          offset starts at 0 (the bottom) moving -2.0 per tick (DAT_00790eb4, up); past the top (offset < -128,
//                DAT_007d6e8c) it turns around, at the bottom (offset > 0) it turns again                            (confirmed)
//                Demo 2.1 (wins): GoalPost ctor @ _global.c:148801 speed 0xc0000000 = -2.0; move FUN_004ea610 turns when
//                offset < -128 (DAT_00c32b70; "<= && !=", so the bar reaches -130) and offset > 0, speed * -1.0 [C]. So
//                2 px every 60 Hz tick from -130 to +2 (real SMW: 1 px a frame; Demo 2.1's numbers kept).
//   drawing      ours: the bar is drawn between its last two ticks (savePrev / drawOffset, like engine/core/Interp.h), so
//                at Monitor / Unlimited frame rates and with the interpolated camera it glides instead of stepping.
//   touch        Mario's box meets the bar's strip: y + offset - 6 .. y + offset (DAT_007a22f4 = 6)                   (confirmed; the x extent, the 48-wide box, inferred)
//   score        int(100 * (-offset) / 144) * 100 (a score object 0x1389 at the bar)                                  (confirmed arithmetic)
//   then         BGM "HitGoalPost" (GameStateHitGoalPost), the stage ends 450 ticks (0x1c2) later                    (confirmed numbers)
class GoalPost {
public:
    GoalPost(float x, float y) : x_(x), y_(y) {}
    void tick() {
        if (hit_) return;
        if (speed_ < 0 && offset_ < kTop) speed_ = -speed_;  // Demo 2.1 FUN_004ea610: offset <= -128 && offset != -128
        if (speed_ > 0 && offset_ > 0) speed_ = -speed_;
        offset_ += speed_;
    }
    // Mario's box. True the first time it meets the bar.
    bool touch(float l, float t, float r, float b) {
        if (hit_) return false;
        if (l <= x_ + 24 && x_ - 24 <= r && t <= y_ + offset_ && y_ + offset_ - 6 <= b) { hit_ = true; return true; }
        return false;
    }
    int score() const { return static_cast<int>(100.0f * (-offset_) / 144.0f) * 100; }
    float x() const { return x_; }
    float y() const { return y_; }
    float barY() const { return y_ + offset_; }
    float offset() const { return offset_; }
    // Draw interpolation (ours): savePrev() at the start of every play tick; drawOffset(alpha) is the bar's offset between
    // that tick and this one (alpha 0..1 of the way). A tick where it did not move (hit, a stage-end sequence) draws still.
    void savePrev() { prevOffset_ = offset_; }
    float drawOffset(double alpha) const {
        const float a = static_cast<float>(alpha < 0 ? 0 : alpha > 1 ? 1 : alpha);
        return prevOffset_ + (offset_ - prevOffset_) * a;
    }
    bool hit() const { return hit_; }
    static constexpr float kTop = -128.0f, kSpeed = -2.0f, kHeight = 144.0f;
    static constexpr int kEndTicks = 450;

private:
    float x_, y_, offset_ = 0, speed_ = kSpeed, prevOffset_ = 0;
    bool hit_ = false;
};

}  // namespace mvr
