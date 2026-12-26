#pragma once
#include <cmath>
#include <functional>
#include <vector>
#include "game/physics/TileCollision.h"

namespace mvr {

// Items that come out of blocks.
// Original (v5.22): item factory FUN_004a23c0 — 2001 StaticCoin, 2002 Mushroom, 2003 Mushroom1UP, 2004 FireFlower,
// 2005 SuperStar (confirmed). 2100 (v8.3 only) is treated as the progressive power-up (Mushroom when small,
// Fire Flower when big) — inferred from where it sits in World 1-1.
//   walk speed 1          ItemObjectBase ctor @ 0x005d8f70 sets +0x0 = 1, copied to vx    (confirmed)
//   rises out of block    vy = -0.5 while the state timer < 0x1e                          (confirmed @ 0x005d9bc0)
//   gravity               ApplyGravity(1, 4) / (0.5, 4)                                   (confirmed calls; scale inferred)
//   star bounce           inferred (-4 on landing)
//   2025 DoorKey          stays where it comes out, base gravity; frames 22-25               (confirmed class
//                         DoorKey::vfunction223 @ 0x00558260; speed inferred)
//   2024 DoorKeyCoin      a coin (DoorKeyCoin::vfunction45 @ 0x00500740 plays "Coin")        (confirmed)
//   2018-2052 power-ups   a generic Suit item (the type says which form; game/player/PowerUp.h) plus the Clock, which
//                         freezes the enemies. SuitItemBase keeps a walking item (ItemObjectBase +0x4 = 1), the flowers
//                         stay put; the Clock does not walk either (its ctor leaves +0x4 alone). Confirmed structure,
//                         frames from each class's vfunction238 (see PowerUp.h).
// Added around v7.8 (v7.8 item factory FUN_00527e80, Demo 2.1 004b8b60 cases 0x7f8-0x801; v7.8 class names):
//   2040 Heart, 2041 HeartContainer   stay where they come out (no walking), base gravity          (confirmed: no
//                                     Mushroom base; the Heart's own pop-and-auto-collect state 0x27 is not used for
//                                     block contents here: inferred)
//   2042 BoomerangFlower              moves like the Fire Flower (FlowerItemBase)                   (confirmed)
//   2047 PoisonMushroom               walks like the Mushroom (speed 1)                             (confirmed class;
//                                                                                                   speed inferred)
//   2048 / 2049 RottenMushroom        chases Mario: accel 0.1 toward him, 0.2 when going the wrong
//                                     way, max 1; flees a starred Mario; gravity 0.6 (winged 0.2),
//                                     max fall 4 (FUN_005a6300, vfunction65 @ 0x005a6ad0)           (confirmed; max 1 and
//                                                                                                   flee test inferred)
//                                     blocked by a wall on the ground: hops (state 7)               (confirmed; hop speed
//                                                                                                   -4 placed by eye)
//   frames (Item.sprite; Heart vf238 @ 0x005a4fd0, HeartContainer @ 0x005a5520, BoomerangFlower @ 0x0059c020,
//   Poison @ 0x005a6030, Rotten @ 0x005a6610 / wings vf242 @ 0x005a6740)                             (confirmed)
class Item {
public:
    enum class Kind { Coin, Mushroom, OneUp, FireFlower, Star, Heart, HeartContainer, BoomerangFlower, PoisonMushroom,
                      RottenMushroom,
                      BigCoin, Key, Suit, Clock };
    enum class State { Emerging, Active, Gone };
    using CollisionFn = std::function<TileCollision(int tx, int ty)>;

    // blockX/blockY: tile the item comes out of.
    Item(Kind kind, int blockTx, int blockTy);
    // A free item placed in the level (an Item-list entry in a cell with no block): out already, standing on that
    // cell's bottom; a placed coin stays where it is and is picked up by touch. [I]: the editor shows these and the
    // original's levels use them (loose coins), the spawn code itself was not located in the decomp.
    static Item placed(Kind kind, int tx, int ty, int type, bool still = false);
    // Handed out in the open (an NPC's ItemAfterEvent): item state 0x29 (entry @005b7340, tick FUN_005b7470, Demo 2.1) [C]: vx 0,
    // vy -4.0, half the stage gravity while it rises and all of it while it falls (at most 4 a tick); on the ground, or after 44
    // ticks while falling, it goes on as usual (a mushroom walks off, a flower stands). feetY: its feet. A coin lands and
    // waits to be picked up [I: which coin class the spawner makes is not read].
    static Item gift(Kind kind, float x, float feetY, int type, float vx = 0.0f, float vy = -4.0f);  // vx / vy: thrown (Lakitu, a launcher)
    bool isGift() const { return gift_; }
    bool isStageItem() const { return !handedOut_; }  // placed or out of a block, not from gift()
    bool isPlaced() const { return placed_; }

