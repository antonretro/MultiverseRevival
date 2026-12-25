#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include "game/physics/TileCollision.h"

namespace mvr {

// One tick of a body against the stage: side walls, one-tile steps, falling and landing (Bowser Jr., Boom Boom, Pokey, Boulder, ...). The
// rules are written up at BowserJr::collide. x is already moved by the walk; prevX is where he was before it.
struct GroundBody {
    float x = 0, y = 0, vy = 0;
    bool onGround = false;
    bool wall = false;  // a wall stopped him this tick
    bool climb = true;  // may step up a one-tile step (bosses)

    template <typename CollisionFn>
    void move(const CollisionFn& at, float gravity, float fallMax, float prevX, float halfW, float height) {
        constexpr int T = 16;
        const auto tileOf = [](float v) { return static_cast<int>(std::floor(v / 16.0f)); };
        const auto solid = [&](int tx, int ty) { return at(tx, ty) == TileCollision::Solid; };
        if (x != prevX) {
            const bool right = x > prevX;
            const int tx = tileOf(right ? x + halfW - 0.01f : x - halfW);
            const int top = tileOf(y - height + 1.0f), foot = tileOf(y - 1.0f);
            bool blocked = false, footOnly = true;
            for (int ty = top; ty <= foot; ++ty)
                if (solid(tx, ty)) { blocked = true; footOnly = footOnly && ty == foot; }
            if (blocked) {
                bool room = climb && onGround && footOnly;  // step up: nothing solid where his body would be one tile higher
                for (int ty = tileOf(y - T - height + 1.0f); room && ty < foot; ++ty)
                    for (int cx = tileOf(x - halfW); room && cx <= tileOf(x + halfW - 0.01f); ++cx) room = !solid(cx, ty);
                if (room) {  // standing on the step now: no fall this tick
                    y = static_cast<float>(foot * T);
                    vy = 0;
                    onGround = true;
                    return;
                } else {
                    x = right ? tx * T - halfW : (tx + 1) * T + halfW;
                    wall = true;
                }
            }
        }
        vy = std::min(vy + gravity, fallMax);
        // Down to here this tick; a walker already on the ground also follows a slope or a step down of up to 8 px.
        const float ny = y + vy + (onGround ? 8.0f : 0.0f);
        float land = 1e9f;
        if (vy >= 0) {
            const int cx = tileOf(x);
            for (int row = tileOf(y - T); row <= tileOf(ny); ++row) {  // slopes: the surface under his centre
                const TileCollision c = at(cx, row);
                if (!isSlope(c)) continue;
                const float s = slopeSurfaceY(c, cx, row, x);
                if (s >= y - T && s <= ny + 0.001f) land = std::min(land, s);
            }
            const int l = tileOf(x - halfW + 1.0f), r = tileOf(x + halfW - 1.0f);
            for (int row = tileOf(y - 0.001f) + 1; row * T <= ny + 0.001f && row * T < land; ++row)
                for (int tx = l; tx <= r; ++tx) {
                    const TileCollision c = at(tx, row);
                    if (c == TileCollision::Solid || c == TileCollision::SemiSolid) land = std::min(land, static_cast<float>(row * T));
                }
        }
        if (land < 1e8f) {
            y = land;
            vy = 0;
            onGround = true;
            return;
        }
        onGround = false;
        if (vy < 0) {  // rising: his head stops under a full Solid tile
            const int row = tileOf(y + vy - height);
            for (int tx = tileOf(x - halfW + 1.0f); tx <= tileOf(x + halfW - 1.0f); ++tx)
                if (solid(tx, row) && (row + 1) * T <= y - height + 0.001f) {
                    y = (row + 1) * T + height;
                    vy = 0;
                    return;
                }
        }
        y += vy;
    }
};

// Something that lies or stands in the stage and falls when nothing is under it: Goomba's Shoe, helmets, springs, and the feet of
// Pokey, Boulder and Rugby Ball. Demo 2.1's shared check FUN_005636e0 (slot 0x80) [C]: no floor under the feet -> state 9, which
// falls by stage gravity x scale, at most 4.0 a tick (FUN_005661b0; 0x0044e320 = 4.0). They hung in the air where they were placed
// before (2026-12-25). Lands on tiles, slopes and solid boxes (crates); lifts: Lift.h claimRiders / carryRiders.
struct FallingFeet {
    float vy = 0;
    bool onGround = false;
    bool gone = false;  // fell out of the stage

