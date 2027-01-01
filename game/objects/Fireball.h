#pragma once
#include <functional>
#include "game/physics/TileCollision.h"

namespace mvr {

// Fire Mario's fireball.
// Original (v5.22): FireBall ctor @ 0x005b7480 sets vx = 4, vy = 4 (thrown diagonally down);
// FireBall::vfunction45 @ 0x005b75b0 sets vy = -4 when it bounces (confirmed).
// Inferred: gravity (2x stage gravity), max fall 4, explodes on walls, lives until off-screen.
class Fireball {
public:
    using CollisionFn = std::function<TileCollision(int tx, int ty)>;
    Fireball(float x, float y, int dir) : x_(x), y_(y), vx_(4.0f * dir), vy_(4.0f) {}

    // A Fire Piranha's: straight on at its own speed, gone when it runs into something (state 0x58, FUN_0044e960 [C]).
    static Fireball straight(float x, float y, float vx, float vy) {
        Fireball f(x, y, 1);
        f.vx_ = vx;
        f.vy_ = vy;
        f.straight_ = true;
        return f;
    }
    // A Fire Clown Car's small shot: the same straight flight, counted apart from Mario's own.
    static Fireball fromCar(float x, float y, float vx, float vy) {
        Fireball f = straight(x, y, vx, vy);
        f.car_ = true;
        return f;
    }
    bool carShot() const { return car_; }

    static Fireball superBall(float x, float y, int dir) {
        Fireball ball(x, y, dir);
        ball.bounces_ = 180;
        return ball;
    }
    bool ricochets() const { return bounces_ > 0; }
    void tick(const CollisionFn& c, float stageGravity);
    void pop() { alive_ = false; }

    bool alive() const { return alive_; }
    float x() const { return x_; }
    float y() const { return y_; }  // centre
    float vx() const { return vx_; }
    int frame(uint64_t tick) const { return static_cast<int>(tick / 3) % 4; }  // Bullet.sprite 0–3 (placed by eye)

private:
    float x_, y_, vx_, vy_;
    bool alive_ = true;
    int bounces_ = 0;
    bool straight_ = false, car_ = false;
};

}  // namespace mvr