    // boxes: solid boxes off the tile grid (crates, TileCollision.h SolidBox): a moving item lands on them and bounces off
    // their sides like a wall (Demo 2.1: every object moves through the same sweep, which the Crate blocks) [C].
    void tick(const CollisionFn& collisionAt, float stageGravity, const std::vector<SolidBox>* boxes = nullptr);
    // Lava or poison (Demo 2.1 FUN_00564970: the Mushroom is one of its classes -> 0x4e, vx 0, vy +0.15) [C]: it sinks; at a
    // solid tile under the liquid it is gone (2.1 burns it; the item's own burnt look is not read) [I]. Only an item that moves:
    // a "stays still" item stays where the stage author put it [I].
    void sinkInLiquid() {
        // Only the walkers / bouncers (Mushrooms, 1-Up, Star): an item that stands where it is put (coins, Key, Big Coin,
        // flowers, suits, Heart Container, Clock) stays, so a Key in a lava room cannot be lost (review) [I].
        const bool mover = kind_ == Kind::Mushroom || kind_ == Kind::OneUp || kind_ == Kind::PoisonMushroom ||
                           kind_ == Kind::RottenMushroom || kind_ == Kind::Star;
        if (liquidSink_ || state_ != State::Active || still_ || !mover) return;
        liquidSink_ = true;
        vx_ = 0;
        vy_ = 0.15f;
    }
    bool sinkingInLiquid() const { return liquidSink_; }
    // Rotten Mushroom: where Mario is, and whether it should run away (star).
    void setTarget(float marioX, bool flee) { targetX_ = marioX; flee_ = flee; }
    void setWinged(bool w) { winged_ = w; }
    bool winged() const { return winged_; }
    // The stage's bottom edge (world y): an item that falls 64 px below it is gone, like Enemy::setLevelBottom. Bug #71: a
    // fixed y 4096 cut-off removed every item out of a block lower than 256 rows ("Pipes", 272 rows tall: the mushroom from
    // the ? block at row 263 rose and vanished on its first moving tick).
    void setLevelBottom(float y) { levelBottom_ = y; }
    // Hurts Mario on touch instead of being a pickup (Poison / Rotten Mushroom).
    bool harmful() const { return kind_ == Kind::PoisonMushroom || kind_ == Kind::RottenMushroom; }
    int wingFrame(uint64_t tick) const;  // Rotten (winged) wing frame, or -1
    void collect() { state_ = State::Gone; }
    // A touched KeyCoin pops up and vanishes like a coin out of a block (Demo 2.1 DoorKeyCoin state 7: vy -4.0, FUN_004bd380
    // [C]); it is no longer collectable. It is gone once it falls back to the spot it was touched in [I].
    void popUp() {
        placed_ = still_ = falling_ = winged_ = false;
        state_ = State::Active;
        vy_ = -4.0f;
        startY_ = y_ + 16.0f;  // the coin tick ends the pop at startY_ - one tile = here
    }
    bool popping() const { return kind_ == Kind::Coin && !placed_ && state_ == State::Active; }
    // A POW quake knocks a coin that hangs in its place loose: it falls and stays collectable (Demo 2.1 FUN_005836d0
    // case 5 [C]: coins on screen become falling coins).
    void shakeLoose() { if (placed_ && (kind_ == Kind::Coin || kind_ == Kind::BigCoin)) falling_ = true; }
    // Classic Mario block bump: an active item on top of a hit brick/? block hops up and reverses away from the hit.
    void bumpFromBelow(float blockCenterX) {
        if (state_ != State::Active || kind_ == Kind::Coin || kind_ == Kind::BigCoin) return;
        // Item state 0x33 (the block bump, base item handler FUN_00565770): vy -4.0 [C] (it was -3.0, the enemies' value). The
        // sender FUN_0058a210 turns vx to point away from the block's centre [C], as below.
        vy_ = -4.0f;
        onGround_ = false;
        if (vx_ != 0.0f) vx_ = (x_ < blockCenterX) ? -std::fabs(vx_) : std::fabs(vx_);
    }

