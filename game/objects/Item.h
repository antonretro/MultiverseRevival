#pragma once
#include <functional>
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
class Item {
public:
    enum class Kind { Coin, Mushroom, OneUp, FireFlower, Star };
    enum class State { Emerging, Active, Gone };
    using CollisionFn = std::function<TileCollision(int tx, int ty)>;

    // blockX/blockY: tile the item comes out of.
    Item(Kind kind, int blockTx, int blockTy);

    void tick(const CollisionFn& collisionAt, float stageGravity);
    void collect() { state_ = State::Gone; }

    Kind kind() const { return kind_; }
    State state() const { return state_; }
    float x() const { return x_; }
    float y() const { return y_; }  // feet
    bool collectable() const { return kind_ != Kind::Coin && state_ == State::Active; }
    int frame(uint64_t tick) const;  // frame in Item.sprite
    // The level's item type it came from (e.g. 2800 Mystery shroom / 2801+N a set costume: a Kind::Mushroom that
    // gives a costume, game/player/Costume.h). 0 = not set.
    void setType(int type) { type_ = type; }
    int type() const { return type_; }

private:
    void moveX(const CollisionFn& c);
    void moveY(const CollisionFn& c);

    Kind kind_;
    int type_ = 0;
    State state_ = State::Emerging;
    float x_, y_, vx_ = 1.0f, vy_ = 0, startY_;
    int timer_ = 0;
    bool onGround_ = false;
};

}  // namespace mvr
