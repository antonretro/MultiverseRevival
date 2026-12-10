#pragma once
#include <cstdint>

namespace mvr {

// 6028 Goal Box: the Super Mario Bros. 3 roulette card stage finish.
// Reference: Mario 7.8 (GoalBox.c, GameStateHitGoalBox.c; constants read from its Mario.exe). Demo 2.1 has the same class.
//   cards      Mushroom, Fire Flower, Super Star, 1UP, one every 6 ticks                       [C]
//   frames     Item sheet 2 / 4 / 8 / 3; points 100 / 1000 / 4000 / 10000 (popup at +12,-16)    [C]
//   hit        card starts 6 px above the box, rises 1 px/tick; after tick 99 it slows by
//              0.05 px/tick, falls back, and at tick 150 stops                                  [C]
//   flight     see-through (alpha 0x70), flipping (width cycle of 9 ticks); then solid at 2x    [C]
//   size       16 x 16 px hit box (ours, tile aligned)
class GoalBox {
public:
    enum class Card { Mushroom = 0, Flower = 1, Star = 2, OneUp = 3 };
    static constexpr int kFlightTicks = 150;
    static constexpr int kCycleTicks = 6;

    GoalBox(float x, float y) : x_(x), y_(y) {}

    float x() const { return x_; }
    float y() const { return y_; }
    bool hit() const { return hit_; }
    Card card() const { return card_; }
    float cardY() const { return hit_ ? cardY_ : y_ - 6.0f; }
    int flightTicks() const { return t_; }
    bool flying() const { return hit_ && t_ < kFlightTicks; }
    bool rising() const { return flying() && vy_ < 0.0f; }

    void tick(uint64_t tickCount) {
        if (!hit_) {
            card_ = static_cast<Card>((tickCount / kCycleTicks) % 4);
        } else if (t_ < kFlightTicks) {
            cardY_ += vy_;
            if (t_ > 99) vy_ += 0.05f;
            if (++t_ == kFlightTicks) vy_ = 0.0f;
        }
    }

    // Returns true if Mario touched the box and triggered stage clear
    bool checkHit(float mx, float my, float mw, float mh) {
        if (hit_) return false;
        const float bx1 = x_ - 8.0f, bx2 = x_ + 8.0f;
        const float by1 = y_ - 16.0f, by2 = y_;
        const float mx1 = mx - mw * 0.5f, mx2 = mx + mw * 0.5f;
        const float my1 = my - mh, my2 = my;

        if (mx2 > bx1 && mx1 < bx2 && my2 > by1 && my1 < by2) {
            hit_ = true;
            cardY_ = y_ - 6.0f;
            vy_ = -1.0f;
            return true;
        }
        return false;
    }

    int cardFrame() const {  // Item sheet frame
        static constexpr int kFrame[4] = {2, 4, 8, 3};
        return kFrame[static_cast<int>(card_)];
    }
    int cardPoints() const {
        static constexpr int kPoints[4] = {100, 1000, 4000, 10000};
        return kPoints[static_cast<int>(card_)];
    }
    // Card picture: width / height factors and opacity.
    float cardScaleX() const {
        static constexpr float kFlip[9] = {1.0f, 0.85f, 0.65f, 0.25f, 0.01f, 0.25f, 0.55f, 0.85f, 1.0f};
        return flying() ? kFlip[t_ % 9] : hit_ ? 2.0f : 1.0f;
    }
    float cardScaleY() const { return hit_ && !flying() ? 2.0f : 1.0f; }
    uint8_t cardAlpha() const { return flying() ? 0x70 : 0xff; }

private:
    float x_ = 0;
    float y_ = 0;
    bool hit_ = false;
    Card card_ = Card::Mushroom;
    float cardY_ = 0, vy_ = 0;
    int t_ = 0;
};

}  // namespace mvr
