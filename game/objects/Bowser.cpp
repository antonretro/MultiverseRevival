#include "game/objects/Bowser.h"
#include <algorithm>
#include <cmath>

namespace mvr {

static constexpr int T = 16;

void BowserFire::tick() {
    if (!alive_) return;
    ++age_;
    x_ += kSpeed * dir_;
    if (y_ > targetY_) y_ -= 1.0f;
    else if (y_ < targetY_) y_ += 1.0f;
    if (std::fabs(y_ - targetY_) < 1.0f) y_ = targetY_;
    if (x_ < -64 || x_ > 1e6f || y_ > 8192) alive_ = false;
}

Bowser::Bowser(float feetX, float feetY, bool canFire, bool canHammer, bool powerUp, int realType, bool classic, unsigned seed)
    : x_(feetX), y_(feetY), postX_(feetX), classic_(classic), canFire_(canFire), canHammer_(canHammer), powerUp_(powerUp),
      realType_(realType), seed_(seed) {}

// MSVC rand(), the original's source.
unsigned Bowser::rand() {
    seed_ = seed_ * 214013u + 2531011u;
    return (seed_ >> 16) & 0x7fff;
}

float Bowser::nextFireTarget() { return y_ - (static_cast<float>(rand() & 3) * 16.0f - 12.0f); }

bool Bowser::hurt(int damage) {
    if (state_ == State::Dying || state_ == State::Gone) return false;
    hp_ -= powerUp_ ? damage / 2 : damage;
    flash_ = kFlash;
    if (hp_ >= 1) return false;
    state_ = State::Dying;
    held_ = false;
    holdingHammer_ = false;
    vx_ = 0;
    vy_ = -3.0f;  // DAT_007917dc (confirmed)
    deadAge_ = 0;
    return true;
}

int Bowser::frame() const {
    if (state_ == State::Dying || state_ == State::Gone) {
        switch (realType_) {  // the enemy he was dressed as (vf223 @ 0x00568070)
            case 1: return 0;
            case 2: return 7;
            case 10: return 0x3b;
            case 15: return 0x60;
            case 16: return 0x45;
            case 17: return 0x24;
            case 18: return 0x15;
            default: return 0x68 + ((deadAge_ / 8) & 1);
        }
    }
    const bool mouth = state_ == State::Breath;
    return (mouth ? 0x6a : 0x68) + ((age_ / 16) & 1);
}

Bowser::Output Bowser::tick(const CollisionFn& c, float stageGravity, float marioX) {
    Output out;
    if (state_ == State::Gone) return out;
    if (flash_ > 0) --flash_;
    if (state_ == State::Dying) {
        ++deadAge_;
        vy_ = std::min(vy_ + stageGravity, kMaxFall);
        y_ += vy_;
        if (y_ > levelBottom_ + 64) state_ = State::Gone;
        return out;
    }
    facing_ = x_ <= marioX ? 1 : -1;
    if (held_) return out;  // standing in the air while the bridge goes
    ++age_;

    // Breath trigger (FUN_00567a20): only while walking on the ground.
    if (canFire_ && state_ == State::Walk && !airborne_) {
        const unsigned n = classic_ ? 0xa0u : 0x3cu;
        if (rand() % n == 0) { state_ = State::Breath; age_ = 0; vx_ = 0; }
    }

    if (state_ == State::Breath) {
        if (age_ == 0x3c) out.fire = true;
        if (age_ >= (classic_ ? 0x78 : 0x50)) { state_ = State::Walk; age_ = 0; }
        vx_ = 0;
    } else {
        // Walk (vf52): decide the way every 4th tick, hop every 10th.
        if (!airborne_ && age_ % 10 == 0 && rand() % 8 == 0) {
            vy_ = (classic_ ? -2.0f : -4.0f) * (powerUp_ ? 1.5f : 1.0f);
            airborne_ = true;
            onGround_ = false;
        }
        if (age_ % 4 == 0) {
            if (x_ <= postX_ - kPostLeft || rand() % 10 == 0) goRight_ = true;
            else if (x_ > postX_ + kPostRight || rand() % 10 == 0) goRight_ = false;
        }
        vx_ = goRight_ ? kWalkSpeed : -kWalkSpeed;
    }

    // Hammers (FUN_00567ad0): not while breathing.
    if (canHammer_ && state_ != State::Breath) {
        if (ham_ == 0) holdingHammer_ = true;
        switch (ham_) {
            case 8:
                if (holdingHammer_) { out.hammer = true; holdingHammer_ = false; }
                break;
            case 9:
            case 0x20:
                if ((rand() & 7) != 0 && hamCount_ < 8) { ham_ = 0; ++hamCount_; }
                break;
            case 0x100: ham_ = 0; hamCount_ = 0; break;
            default: break;
        }
        if (ham_ > 0 || holdingHammer_) ++ham_;
    }

    moveX(c);
    vy_ = std::min(vy_ + (classic_ ? kClassicGravity : stageGravity * 0.5f), kMaxFall);
    moveY(c);
    if (onGround_) airborne_ = false;
    if (y_ > levelBottom_ + 64) state_ = State::Gone;
    return out;
}

void Bowser::moveX(const CollisionFn& c) {
    if (vx_ == 0) return;
    x_ += vx_;
    const float edge = vx_ > 0 ? x_ + halfWidth() - 0.01f : x_ - halfWidth();
    const int tx = static_cast<int>(std::floor(edge / T));
    for (int ty = static_cast<int>(std::floor((y_ - height()) / T)); ty <= static_cast<int>(std::floor((y_ - 0.01f) / T)); ++ty)
        if (c(tx, ty) == TileCollision::Solid) {
            x_ = vx_ > 0 ? tx * T - halfWidth() : (tx + 1) * T + halfWidth();
            goRight_ = !goRight_;
            return;
        }
}

void Bowser::moveY(const CollisionFn& c) {
    const float prevY = y_;
    y_ += vy_;
    onGround_ = false;
    if (vy_ < 0) return;
    const int ty = static_cast<int>(std::floor(y_ / T));
    for (int tx = static_cast<int>(std::floor((x_ - halfWidth()) / T)); tx <= static_cast<int>(std::floor((x_ + halfWidth() - 0.01f) / T)); ++tx) {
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
