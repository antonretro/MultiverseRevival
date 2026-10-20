#pragma once
#include <functional>
#include <vector>
#include "game/physics/TileCollision.h"

namespace mvr {

// Goomba / Galoomba / Koopa (green + red) — walking, stomping, shells.
// Original (v5.22): Goomba @ 0x0055d6c0…, Turtle @ 0x0055f640… (RTTI class names; enemy factory FUN_0049fae0).
//   walk speed ±0.5            Goomba::vfunction46 @ 0x0055ded0, Turtle::vfunction46 @ 0x00560f70   (confirmed)
//   starts facing left         constructor sets direction flag +0xc0 = 1                               (confirmed)
//   kicked shell ±3.3          Turtle::vfunction261 @ 0x00562750                                      (confirmed)
//   knocked away: vy = -3      Goomba/Turtle::vfunction45 "Kicked"                                    (confirmed)
//   gravity/hitboxes/timers    inferred until the movement base class (GameObjectBase) is rebuilt
class Enemy {
public:
    enum class Kind { Goomba, GreenKoopa, RedKoopa };
    enum class State { Walk, Squashed, Shell, ShellSliding, KnockedAway, Gone };

    using CollisionFn = std::function<TileCollision(int tx, int ty)>;

    Enemy(Kind kind, float feetX, float feetY);

    void tick(const CollisionFn& collisionAt, float stageGravity);

    // Mario landed on it. Returns true if Mario should bounce.
    bool stomp(float marioX);
    // Mario touched a resting shell from the side: kick it away from him.
    void kick(float marioX);
    // Hit by a sliding shell (or anything that knocks enemies away).
    void knockAway(float fromX);

    Kind kind() const { return kind_; }
    State state() const { return state_; }
    bool active() const { return active_; }
    void activate() { active_ = true; }
    void setLevelBottom(float y) { levelBottom_ = y; }  // removed once it falls this far below
    bool harmful() const;            // touching it hurts Mario
    bool isShell() const { return state_ == State::Shell || state_ == State::ShellSliding; }
    int kickGrace() const { return kickGrace_; }

    float x() const { return x_; }
    float y() const { return y_; }
    float vx() const { return vx_; }
    float halfWidth() const { return 7.0f; }
    float height() const;

    int frame(uint64_t tick) const;  // frame index in Enemy.sprite
    // Koopa frames in Enemy.sprite are drawn facing right, Goomba frames facing left (the sheet has no FaceDirection
    // data). Status: confirmed by eye on the sheet.
    bool flipX() const {
        if (state_ != State::Walk) return false;
        return kind_ == Kind::Goomba ? vx_ > 0 : vx_ < 0;
    }
    bool flipY() const { return state_ == State::KnockedAway; }

private:
    void moveX(const CollisionFn& c);
    void moveY(const CollisionFn& c);
    bool groundAhead(const CollisionFn& c) const;

    Kind kind_;
    State state_ = State::Walk;
    float x_, y_, vx_ = -0.5f, vy_ = 0;
    float levelBottom_ = 4096;
    bool onGround_ = false, active_ = false;
    int timer_ = 0, kickGrace_ = 0;
};

}  // namespace mvr
