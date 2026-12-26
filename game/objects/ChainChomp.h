#pragma once
#include <functional>
#include "game/physics/TileCollision.h"

namespace mvr {

// 3021 Chain Chomp: a ball on a chain that hops about its stake and lunges at Mario; it cannot be stomped or burnt.
// Original: ChainChomp (v5.22 class name; EnemyFactory case 0xbcd) ctor @ 0x0056fe10, properties vf2 @ 0x0056ffa0,
// hurt-by table vf181 @ 0x005700d0, state change vf45 @ 0x00570170, frame vf223 @ 0x00570a60, bounce vf115
// @ 0x00570ed0 (second half), lunge vf136, waiting vf50 @ 0x005715a0, free walk vf52 @ 0x00571690, chain limit
// FUN_00570800, chain links FUN_005719d0; ChainChompStake (case 0xbd4) ctor @ 0x0056 (stake). Status: confirmed unless marked.
//   properties   PowerUp, ChainedToStake (default true), Winged                                                         (confirmed names)
//   stake        a ChainChompStake (frame 0x44) is made at the chomp's own place; the chain anchors 2 px above it      (confirmed)
//   chain        4 links (frame 0x43), 12 px apart at most; the chomp stops dead (vx = vy = 0) more than 48 px from the
//                anchor (measured from y - 4); at 64 px the chain snaps, "Kicked", and it runs free                    (confirmed numbers)
//   waiting      (state 4, vf52 @ 0x00571690; B6 fix) real hops: off the ground gravity 1.0 x stage gravity, capped 4.0
//                (vf62(1.0, 4.0)); on the ground vy = -2.0, so it hops on every landing; at the chain limit it heads back
//                to the stake at +-1.0; a missing floor tile ahead (the stake's row, 4 px past its edge) turns it round;
//                once older than 120 ticks and within 16 px of the stake it stands still (state 2)                     (confirmed)
//                The old build used vf115's sine bob (vy = -sin(2 deg * age) * 0.5, no gravity) for every chomp, so a
//                chomp hung in the air: vf115 is the Winged flutter (state 0x46, entered only when Winged is set) (confirmed)
//   standing     off the ground it falls (vf50: vf62(1.0, no cap)) unless Winged                                       (confirmed)
//   stake        the ChainChompStake settles on the ground under its spot (its vf122 snaps Y to the ground)          (inferred)
//   standing     36 ticks (age 0x24), then the lunge                                                                    (confirmed)
//   lunge target Mario's position, or with 1 in 2 odds Mario +- (rand % 100 - rand % 100) in each axis; a target below
//                the chomp is mirrored above it; v = (target - position) / 10 per axis, clamped to +-4                  (confirmed)
//   lunge length 24 ticks (age 0x18), then back to hopping                                                              (confirmed)
//   free         without a stake: walks at +-1.0 toward the way it faces, hopping (state 4), and its lunge is a hop of
//                vy -2.5 at +-1.0                                                                                       (confirmed numbers)
//   hurt         vf181: stomps and fireballs do nothing; it is only hurt by the sources 1, 5, 6, 8, 10, 11, 12 and (free
//                only) 9: here a Star-powered Mario knocks it away                                                      (table confirmed; which source is which inferred)
//   frames       Enemy.sprite 0x41 + (age % 16) / 8 hopping, 0x42 standing and lunging                                   (confirmed)
//   size         16 x 16 (sprite frames 16 x 14 / 16 x 16), centred                                                      (inferred from the frames)
class ChainChomp {
public:
    enum class State { Hop, Stand, Lunge, Dying, Gone };
    using CollisionFn = std::function<TileCollision(int tx, int ty)>;

    ChainChomp(float feetX, float feetY, bool chained = true, bool powerUp = false, unsigned seed = 3021, bool winged = false);

    void tick(const CollisionFn& c, float stageGravity, float marioX, float marioY);
    void knockAway(float fromX);

    float x() const { return x_; }
    float y() const { return y_; }
    void setPosition(float x, float y) { stakeX_ += x - x_; stakeY_ += y - y_; x_ = x; y_ = y; }  // a crate lets it out
    float halfWidth() const { return 7.0f; }
    float height() const { return 16.0f; }
    State state() const { return state_; }
    bool chained() const { return chained_; }
    // #70 (Anthony): a ground pound on the stake frees the chomp (Mario Maker way; Demo 2.1 has no such message): the chain is gone, it hops free.
    bool freeFromStake() { if (!chained_ || state_ == State::Dying || state_ == State::Gone) return false; chained_ = false; state_ = State::Hop; age_ = 0; return true; }
    bool dying() const { return state_ == State::Dying; }
    // True once after the hit that finishes it: its chain falls apart, one piece a link (FUN_0047bdb0 [C]).
    bool takeChainBreak() { const bool s = dying() && !chainBroken_; chainBroken_ = chainBroken_ || s; return s; }
    bool gone() const { return state_ == State::Gone; }
    bool harmful() const { return state_ != State::Dying && state_ != State::Gone; }
    bool powerUp() const { return powerUp_; }
    bool winged() const { return winged_; }
    bool onGround() const { return onGround_; }
    float vy() const { return vy_; }
    static constexpr float kHopVy = -2.0f, kFreeHopVy = -2.5f, kFallCap = 4.0f;
    float stakeX() const { return stakeX_; }
    float stakeY() const { return stakeY_; }
    float anchorX() const { return stakeX_; }
    float anchorY() const { return stakeY_ - 2.0f; }
    int facing() const { return facing_; }
    int age() const { return age_; }
    int frame() const;
    bool flipX() const { return facing_ < 0; }  // the frames face right; mirrored facing left (see Enemy::flipX)
    void setLevelBottom(float y) { levelBottom_ = y; }
    // Link i (0 = next to the chomp) centre.
    struct Link { float x, y; };
    const Link* links() const { return links_; }
    static constexpr int kLinks = 4;
    static constexpr float kLinkGap = 12.0f, kStopDistance = 48.0f, kBreakDistance = 64.0f;
    static constexpr int kStandTicks = 0x24, kLungeTicks = 0x18, kHopMin = 0x78;

private:
    unsigned rand();
    void moveX(const CollisionFn& c);
    void moveY(const CollisionFn& c);
    void updateLinks();
    void settleStake(const CollisionFn& c);
    int chainLimit();  // 0 slack, 1 taut (stopped dead), 2 snapped (FUN_00570800)
    float x_, y_, stakeX_, stakeY_, vx_ = 0, vy_ = 0, levelBottom_ = 4096;
    bool chained_, powerUp_, winged_ = false, onGround_ = false, falling_ = false, stakeSettled_ = false;
    State state_ = State::Hop;
    bool chainBroken_ = false;
    int age_ = 0, facing_ = -1;
    unsigned seed_;
    Link links_[kLinks];
};

}  // namespace mvr
