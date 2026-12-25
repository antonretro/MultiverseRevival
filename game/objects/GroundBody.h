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

}  // namespace mvr