    // prevX: x before this tick's walk. Returns true when a wall stopped it.
    template <typename CollisionFn>
    bool move(const CollisionFn& at, const std::vector<SolidBox>* boxes, float& x, float& y, float prevX, float halfW, float height,
              float gravity, float levelBottom, float fallMax = 4.0f) {
        if (gone) return false;
        const float prevY = y;
        GroundBody b{x, y, vy, onGround};
        b.climb = false;
        b.move(at, gravity, fallMax, prevX, halfW, height);
        landSpeed = !onGround && b.onGround ? std::min(vy + gravity, fallMax) : 0.0f;
        if (boxes)
            for (const SolidBox& s : *boxes)
                if (b.x + halfW > s.l && b.x - halfW < s.r && prevY <= s.t + kSolidBoxStep && b.y >= s.t && b.vy >= 0) {
                    if (!onGround) landSpeed = std::min(vy + gravity, fallMax);
                    b.y = s.t;
                    b.vy = 0;
                    b.onGround = true;
                }
        x = b.x; y = b.y; vy = b.vy; onGround = b.onGround;
        gone = !onGround && y > levelBottom + 64.0f;
        return b.wall;
    }
    void carried() { vy = 0; onGround = true; }  // a lift holds it
    float landSpeed = 0;                         // how fast it came down, on the tick it lands (else 0)
};

// How a Piranha Plant (3003, Muncher 3020, Fire 3026, Aggressive 3051) moves in its pipe. Demo 2.1 PiranhaPlant [C], read 2026-12-25:
//   Stand (state 2, FUN_0046b070)  out, on its spot. In a pipe the plain one goes in at tick 60; the Fire one spits at tick 91
//                                  and goes in at 180. NOT in a pipe (FUN_0046ba60: both tiles under its feet must be the
//                                  mouth) it stays out for good, and the Fire one spits every 180 ticks.
//   In    (0x57, FUN_0046b6d0)     0.5 px a tick (Aggressive 1.0) until 30 px down; from tick 120 on it comes out again once Mario
//                                  is more than 25 px to the side (Aggressive 16; a sideways / hanging one always).
//   Out   (0x56, FUN_0046b5f0)     back up to the spot; at tick 120 the plain one goes in, the Fire one stands (and spits).
// Before, every plant ran one 180-tick up and down cycle wherever it stood, so one on the ground sank into the floor.
struct PlantCycle {
    enum class Phase { Stand, In, Out };
    static constexpr float kDepth = 30.0f, kSpeed = 0.5f;
    static constexpr int kStandTicks = 60, kSpitTick = 91, kFireStandTicks = 180, kPhaseTicks = 120;
    Phase phase = Phase::Stand;
    int t = 0;
    float down = 0;  // px inside the pipe (0 = out)

    // Returns true on the tick a Fire plant spits.
    bool tick(bool fire, bool inPipe, bool marioClear, float speed = kSpeed, float depth = kDepth) {
        ++t;
        if (!inPipe && phase != Phase::Stand) enter(Phase::Stand);
        switch (phase) {
            case Phase::Stand:
                down = 0;
                if (t >= (fire ? kFireStandTicks : kStandTicks)) enter(inPipe ? Phase::In : Phase::Stand);
                return fire && t == kSpitTick;
            case Phase::In:
                down = std::min(depth, down + speed);
                if (t >= kPhaseTicks && marioClear) enter(Phase::Out);
                break;
            case Phase::Out:
                down = std::max(0.0f, down - speed);
                if (t >= kPhaseTicks) enter(fire ? Phase::Stand : Phase::In);
                break;
        }
        return false;
    }
    void enter(Phase p) { phase = p; t = 0; }
    // Mario is coming out of its pipe (LevelViewer::spawnAtPipeExit): all the way in, and it stays there while he is near.
    void hide(float depth = kDepth) { enter(Phase::In); down = depth; }
};

}  // namespace mvr