    // Let out of a broken crate: item state 0x29, whose enter (@005b6f20) sets vx 0 and vy -4.0 [C]: it jumps straight up.
    // Ours: the walk speed it had is kept for when it lands (the 0x29 tick that hands it back to walking is not read).
    void popFromCrate() {
        if (state_ != State::Active) return;
        vy_ = -4.0f;
        onGround_ = false;
    }

    Kind kind() const { return kind_; }
    State state() const { return state_; }
    float x() const { return x_; }
    float y() const { return y_; }  // feet
    float halfWidth() const { return 8.0f; }  // items are 16 px wide (Lift.h claimRiders)
    // On a lift: any item that is out (not emerging from its block, not gone) is carried (Lift.h carryRiders).
    bool carriable() const { return state_ == State::Active; }
    void carry(float dx, float feetY) { x_ += dx; y_ = feetY; }
    // The block it comes out of (tile) and that block's bottom edge (world y). While Emerging, nothing of it is
    // drawn below the block, even while the block is bumped up.
    int blockTx() const { return static_cast<int>(startX_) / 16; }  // 16 px tiles
    int blockTy() const { return static_cast<int>(startY_) / 16 - 1; }
    float emergeFloor() const { return startY_; }
    // Rows to cut off the bottom of a sprite whose top is at `top` and is `h` tall so it ends at the block's bottom
    // edge, the block drawn `blockShift` px lower (a bump is negative). 0 when Active or already above it.
    int hiddenRows(float top, int h, int blockShift = 0) const {
        if (state_ != State::Emerging) return 0;
        const float over = top + h - (startY_ + blockShift);
        if (over <= 0.001f) return 0;
        const int rows = static_cast<int>(over + 0.999f);
        return rows > h ? h : rows;
    }
    bool collectable() const { return (kind_ != Kind::Coin || placed_) && state_ == State::Active; }
    int frame(uint64_t tick) const;  // frame in Item.sprite
    int age() const { return timer_; }  // ticks since it appeared (the I_ sheets' own clock, 2.1 item +0xe8 [I])
    // The level's item type it came from (e.g. 2800 Mystery shroom / 2801+N a set costume: a Kind::Mushroom that
    // gives a costume, game/player/Costume.h). 0 = not set.
    void setType(int type) { type_ = type; }
    int type() const { return type_; }
    // Coins a Big Coin (2037 / 2038 / 2039) is worth: 10 / 30 / 50 (BigCoin class; confirmed, see Item.cpp). 0 for the rest.
    int coinValue() const { return kind_ == Kind::BigCoin ? (type_ == 2038 ? 30 : type_ == 2039 ? 50 : 10) : 0; }

private:
    void moveX(const CollisionFn& c);
    void moveY(const CollisionFn& c);
    const std::vector<SolidBox>* boxes_ = nullptr;  // this tick's solid boxes (only read inside tick)

    Kind kind_;
    int type_ = 0;
    State state_ = State::Emerging;
    bool falling_ = false;  // shakeLoose()
    bool gift_ = false;     // gift(): still flying out
    bool handedOut_ = false;
    int giftTicks_ = 0;
    float walkVx_ = 0.0f;   // the walk it takes up after gift()
    float x_, y_, vx_ = 1.0f, vy_ = 0, startY_, startX_;
    float levelBottom_ = 4096.0f - 64.0f;  // setLevelBottom; the default keeps the old 4096 cut-off
    int timer_ = 0;
    int hopCount_ = 0;  // winged hop: 0, 1 small, 2 big (tick)
    bool onGround_ = false, blocked_ = false;
    bool inCeiling_ = false;  // came out into a solid tile above its block: walks out of it (A-134)
    bool winged_ = false, flee_ = false;
    bool liquidSink_ = false;  // in lava / poison (sinkInLiquid)
    bool placed_ = false;  // placed()
    bool still_ = false;   // placed(still): no walk, no fall until collected (the level's "MVRStill", ours)
    float targetX_ = 0;
};

}  // namespace mvr
