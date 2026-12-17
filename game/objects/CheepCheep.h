#pragma once
#include <cstdint>
#include <functional>
#include "game/physics/TileCollision.h"

namespace mvr {

// 3011 / 3012 swim. 3013 / 3014 leap from below the screen through terrain.
// Original: CheepCheep (case 0xbc3), RedCheepCheep (case 0xbc4).
// ctor @ 0x00569dc0 / 0x0056a890, frame vf223 @ 0x00569ec0 / 0x0056aa00,
// swim speed @ 0x0056a960 (DAT_007abdc0 = 0.25 / 0.5).
// Status: confirmed unless marked.
//   frames: 3011 -> 61, 62; 3012 -> 63, 64 (confirmed)
//   swim: steady horizontal patrol at +-0.5 (or +-0.25), reversing at obstacles (confirmed)
//   B6 (Demo 2.1 CheepCheep: state 0 FUN_00473ef0, swim FUN_00473f50, fall FUN_004742d0) [C]:
//   out of water it does not swim: state 0 picks swim (0x15) only when IsInWater, else state 9, a fall with
//     vf62(0.5, 4.0) = vy += 0.5 x stage gravity, capped 4.0. Before, it swam through the air ("floating").
//   while swimming it turns where the next step would leave the water (CanSwimSafely, FUN_00474560) or hit a wall.
//   on the ground out of water it lies still [I]; back in water it swims again (FUN_00474520: in water -> state 0x15) [C].
class CheepCheep {
public:
    using CollisionFn = std::function<TileCollision(int tx, int ty)>;
    using WaterFn = std::function<bool(float x, float y)>;
    static constexpr float kFallAccel = 0.5f, kFallCap = 4.0f;  // [C] FUN_004742d0: vf62(0.5f, 4.0f)

    CheepCheep(float feetX, float feetY, int type = 3011);

    // water(x, y): is this world point in water. Empty = everywhere is water (the old patrol).
    void tick(const CollisionFn& c, float stageGravity, const WaterFn& water = {});
    bool swimming() const { return swimming_; }
    bool flyingType() const { return type_ == 3013 || type_ == 3014; }
    bool waitingToLeap() const { return flyingType() && !launched_ && !knocked_ && !gone_; }
    // Direct placements wait for the camera. Generator spawns already chose a
    // launch point, which may deliberately be below or beyond the view.
    void markPlaced() { placed_ = true; }
    bool awaitingView(float left, float top, float right, float bottom) const {
        return placed_ && waitingToLeap() && (x_ < left || x_ > right || y_ < top || y_ > bottom + 104);
    }
    void launch(float cameraCentre, unsigned offsetRoll, unsigned speedRoll);
    float vy() const { return vy_; }
    void knockAway(float fromX);

    float x() const { return x_; }
    float y() const { return y_; }
    void setPosition(float x, float y) { x_ = x; y_ = y; }  // a crate lets it out (LevelViewer::releaseCrate)
    float halfWidth() const { return 8.0f; }
    float height() const { return 16.0f; }
    int type() const { return type_; }
    int facing() const { return vx_ < 0 ? -1 : vx_ > 0 ? 1 : dir_; }
    bool knockedAway() const { return knocked_; }
    int knockAge() const { return knockAge_; }  // ticks since it was knocked away: the HD "Die" animation's timer (GH-15)
    bool gone() const { return gone_; }
    void setLevelBottom(float y) { levelBottom_ = y; }
    int frame(uint64_t tick) const;

private:
    float x_, y_;
    float vx_ = -0.5f, vy_ = 0.0f, swimSpeed_ = 0.5f;
    float levelBottom_ = 4096.0f;
    int type_ = 3011;
    int dir_ = -1;
    bool swimming_ = true;
    bool launched_ = false;
    bool knocked_ = false;
    int knockAge_ = 0;
    bool gone_ = false;
    bool placed_ = false;
};

}  // namespace mvr
