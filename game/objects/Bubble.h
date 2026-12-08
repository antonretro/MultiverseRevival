#pragma once
#include <cmath>
#include <cstdint>
#include <functional>

namespace mvr {

// Bubble Flower bubble (Demo 2.1 only: neither v5.22 nor v7.8 has the Bubble class or the MarioBubble sheet).
// Demo 2.1 class Bubble, object 0xfb4 (enemy/bullet factory FUN_0044ca60 case 0xfb4; vftable 0x00bb65a4). [C] unless marked:
//   Shot       Mario power state 0x17 (Bubble), Run (FUN_005d68a0): refused while Mario's heat counter (+0x150) is over 20;
//              a shot adds 30, the counter drops 1 a tick (FUN_005d2330), so one bubble at once and then one every 30
//              ticks while Run is mashed. Throw pose 16 ticks (+0x130 = 0x10), sound "BubbleBlow".
//              Start speed: Mario's x speed if he moves the way he faces, else 0 (shot param +0x1c, Bubble init FUN_0045f050).
//   Flight     state 4 entry (FUN_0045f320): vx = vx * 0.5 (if not 0) + 1.5 forward, vy = 0.5.
//              state 4 tick (FUN_0045f410): while |vx| < 1.0, vy = (vy + r) * 0.5 with r = (rand * rand % 200) / 100 - 1.0
//              (a wobble that floats it); after 30 ticks vx *= 0.95 while |vx| > 0.3. Armed at tick 30 (+0x14c); popped
//              after tick 240 (state 0x4a).
//   Catch      touching an enemy while empty (FUN_0045fd90, collision group 8): one that answers vtable +0x46c (Goomba,
//              Koopa, Buzzy, Bullet Bill, Piranha but 0xbcc, Hammer Bros, Lakitu...; EnemyObjectBase @00478e10: when its
//              +0x7c is 0) goes inside (enemy state 0x8d) and the bubble slows to vx * 0.25. Others (Spiny, Thwomp, Bowser,
//              a shell...: @0044e200) pop the bubble, except the ones that let it through (+0x470: Boo, Eerie, Stretch).
//   Coin       20 ticks after the catch (+0x148 counts them, FUN_0045f2c0) the enemy is gone and a coin (ThrownCoin 0x7e7)
//              is inside instead, or the item the enemy carried (+0x130 when it is not 2000).
//   Pop        state 0x4a (FUN_0045f800): "BubblePop" at tick 0; at tick 4 a coin inside is Mario's (player vtable +0x36c,
//              EffectCoin 0x138a at the bubble), an item inside hops out (vy -2.0, state 9), an enemy still inside is let
//              go (state 0x29). Frames 0xa0 (ticks 0-3) and 0xa1 (FUN_00460620).
//   Popped by  an armed bubble touching Mario (group 2) or hitting a wall (collision flag bit 0) (FUN_0045f1b0) [C calls,
//              which group is Mario I]; Mario landing on an armed bubble (vtable +0x3e8 answers the armed flag; Mario's
//              ground test FUN_005cee70) gives a stomp bounce off it [I].
//   Frames     Effect.sprite 0x9b (ticks < 15), 0x9c (< 30), then 0x9d..0x9f, 16 ticks each (FUN_00460620).
class Bubble {
public:
    enum class Content { None, Enemy, Coin };
    static constexpr int kArmTick = 30, kLifeTicks = 240, kCoinAfter = 20, kPopTicks = 8, kPopPayTick = 4;
    static constexpr int kHeatLimit = 20, kHeatPerShot = 30, kThrowPose = 16;
    static constexpr float kForward = 1.5f, kStartVy = 0.5f, kCatchSlow = 0.25f, kDrag = 0.95f, kDragMin = 0.3f;

    // x, y: the sprite origin (its feet-ish point; the frames hang their circle above it). dir = Mario's facing.
    Bubble(float x, float y, int dir, float marioVx) : x_(x), y_(y), dir_(dir < 0 ? -1 : 1) {
        float v = (marioVx * dir_ > 0.0f) ? marioVx : 0.0f;  // only a speed the way he faces
        if (v != 0.0f) v *= 0.5f;
        vx_ = v + kForward * dir_;
        vy_ = kStartVy;
    }

