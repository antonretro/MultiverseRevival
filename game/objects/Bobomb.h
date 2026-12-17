#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace mvr {

// 3022 Bob-omb: walking explosive sentry that ignites and detonates.
// Original: Bobomb (v7.8 class name; Enemy case 3022 / 0xbce).
// ctor @ 0x006a8e00, properties @ 0x006a8f10, stomp/ignite @ 0x006a91c0 (vf53), explosion @ 0x006a96a0.
// Status: confirmed unless marked.
//   Ignition   stomp or fire ignites fuse; fuse burns for ~180 ticks (3 sec)          (confirmed)
//   Flashing   flashes between normal and red/white while ignited                    (confirmed)
//   Carrying   can be picked up and thrown while fuse is burning                     (confirmed)
//   Explosion  plays "Cannon" sound, destroys blocks & enemies within radius         (confirmed)
class Bobomb {
public:
    enum class State { Walk, Ignited, Exploding, Dead, KnockedAway };

    Bobomb(float x, float y, bool ignited = false, bool facingLeft = true)
        : x_(x), y_(y), state_(ignited ? State::Ignited : State::Walk),
          faceLeft_(facingLeft), vx_(facingLeft ? -0.5f : 0.5f) {}

    float x() const { return x_; }
    float y() const { return y_; }
    float vx() const { return vx_; }
    float vy() const { return vy_; }
    State state() const { return state_; }
    bool isIgnited() const { return state_ == State::Ignited; }
    bool isExploding() const { return state_ == State::Exploding; }
    bool isDead() const { return state_ == State::Dead; }
    bool isKnockedAway() const { return state_ == State::KnockedAway; }
    bool defeated() const { return state_ == State::Dead || state_ == State::KnockedAway; }  // clear conditions
    bool isCarried() const { return carried_; }
    bool walking() const { return state_ == State::Walk && !carried_; }
    void turnFromEnemy() { if (walking()) { vx_ = -vx_; faceLeft_ = vx_ < 0; } }
    int fuse() const { return fuse_; }

    void setFuse(int ticks) { fuse_ = ticks; }  // ours: a custom enemy's OnDie Bobomb lights a 1-tick fuse
    void setCarried(bool c) { carried_ = c; if (c) { vx_ = 0; vy_ = 0; } }
    void setPosition(float x, float y) { x_ = x; y_ = y; }

    void ignite() {
        if (state_ == State::Walk) {
            state_ = State::Ignited;
            fuse_ = 180;
            vx_ = 0;
        }
    }

    // A hit of type 2 (message 0x4a: a fireball, a block bumped from below), Demo 2.1 [C]: the hurt gate FUN_0047ee10 lets
    // type 2 through for a normal Bob-omb; a lit one (state 0x97) takes only type 6, so it ignores the hit (returns false).
    // On a hit (handler FUN_0047cc70): state 9 = knocked away: it flips and falls off the stage, no fuse, no explosion
    // (FUN_0047d900). Only for the sources 0xfa1 / 0xbcc / 0xfa7 (the fireball among them) does the handler also set
    // vx = the source's vx x 0.2 (DAT_00c325b0) and vy = -1.0; for any other source (a bumped block) vx / vy stay as they
    // were [C]: `fromProjectile` false.
    bool hitType2(float sourceVx, bool fromProjectile = true) {
        if (state_ != State::Walk || carried_) return false;
        state_ = State::KnockedAway;
        if (fromProjectile) {
            vx_ = sourceVx * 0.2f;
            vy_ = -1.0f;
        }
        return true;
    }

    // A kicked shell (kind 5): the hurt gate FUN_0047ee10 takes it unless lit (0x97), and FUN_0047cc70 case 0x4a hands kind 5
    // to the base reaction FUN_005aabf0: flipped off the stage, vy = -3, pushed away from the source [C].
    bool knockAway(float fromX) {
        if (state_ != State::Walk || carried_) return false;
        state_ = State::KnockedAway;
        vx_ = x_ >= fromX ? 1.0f : -1.0f;
        vy_ = -3.0f;
        return true;
    }

    void throwBomb(float vx, float vy) {
        carried_ = false;
        vx_ = vx;
        vy_ = vy;
    }

