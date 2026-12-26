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
//   throw: frames 69 idle, 70 preparing throw (confirmed)
//   ThrowType: index into the table at 0x00c9d490 (throwId), default 12 = Spiny [C, Demo 2.1]
//   throw timing [C, Demo 2.1]: waiting, each tick has a 1 in 30 chance to start; he throws on tick 16 if fewer than 3 (coins: 20)
//     of that thing are out, else he goes back to tick 1 and keeps trying; at tick 128 he waits again. The thing leaves with vx 0
//     and vy -2 (Spiny) or -3 (the rest), facing Mario.
//   defeat: stomp or fireball knocks Lakitu out and drops empty Cloud 8002 (confirmed)
class Lakitu {
public:
    using CollisionFn = std::function<TileCollision(int tx, int ty)>;

    struct Output {
        int throwId = 0;  // what he throws this tick (0 = nothing)
        float throwVy = 0.0f;
        bool dropCloud = false;
        float cloudX = 0, cloudY = 0;
    };

    Lakitu(float x, float y);

    // out: how many of what he throws are out in the stage right now.
    Output tick(float stageGravity, float marioX, int out = 0);
    static constexpr int kDefaultThrow = 12, kThrowTick = 16, kThrowEnd = 128, kMaxOut = 3, kMaxCoins = 20, kStartChance = 30;
    static int throwId(int throwType) {  // -1 = he throws nothing
        static constexpr int kTable[16] = {-1, 2002, 2003, 2004, 2005, 2018, 2023, 3001, 3002, 3004, 3009, 3017, 3018, -1, 3022, 3047};
        return throwType >= 0 && throwType < 16 ? kTable[throwType] : -1;
    }
    void setThrowType(int t) { throwType_ = t; }
    int throwId() const { return throwId(throwType_); }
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
    int throwType_ = kDefaultThrow;
    uint32_t rng_ = 1;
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