    // One tick of flight. rnd: the caller's rand() (0..32767). solid(px, py): a solid tile at that world point.
    void tick(uint32_t rnd1, uint32_t rnd2, const std::function<bool(float, float)>& solid) {
        if (popping_) { ++popTick_; return; }
        const int t = age_++;
        if (content_ == Content::Enemy && ++contentTicks_ >= kCoinAfter) { content_ = Content::Coin; coinNow_ = true; }
        if (std::fabs(vx_) < 1.0f) {
            const float r = static_cast<float>((rnd1 % 32768u) * (rnd2 % 32768u) % 200u) / 100.0f - 1.0f;
            if (vy_ != r) vy_ = (vy_ + r) * 0.5f;
        }
        if (t > kArmTick && std::fabs(vx_) > kDragMin) vx_ *= kDrag;
        if (t == kArmTick) armed_ = true;
        // Tiles: the bubble moves with the objects' tile collision (FUN_00564d20); a side hit pops it (collision flag bit 0,
        // FUN_0045f1b0 [C call; that bit 0 is the side I]); floor / ceiling only stop its vertical drift [I].
        x_ += vx_;
        const float r = radius() - 2.0f;
        if (solid && solid(cx() + (vx_ >= 0 ? r : -r), cy())) pop();
        y_ += vy_;
        if (solid && vy_ != 0.0f && solid(cx(), cy() + (vy_ > 0 ? r : -r))) { y_ -= vy_; vy_ = 0.0f; }
        if (t > kLifeTicks) pop();
    }

    // The enemy went inside (the caller keeps it at centre()).
    void catchEnemy() { content_ = Content::Enemy; contentTicks_ = 0; vx_ *= kCatchSlow; }
    // The enemy inside turned into a coin this tick (once): the caller removes the enemy.
    bool takeCoinNow() { const bool c = coinNow_; coinNow_ = false; return c; }
    void pop() { if (!popping_) { popping_ = true; popStart_ = true; popTick_ = 0; armed_ = false; } }
    // True once after the pop began (its "BubblePop").
    bool takePopStart() { const bool p = popStart_; popStart_ = false; return p; }
    // Pop tick 4: what was inside is handed out (once).
    bool payNow() const { return popping_ && popTick_ == kPopPayTick; }
    bool done() const { return popping_ && popTick_ >= kPopTicks; }

    bool popping() const { return popping_; }
    int popTick() const { return popTick_; }
    bool armed() const { return armed_; }
    bool empty() const { return content_ == Content::None; }
    Content content() const { return content_; }
    int age() const { return age_; }
    float x() const { return x_; }
    float y() const { return y_; }
    float vx() const { return vx_; }
    float vy() const { return vy_; }
    // Effect.sprite frame (FUN_00460620).
    int frame() const {
        if (popping_) return popTick_ > 7 ? 0xa1 : 0xa0 + (popTick_ & 7) / 4;
        if (age_ < 15) return 0x9b;
        if (age_ < 30) return 0x9c;
        return 0x9d + (age_ % 48) / 16;
    }
    // The circle drawn by that frame (Effect.sprite rects/offsets: 14 px at oy 10, 22 at 17, 28-32 at 24), for touches.
    float radius() const { return age_ < 15 ? 7.0f : age_ < 30 ? 11.0f : 14.0f; }
    float cx() const { return x_; }
    float cy() const { return y_ - (age_ < 15 ? 3.0f : age_ < 30 ? 6.0f : 8.0f); }

private:
    float x_, y_, vx_ = 0, vy_ = 0;
    int dir_ = 1;
    int age_ = 0;
    bool armed_ = false, popping_ = false, popStart_ = false, coinNow_ = false;
    int popTick_ = 0;
    Content content_ = Content::None;
    int contentTicks_ = 0;
};

}  // namespace mvr
