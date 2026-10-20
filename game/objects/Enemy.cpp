#include "game/objects/Enemy.h"
#include <algorithm>
#include <cmath>

namespace mvr {

static constexpr int T = 16;
static constexpr float kWalkSpeed = 0.5f;       // confirmed
static constexpr float kShellSpeed = 3.3f;      // confirmed
static constexpr float kKnockUp = -3.0f;        // confirmed
static constexpr float kMaxFall = 4.0f;         // same cap as the player (inferred)
static constexpr int kSquashTicks = 30;         // inferred: how long the flat Goomba stays
static constexpr int kKickGraceTicks = 10;      // inferred: a freshly kicked shell can't hurt the kicker

Enemy::Enemy(Kind kind, float feetX, float feetY) : kind_(kind), x_(feetX), y_(feetY) {}

float Enemy::height() const {
    if (kind_ == Kind::Goomba || isShell() || state_ == State::Squashed) return 14.0f;
    return 24.0f;  // walking Koopa (inferred from the 16x27 frame)
}

bool Enemy::harmful() const {
    switch (state_) {
        case State::Walk: return true;
        case State::ShellSliding: return kickGrace_ == 0;
        default: return false;
    }
}

int Enemy::frame(uint64_t tick) const {
    // Frames placed by eye from Enemy.sprite (see game/objects/ObjectSprites.cpp).
    const int step = static_cast<int>(tick / 8) % 2;
    switch (kind_) {
        case Kind::Goomba:
            return state_ == State::Squashed ? 2 : step;               // 0,1 walk; 2 flat
        case Kind::GreenKoopa:
            if (state_ == State::Walk) return 5 + step;               // 5,6 walk
            if (state_ == State::ShellSliding) return 7 + static_cast<int>(tick / 3) % 4;  // 7–10 spin
            return 7;                                                  // shell
        case Kind::RedKoopa:
            if (state_ == State::Walk) return 13 + step;              // 13,14 walk
            if (state_ == State::ShellSliding) return 15 + static_cast<int>(tick / 3) % 4;
            return 15;
    }
    return 0;
}

bool Enemy::stomp(float marioX) {
    switch (state_) {
        case State::Walk:
            if (kind_ == Kind::Goomba) { state_ = State::Squashed; timer_ = kSquashTicks; }
            else { state_ = State::Shell; }
            vx_ = 0;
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
    vy_ = kKnockUp;
    vx_ = (x_ >= fromX) ? 1.0f : -1.0f;
}

void Enemy::tick(const CollisionFn& c, float stageGravity) {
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