    template <typename CollisionFn>
    bool tick(const CollisionFn& collide, float gravity, float stageFloor = 1000.0f) {
        if (state_ == State::Dead) return false;
        tickCount_++;
        if (state_ == State::KnockedAway) {  // falls through everything (state 9) [C]; gone once well below the stage [I]
            x_ += vx_;
            vy_ += gravity;
            y_ += vy_;
            if (y_ > stageFloor + 48.0f) state_ = State::Dead;
            return false;
        }

        if (state_ == State::Exploding) {
            if (++explosionTimer_ >= 20) {
                state_ = State::Dead;
            }
            return false;
        }

        if (state_ == State::Ignited) {
            if (--fuse_ <= 0) {
                state_ = State::Exploding;
                explosionTimer_ = 0;
                return true;  // Trigger explosion
            }
        }

        if (carried_) return false;

        // Walk / flight physics
        x_ += vx_;
        if (state_ == State::Walk) {
            const int checkTileX = static_cast<int>((faceLeft_ ? (x_ - 8.0f) : (x_ + 8.0f)) / 16.0f);
            const int checkTileY = static_cast<int>((y_ - 8.0f) / 16.0f);
            if (collide(checkTileX, checkTileY)) {
                faceLeft_ = !faceLeft_;
                vx_ = faceLeft_ ? -0.5f : 0.5f;
            }
        } else if (vx_ != 0.0f) {
            // Lit, kicked or thrown: a wall stops it and bounces it back at half speed (it used to slide straight through
            // walls after a stomp: only the walking state looked ahead). Checked at the body's middle and its feet row.
            const float lead = x_ + (vx_ > 0.0f ? 8.0f : -8.0f);
            const int tx = static_cast<int>(std::floor(lead / 16.0f));
            if (collide(tx, static_cast<int>(std::floor((y_ - 8.0f) / 16.0f))) || collide(tx, static_cast<int>(std::floor((y_ - 1.0f) / 16.0f)))) {
                x_ -= vx_;
                vx_ = -vx_ * 0.5f;
                faceLeft_ = vx_ < 0.0f;
            }
        }

        // Gravity: lands on a solid tile under its feet (the stage floor is only the last stop). It used to fall straight to
        // stageFloor (the stage height), so a Bob-omb placed on the ground sank out of reach at once (ship 62 carry check).
        const auto tileAtFeet = [&](float feet) {
            return collide(static_cast<int>(std::floor(x_ / 16.0f)), static_cast<int>(std::floor(feet / 16.0f)));
        };
        if (y_ < stageFloor && !(vy_ >= 0.0f && tileAtFeet(y_))) {
            vy_ += gravity;
            const float prevY = y_;
            y_ += vy_;
            if (vy_ > 0.0f && tileAtFeet(y_ - 0.01f) && !tileAtFeet(prevY - 0.01f)) {
                y_ = std::floor((y_ - 0.01f) / 16.0f) * 16.0f;  // the top of the tile it fell into
                vy_ = 0.0f;
                vx_ *= 0.8f;
            } else if (y_ >= stageFloor) {
                y_ = stageFloor;
                vy_ = 0.0f;
                vx_ *= 0.8f;
            }
        }
        return false;
    }

    // Mario interaction: stomp ignites it and bounces Mario; walking into lit bomb picks it up / kicks it
    bool checkMario(float mx, float my, float mw, float mh, bool isFalling, bool& stompBounce, bool& hurtMario) {
        if (state_ == State::Dead || state_ == State::Exploding || state_ == State::KnockedAway || carried_) return false;
        stompBounce = false;
        hurtMario = false;

        const float bx1 = x_ - 8.0f, bx2 = x_ + 8.0f;
        const float by1 = y_ - 16.0f, by2 = y_;
        const float mx1 = mx - mw * 0.5f, mx2 = mx + mw * 0.5f;
        const float my1 = my - mh, my2 = my;

        if (mx2 > bx1 && mx1 < bx2 && my2 > by1 && my1 < by2) {
            if (state_ == State::Walk) {
                if (isFalling && my <= by1 + 6.0f) {
                    stompBounce = true;
                    ignite();
                    return true;
                }
                hurtMario = true;
                return true;
            } else if (state_ == State::Ignited) {
                // Mario kicks / interacts with ignited bomb
                vx_ = (mx < x_) ? 3.0f : -3.0f;
                vy_ = -2.0f;
                return true;
            }
        }
        return false;
    }

    int frameIndex() const {
        if (state_ == State::Exploding) return 195;  // explosion cloud
        if (state_ == State::Ignited) {
            // Flash red/white when fuse is low
            const int flashRate = fuse_ < 60 ? 4 : 8;
            const int flash = (tickCount_ / flashRate) & 1;
            return 190 + flash;
        }
        // Walking frames 188, 189
        const int step = (tickCount_ >> 3) & 1;
        return 188 + step;
    }

private:
    float x_ = 0;
    float y_ = 0;
    float vx_ = -0.5f;
    float vy_ = 0;
    State state_ = State::Walk;
    bool faceLeft_ = true;
    bool carried_ = false;
    int fuse_ = 180;
    int explosionTimer_ = 0;
    uint64_t tickCount_ = 0;
};

}  // namespace mvr
