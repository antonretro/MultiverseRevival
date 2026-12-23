#pragma once
#include <cstdint>
#include <functional>
#include "game/physics/TileCollision.h"

namespace mvr {

// 3016 Lakitu: cloud-riding enemy tracking Mario from above, throwing Spinies.
// Original: Lakitu (v5.22 class name; EnemyFactory case 0xbc8).
// ctor @ 0x0056c880, frame vf223 @ 0x0056d2c0, defeated/drops cloud vf45 @ 0x0056cba0 (spawns 0x1f42 = 8002).
// Status: confirmed unless marked.
//   hover: floats above Mario, tracking Mario's X at up to 1.5 px/tick (confirmed)
//   throw: timer drops Spiny (3018); frames 69 idle, 70 preparing throw (confirmed)
//   defeat: stomp or fireball knocks Lakitu out and drops empty Cloud 8002 (confirmed)
class Lakitu {
public:
    using CollisionFn = std::function<TileCollision(int tx, int ty)>;

    struct Output {
        bool dropSpiny = false;
        bool dropCloud = false;
        float cloudX = 0, cloudY = 0;
    };

    Lakitu(float x, float y);

    Output tick(float stageGravity, float marioX);
    void knockAway(float fromX);

    float x() const { return x_; }
    float y() const { return y_; }
    void setPosition(float x, float y) { targetY_ += y - y_; x_ = x; y_ = y; }  // a crate lets it out (LevelViewer::releaseCrate)
    float halfWidth() const { return 8.0f; }
    float height() const { return 24.0f; }
    int facing() const { return facing_; }
    bool knockedAway() const { return knocked_; }
    int knockAge() const { return knockAge_; }  // ticks since it was knocked away: the HD "Die" animation's timer (GH-15)
    bool gone() const { return gone_; }
    void setLevelBottom(float y) { levelBottom_ = y; }
    int frame(uint64_t tick) const;

private:
    float x_, y_, targetY_;
    float vx_ = 0.0f, vy_ = 0.0f;
    float levelBottom_ = 4096.0f;
    int facing_ = -1;
    int timer_ = 0;
    int throwTimer_ = 0;
    bool knocked_ = false;
    int knockAge_ = 0;
    bool gone_ = false;
};

// 8002 Lakitu's Cloud: rideable vehicle.
// Original: Vehicle type 0x1f42 = 8002.
// Lets Mario fly freely for a limited duration (~600 ticks) before puffing away.
class LakituCloud {
public:
    LakituCloud(float x, float y, int lifetime = 600)
        : x_(x), y_(y), timeLeft_(lifetime) {}

    void tick(bool occupied, float moveX, float moveY);
    // A loose Cloud Item must survive the trip to its part of the stage.
    void waitForRider() { waitingForRider_ = true; }

    float x() const { return x_; }
    float y() const { return y_; }
    void setX(float x) { x_ = x; }  // stopped by the flagpole's invisible wall
    float halfWidth() const { return 10.0f; }
    float height() const { return 16.0f; }
    bool occupied() const { return occupied_; }
    void setOccupied(bool o) { occupied_ = o; }
    int timeLeft() const { return timeLeft_; }
    bool expired() const { return timeLeft_ <= 0; }
    int frame(uint64_t tick) const;

private:
    float x_, y_;
    int timeLeft_ = 600;
    bool occupied_ = false;
    bool waitingForRider_ = false;
};

}  // namespace mvr
