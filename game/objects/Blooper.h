#pragma once
#include <cstdint>
#include <functional>
#include "game/physics/TileCollision.h"

namespace mvr {

// 3010 Blooper (Bloober): erratic aquatic pursuer.
// Sinks slowly with closed tentacles, then propels diagonally upward toward Mario.
// Original: Bloober (v5.22 class name; EnemyFactory case 0xbc2).
// ctor @ 0x00569530, state change vf45 @ 0x00569640, frame vf223 @ 0x00569780,
// swim/sink speeds vf46 @ 0x00569a40, motion vf63 @ 0x00569b80 / vf64 @ 0x00569c00.
// Status: confirmed unless marked.
//   sinking: vy = 0.75 (DAT_007a671c), vx = 0 (confirmed)
//   propelling: vy = -1.5 (DAT_007c30f0), vx = +-1.5 toward Mario (DAT_00790e8c) (confirmed)
//   frames: Enemy.sprite 59 closed tentacles (sinking) / 60 open tentacles (swimming) (confirmed)
//   harmful to touch; cannot be stomped; defeated by fireballs or star (confirmed)
class Blooper {
public:
    using CollisionFn = std::function<TileCollision(int tx, int ty)>;

    Blooper(float feetX, float feetY);

    void tick(const CollisionFn& c, float stageGravity, float marioX, float marioY);
    void knockAway(float fromX);

    float x() const { return x_; }
    float y() const { return y_; }
    void setPosition(float x, float y) { x_ = x; y_ = y; }  // a crate lets it out (LevelViewer::releaseCrate)
    float halfWidth() const { return 8.0f; }
    float height() const { return 24.0f; }
    bool knockedAway() const { return knocked_; }
    int knockAge() const { return knockAge_; }  // ticks since it was knocked away: the HD "Die" animation's timer (GH-15)
    bool gone() const { return gone_; }
    void setLevelBottom(float y) { levelBottom_ = y; }
    int frame(uint64_t tick) const;

    bool isPulsing() const { return pulsing_; }

private:
    float x_, y_;
    float vx_ = 0.0f, vy_ = 0.75f;
    float levelBottom_ = 4096.0f;
    int timer_ = 0;
    bool pulsing_ = false;
    bool knocked_ = false;
    int knockAge_ = 0;
    bool gone_ = false;
};

}  // namespace mvr
