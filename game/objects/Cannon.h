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
//   Interval   ticks between firing (default 180 ticks = 3 sec)                      (confirmed)
//   Sound      Plays "Cannon" sound when firing                                      (confirmed)
class Cannon {
public:
    Cannon(float x, float y, int direction = 4, int interval = 180)
        : x_(x), y_(y), dir_(std::clamp(direction, 0, 7)),
          interval_(std::max(30, interval)),
          timer_(interval) {}

    float x() const { return x_; }
    float y() const { return y_; }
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

        if (--timer_ <= 0) {
            timer_ = interval_;
            fire();
            return true;
        }
        return false;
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
    int interval_ = 180;
    int timer_ = 180;
    std::vector<CannonBall> balls_;
};

}  // namespace mvr
