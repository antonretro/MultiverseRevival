#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace mvr {

// 3037 Cannon Ball: solid black projectile fired from Cannons.
// Original: CannonBall (v7.8 class name; Bullet case 3037 / 0xbdd).
// ctor @ 0x006a53f0, tick @ 0x006a54d0.
// Status: confirmed unless marked.
//   speed      1.5 px/frame in firing direction                                      (confirmed)
//   stomp      Stompable by Mario (bounces Mario up, defeats cannon ball)            (confirmed)
class CannonBall {
public:
    CannonBall(float x, float y, float vx, float vy)
        : x_(x), y_(y), vx_(vx), vy_(vy) {}

    float x() const { return x_; }
    float y() const { return y_; }
    float vx() const { return vx_; }
    float vy() const { return vy_; }
    bool active() const { return active_; }

    void deactivate() { active_ = false; }

    void tick() {
        if (!active_) return;
        x_ += vx_;
        y_ += vy_;
    }

    bool checkMario(float mx, float my, float mw, float mh, bool isFalling, bool& stompOut) {
        if (!active_) return false;
        const float bx1 = x_ - 7.0f, bx2 = x_ + 7.0f;
        const float by1 = y_ - 14.0f, by2 = y_;
        const float mx1 = mx - mw * 0.5f, mx2 = mx + mw * 0.5f;
        const float my1 = my - mh, my2 = my;

        if (mx2 > bx1 && mx1 < bx2 && my2 > by1 && my1 < by2) {
            if (isFalling && my <= by1 + 6.0f) {
                stompOut = true;
                deactivate();
                return true;
            }
            stompOut = false;
            return true;
        }
        return false;
    }

private:
    float x_ = 0;
    float y_ = 0;
    float vx_ = 0;
    float vy_ = 0;
    bool active_ = true;
};

// 6024 Cannon: stationary directional artillery shooting cannon balls.
// Original: Cannon (v7.8 class name; EventObjectFactory case 0x1788).
// ctor @ 0x006a4b10, vf58 (shoot) @ 0x006a4e20, properties @ 0x006a4b80.
// Status: confirmed unless marked.
//   Direction  0: Right, 1: Down-Right, 2: Down, 3: Down-Left,
//              4: Left, 5: Up-Left, 6: Up, 7: Up-Right                               (confirmed)
//   Interval   fires when age % (Interval * 24) == 23, Interval at least 1 (Cannon::vf42, Mario78 @0x00458xxx:
//              `iVar7 % (iVar6 * 0x18) != 0x17` returns)                                (confirmed; the old "ticks" reading was wrong)
//   Chance     0..100: after the timing test it fires only when rand % 100 <= Chance      (confirmed; Chance < rand%100 returns)
//   FireType   index into the id table at DAT_0090bb38 (v7.8-2023 exe, read with read_consts): {-1, 3037, 2023, 3022, 3047}.
//              0 (-1) fires nothing; 1 Cannon Ball; 2 id 2023 (what the cannon makes of it is not decoded: the id path in
//              Cannon::vf42 goes through an item / enemy factory test we did not trace, and Item 2023 is a plain coin that can
//              not be picked up in flight, so a cannon ball is fired [I]); 3 Bob-omb (3022); 4 = 3047, which the code
//              turns into a Bob-omb and ignites (Cannon::vf42: `if id == 0xbe7 then id = 0xbce`, then the "Ignited" call)
//              (confirmed). The default of an absent key is [unknown]; we use 1 (a cannon ball), as before.
//   Ignited    only used when the fired id is 0xbe7 (3047): the shot starts ignited      (confirmed; 3047 not built here)
//   Sound      Plays "Cannon" sound when firing                                      (confirmed)
class Cannon {
public:
    // `intervalUnits` is the Interval property (units of 24 ticks), `chance` the Chance property in percent.
    Cannon(float x, float y, int direction = 4, int intervalUnits = 3, int chance = 100, int fireType = 1, bool ignited = false)
        : x_(x), y_(y), dir_(std::clamp(direction, 0, 7)),
          interval_(std::max(1, intervalUnits) * 24), chance_(chance), fireType_(fireType), ignited_(ignited),
          rng_(static_cast<uint32_t>(x * 7919.0f + y * 104729.0f) | 1u) {}
    int chance() const { return chance_; }
    int fireType() const { return fireType_; }
    // The enemy / item id FireType stands for (DAT_0090bb38), 0 = nothing; 3047 is reported as 3047 (the viewer ignites it).
    static int shotId(int fireType) {
        static constexpr int kTable[5] = {0, 3037, 2023, 3022, 3047};
        return fireType >= 0 && fireType < 5 ? kTable[fireType] : 3037;  // out of range: a cannon ball [guess]
    }
    int shotId() const { return shotId(fireType_); }
    // The last tick's shot that is not a Cannon Ball (3022 / 3047 / 2023); the viewer builds it.
    int pendingShot() const { return pending_; }
    void clearPending() { pending_ = 0; }
    bool ignited() const { return ignited_; }

    float x() const { return x_; }
    float y() const { return y_; }
    void setPosition(float x, float y) { x_ = x; y_ = y; }  // a crate lets it out (LevelViewer::releaseCrate)
    int direction() const { return dir_; }
    int interval() const { return interval_; }
    const std::vector<CannonBall>& balls() const { return balls_; }

    // Advances cannon timer and spawns a new CannonBall when timer expires.
    bool tick() {
        for (auto& b : balls_) b.tick();
        // Remove dead balls
        balls_.erase(std::remove_if(balls_.begin(), balls_.end(),
                                    [](const CannonBall& b) { return !b.active(); }),
                     balls_.end());

        const bool due = age_ % interval_ == 23;
        ++age_;
        if (!due) return false;
        rng_ = rng_ * 1664525u + 1013904223u;  // a fixed generator: replays stay identical (the original uses its own rand)
        if (chance_ < static_cast<int>((rng_ >> 8) % 100)) return false;
        const int id = shotId();
        if (id == 0) return false;
        if (id == 3022 || id == 3047) pending_ = id; else fire();  // 3037 and 2023 [I] fire a ball
        return true;
    }

    void fire() {
        // Compute launch velocity from 8-direction cardinal/diagonal angle
        // 0=R, 1=DR, 2=D, 3=DL, 4=L, 5=UL, 6=U, 7=UR
        static constexpr float kAngles[8] = {
            0.0f, 45.0f, 90.0f, 135.0f, 180.0f, 225.0f, 270.0f, 315.0f
        };
        constexpr float kSpeed = 1.5f;
        constexpr float kDeg2Rad = 3.14159265f / 180.0f;
        const float rad = kAngles[dir_] * kDeg2Rad;
        const float vx = std::cos(rad) * kSpeed;
        const float vy = std::sin(rad) * kSpeed;

        balls_.emplace_back(x_, y_ - 8.0f, vx, vy);
    }

private:
    float x_ = 0;
    float y_ = 0;
    int dir_ = 4;
    int interval_ = 72;
    int chance_ = 100, fireType_ = 0;
    bool ignited_ = false;
    int age_ = 0, pending_ = 0;
    uint32_t rng_ = 1;
    std::vector<CannonBall> balls_;
};

}  // namespace mvr
