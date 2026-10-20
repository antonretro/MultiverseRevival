#include "game/objects/Enemy.h"
#include <algorithm>
#include <cmath>

namespace mvr {

static constexpr int T = 16;
static constexpr float kWalkSpeed = 0.5f;       // confirmed
static constexpr float kShellSpeed = 3.3f;      // confirmed
static constexpr float kBulletSpeed = 1.5f;     // confirmed
static constexpr float kKnockUp = -3.0f;        // confirmed
static constexpr float kMaxFall = 4.0f;         // same cap as the player (inferred)
static constexpr int kSquashTicks = 30;         // inferred: how long the flat Goomba stays
static constexpr int kKickGraceTicks = 10;      // inferred: a freshly kicked shell can't hurt the kicker
static constexpr float kPiranhaHeight = 24.0f;  // inferred from the 16x24 frames
static constexpr int kPiranhaCycle = 180;       // confirmed (0xb4)
static constexpr int kPiranhaTurn = 91;         // confirmed (0x5b)

Enemy::Enemy(Kind kind, float feetX, float feetY) : kind_(kind), x_(feetX), y_(feetY) {
    if (kind_ == Kind::Piranha) { vx_ = 0; sink_ = kPiranhaHeight + 2; }
    if (kind_ == Kind::BulletBill) vx_ = -kBulletSpeed;
}

void Enemy::activate(float marioX) {
    if (active_) return;
    active_ = true;
    if (kind_ == Kind::BulletBill && marioX > -1e8f) vx_ = (marioX > x_) ? kBulletSpeed : -kBulletSpeed;
}

float Enemy::height() const {
    if (kind_ == Kind::Piranha) return kPiranhaHeight;
    if (kind_ == Kind::GreenKoopa || kind_ == Kind::RedKoopa)
        return (state_ == State::Walk) ? 24.0f : 14.0f;  // walking Koopa is tall (16x27 frame; inferred)
    return 14.0f;
}

bool Enemy::harmful() const {
    switch (state_) {
        case State::Walk: return kind_ != Kind::Piranha || sink_ < kPiranhaHeight - 4;  // hidden piranha is harmless
        case State::ShellSliding: return kickGrace_ == 0;
        default: return false;
    }
}

bool Enemy::flipX() const {
    if (state_ != State::Walk) return false;
    switch (kind_) {
        case Kind::GreenKoopa: case Kind::RedKoopa: case Kind::Buzzy: return vx_ < 0;  // frames face right (by eye)
        case Kind::Piranha: return false;
        default: return vx_ > 0;  // Goomba, Spiny, Bullet Bill frames face left (by eye)
    }
}

int Enemy::frame(uint64_t tick) const {
    // Frames placed by eye from Enemy.sprite (244 frames, numbered contact sheet).
    const int step = static_cast<int>(tick / 8) % 2;
    const int spin = static_cast<int>(tick / 3) % 4;
    switch (kind_) {
        case Kind::Goomba:
            return state_ == State::Squashed ? 2 : step;               // 0,1 walk; 2 flat
        case Kind::GreenKoopa:
            if (state_ == State::Walk) return 5 + step;               // 5,6
            return state_ == State::ShellSliding ? 7 + spin : 7;       // 7–10 shell
        case Kind::RedKoopa:
            if (state_ == State::Walk) return 13 + step;              // 13,14
            return state_ == State::ShellSliding ? 15 + spin : 15;     // 15–18
        case Kind::Buzzy:
            if (state_ == State::Walk) return 34 + step;              // 34,35
            return state_ == State::ShellSliding ? 36 + spin : 36;     // 36–39
        case Kind::Spiny:
            return 21 + step;                                           // 21,22
        case Kind::Piranha:
            return 45 + static_cast<int>(tick / 12) % 2;               // 45,46 (mouth)
        case Kind::BulletBill:
            return 73;                                                  // single frame
    }
    return 0;
}

bool Enemy::stomp(float marioX) {
    if (!stompable()) return false;
    switch (state_) {
        case State::Walk:
            if (kind_ == Kind::Goomba) { state_ = State::Squashed; timer_ = kSquashTicks; vx_ = 0; }
            else if (hasShell()) { state_ = State::Shell; vx_ = 0; }
            else knockAway(marioX);  // Bullet Bill drops away
            return true;
        case State::ShellSliding:
            state_ = State::Shell;
            vx_ = 0;
            return true;
        case State::Shell:
            kick(marioX);
            return true;
        default:
            return false;
    }
}

void Enemy::kick(float marioX) {
    state_ = State::ShellSliding;
    vx_ = (x_ >= marioX) ? kShellSpeed : -kShellSpeed;
    kickGrace_ = kKickGraceTicks;
}

void Enemy::knockAway(float fromX) {
    state_ = State::KnockedAway;
    y_ += sink_;
    sink_ = 0;
    vy_ = kKnockUp;
    vx_ = (x_ >= fromX) ? 1.0f : -1.0f;
}

void Enemy::tick(const CollisionFn& c, float stageGravity, float marioX) {
    if (state_ == State::Gone || !active_) return;
    if (kickGrace_ > 0) --kickGrace_;

    if (state_ == State::Squashed) {
        if (--timer_ <= 0) state_ = State::Gone;
        return;
    }
    if (state_ == State::KnockedAway) {  // falls through everything
        vy_ = std::min(vy_ + stageGravity, kMaxFall);
        x_ += vx_;
        y_ += vy_;
        if (y_ > levelBottom_ + 64) state_ = State::Gone;
        return;
    }

    if (kind_ == Kind::Piranha) {
        // Up for the first half of the cycle, down for the second, 0.5 px/tick. Stays hidden while Mario is beside
        // the pipe (classic rule; inferred).
        const int t = cycle_++ % kPiranhaCycle;
        const bool marioNear = std::fabs(marioX - x_) < 24.0f;
        if (t < kPiranhaTurn) {
            if (!(marioNear && sink_ >= kPiranhaHeight)) sink_ = std::max(0.0f, sink_ - 0.5f);
        } else {
            sink_ = std::min(kPiranhaHeight + 2, sink_ + 0.5f);
        }
        return;
    }
    if (kind_ == Kind::BulletBill && state_ == State::Walk) {  // straight flight, no gravity
        x_ += vx_;
        if (x_ < -64 || x_ > 1e6f) state_ = State::Gone;
        return;
    }

    if (state_ == State::Walk && onGround_ && kind_ == Kind::RedKoopa && !groundAhead(c)) vx_ = -vx_;  // red Koopas turn at ledges

    vy_ = std::min(vy_ + stageGravity, kMaxFall);
    moveX(c);
    moveY(c);
    if (y_ > levelBottom_ + 64) state_ = State::Gone;
}

bool Enemy::groundAhead(const CollisionFn& c) const {
    const float aheadX = x_ + (vx_ > 0 ? halfWidth() + 1 : -halfWidth() - 1);
    const int tx = static_cast<int>(std::floor(aheadX / T));
    const int ty = static_cast<int>(std::floor((y_ + 1) / T));
    return c(tx, ty) != TileCollision::None;
}

void Enemy::moveX(const CollisionFn& c) {
    x_ += vx_;
    const int top = static_cast<int>(std::floor((y_ - height()) / T));
    const int bottom = static_cast<int>(std::floor((y_ - 0.01f) / T));
    const float edge = vx_ > 0 ? x_ + halfWidth() - 0.01f : x_ - halfWidth();
    const int tx = static_cast<int>(std::floor(edge / T));
    for (int ty = top; ty <= bottom; ++ty)
        if (vx_ != 0 && c(tx, ty) == TileCollision::Solid) {
            x_ = vx_ > 0 ? tx * T - halfWidth() : (tx + 1) * T + halfWidth();
            vx_ = -vx_;  // walkers and shells bounce off walls
            break;
        }
}

void Enemy::moveY(const CollisionFn& c) {
    const float prevY = y_;
    y_ += vy_;
    onGround_ = false;
    if (vy_ < 0) return;
    const int left = static_cast<int>(std::floor((x_ - halfWidth()) / T));
    const int right = static_cast<int>(std::floor((x_ + halfWidth() - 0.01f) / T));
    const int ty = static_cast<int>(std::floor(y_ / T));
    for (int tx = left; tx <= right; ++tx) {
        const TileCollision k = c(tx, ty);
        if (k == TileCollision::Solid || (k == TileCollision::SemiSolid && prevY <= ty * T + 0.01f)) {
            y_ = static_cast<float>(ty * T);
            vy_ = 0;
            onGround_ = true;
            return;
        }
    }
}

}  // namespace mvr
