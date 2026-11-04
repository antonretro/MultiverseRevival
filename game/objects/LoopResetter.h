#pragma once

namespace mvr {

// 6060 LoopResetter (EventObject, Demo 2.1 only: demo event factory case 0x17ac, absent from the v8.3 build). Used 5 times in
// demo 7-4, next to the Loop Handlers of the castle maze (LoopHandler.h).
// Original: the demo factory only names the class and its "Index" property; the body is not named in the export.
// Status: inferred. We read the name as "forgets the flags": Mario touching it clears the Loop Flags every Loop Handler holds,
// so a maze that was walked wrongly starts over from nothing.
//   box       16 wide, 48 tall, anchored bottom-centre (ours, same band as a Loop Handler's column)
//   cooldown  36 ticks between uses (copied from LoopHandler's; ours)
class LoopResetter {
public:
    LoopResetter(float x, float y) : x_(x), y_(y) {}

    // One tick. Returns true on the tick it resets the maze.
    bool tick(bool touching) {
        bool fire = touching && cooldown_ == 0;
        if (fire) cooldown_ = kCooldown;
        if (cooldown_ > 0) --cooldown_;
        return fire;
    }
    bool touches(float l, float t, float r, float b) const { return l <= x_ + 8 && x_ - 8 <= r && t <= y_ && y_ - 48 <= b; }
    float x() const { return x_; }
    float y() const { return y_; }

    static constexpr int kCooldown = 36;

private:
    float x_, y_;
    int cooldown_ = 0;
};

}  // namespace mvr
