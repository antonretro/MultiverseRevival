#pragma once

namespace mvr {

// 6029 Goal Post: two posts with a bar that slides up and down between them; touching the bar ends the stage, worth more
// the higher it is.
// Original: GoalPost (EventFactory case 0x178d) ctor @ 0x005a3730, size vf232 @ 0x005a3820, touch vf208 @ 0x005a3850,
// bar move vf49 @ 0x005a3a50, tick vf32 @ 0x005a3b10, draw vf40 @ 0x005a3d10; GameStateHitGoalPost (0x28) vf3
// @ 0x005094f0, vf4 @ 0x005095e0. Status: confirmed unless marked.
//   size         48 x 144 (0x30 x 0x90); posts are 9 segments of MapObject.sprite 77 (left) / 79 (right), 16 px from the
//                centre, with caps 76 / 78 on top (at y - 144); the bar is frame 80                                  (confirmed)
//   bar          offset starts at 0 (the bottom) moving -2.0 per tick (DAT_00790eb4, up); at the top (offset <= -128,
//                DAT_007d6e8c) it turns around, at the bottom (offset > 0) it turns again                            (confirmed)
//   touch        Mario's box meets the bar's strip: y + offset - 6 .. y + offset (DAT_007a22f4 = 6)                   (confirmed; the x extent, the 48-wide box, inferred)
//   score        int(100 * (-offset) / 144) * 100 (a score object 0x1389 at the bar)                                  (confirmed arithmetic)
//   then         BGM "HitGoalPost" (GameStateHitGoalPost), the stage ends 450 ticks (0x1c2) later                    (confirmed numbers)
class GoalPost {
public:
    GoalPost(float x, float y) : x_(x), y_(y) {}
    void tick() {
        if (hit_) return;
        if (speed_ <= 0 && speed_ != 0 && offset_ <= kTop) speed_ = -speed_;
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
    bool hit() const { return hit_; }
    static constexpr float kTop = -128.0f, kSpeed = -2.0f, kHeight = 144.0f;
    static constexpr int kEndTicks = 450;

private:
    float x_, y_, offset_ = 0, speed_ = kSpeed;
    bool hit_ = false;
};

}  // namespace mvr
