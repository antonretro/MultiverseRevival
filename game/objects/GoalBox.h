#pragma once
#include <algorithm>
#include <cstdint>

namespace mvr {

// 6028 Goal Box: Super Mario Bros. 3 spinning roulette card stage finish.
// Original: GoalBox (v7.8 class name; EventObjectFactory case 0x178c).
// ctor @ 0x0045a6a0, vf38 @ 0x0045a720, hit handling @ 0x005ff680 (GameStateHitGoalBox).
// Status: confirmed unless marked.
//   cards      Mushroom (2002), Fire Flower (2004), Super Star (2005)                (confirmed)
//   cycle      flips every 8 ticks ((tick / 8) % 3)                                  (confirmed)
//   box size   16 x 16 px (tile aligned)                                             (confirmed)
//   hit        on Mario touch, locks card, spawns card floating up (vy = -1.0)       (confirmed)
//              and triggers stage clear fanfare                                      (confirmed)
class GoalBox {
public:
    enum class Card { Mushroom = 0, Flower = 1, Star = 2 };

    GoalBox(float x, float y) : x_(x), y_(y) {}

    float x() const { return x_; }
    float y() const { return y_; }
    bool hit() const { return hit_; }
    Card card() const { return card_; }
    float cardY() const { return cardY_; }

    void tick(uint64_t tickCount) {
        if (!hit_) {
            card_ = static_cast<Card>((tickCount / 8) % 3);
        } else {
            // Card floats upward when hit (GoalBox.c:249: 0xbf800000 = -1.0f vy)
            cardY_ -= 1.0f;
            cardTimer_++;
        }
    }

    // Returns true if Mario touched the box and triggered stage clear
    bool checkHit(float mx, float my, float mw, float mh) {
        if (hit_) return false;
        // Box hitbox: 16x16 centred at (x, y - 8) or from top-left (x - 8, y - 16, x + 8, y)
        const float bx1 = x_ - 8.0f, bx2 = x_ + 8.0f;
        const float by1 = y_ - 16.0f, by2 = y_;
        const float mx1 = mx - mw * 0.5f, mx2 = mx + mw * 0.5f;
        const float my1 = my - mh, my2 = my;

        if (mx2 > bx1 && mx1 < bx2 && my2 > by1 && my1 < by2) {
            hit_ = true;
            cardY_ = y_ - 16.0f;
            return true;
        }
        return false;
    }

    // Frame index for rendering: 0 = Mushroom, 1 = Flower, 2 = Star
    int cardFrame() const {
        return static_cast<int>(card_);
    }

private:
    float x_ = 0;
    float y_ = 0;
    bool hit_ = false;
    Card card_ = Card::Mushroom;
    float cardY_ = 0;
    int cardTimer_ = 0;
};

}  // namespace mvr
