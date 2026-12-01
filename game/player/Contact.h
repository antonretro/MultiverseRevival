#pragma once
#include <string>

namespace mvr::contact {

// Player-vs-enemy contact rules shared by every enemy loop (stomp chains, Starman kills, combo score).
// Original (v5.22): EnemyObjectBase::vfunction45 @ 0x005d63e0 (0x38 stomp awards 100 via vfunction248 @ 0x005d6c90, 0x3a kick-away),
// combo table FUN_004cc920 @ 0x004cc920, counter FUN_004cc7d0 @ 0x004cc7d0, hittable gate vfunction167 @ 0x005d6e20.
// Status per line (docs/contact_plan notes: side-session-notes/contact_plan.md).
//   combo table   100, 200, 400, 500, 1000, 2000, 4000, 8000, then 1UP; index = base value's slot + the chain counter   (confirmed)
//   counter       +1 per kill (stomp, kick, star); back to 0 when Mario lands, unless the star runs                     (confirmed: landing
//                 in ControllableObject @ 0x005fe7d0 calls the reset FUN_004d58a0 only when the star timer +0x50 is 0)
//   hittable      a stomped / kicked / dying enemy can neither be hit nor hurt Mario again                              (confirmed gate)
//   star          every hittable enemy dies on touch (flip, vy -3, vx +-2 away) unless starImmune                       (kill rule inferred:
//                                                                                                                      the enemy handler of Mario's touch msg 0x5a was not found)
inline constexpr int kComboTable[8] = {100, 200, 400, 500, 1000, 2000, 4000, 8000};
// Classes a star must not kill (Revival rule [inferred]: the original's enemy classes do not read the star timer, see contact_plan.md):
// Thwomp, Grinder and every boss (Bowser, Bowser Jr., Boom Boom, Dry Bowser). Their loops either have no star branch (Thwomp, Grinder, bosses
// other than Bowser) or, for Bowser, only bump. Every other hittable enemy dies.
inline constexpr const char* kStarImmune[] = {"Thwomp", "Grinder", "Bowser", "BowserJr", "BoomBoom", "DryBowser"};
inline constexpr int kStarTicks = 768;      // 0x300 set by pickup event 0x7d5, ControllableObject::vfunction158 @ 0x005ff250  (confirmed)
inline constexpr int kStarMusicEnds = 192;  // 0xc0: the stage BGM is restored with 192 ticks left, FUN_004cad40               (confirmed)

struct Award {
    int score = 0;
    bool oneUp = false;
};

class ComboCounter {
public:
    void reset() { n_ = 0; }
    int count() const { return n_; }
    // Score for a kill worth `base` (100 stomp, 200 shell ...); the chain counter then goes up.
    Award next(int base = 100) {
        int slot = -1;
        for (int i = 0; i < 8; ++i)
            if (kComboTable[i] == base) slot = i;
        ++n_;
        if (slot < 0) return {base, false};  // a value not in the table (800 ...) is paid as it is (FUN_004cc920 returns param_2; confirmed)
        const int idx = slot + n_ - 1;
        if (idx >= 8) return {0, true};
        return {kComboTable[idx], false};
    }

private:
    int n_ = 0;
};

// Landing (the first grounded tick) resets the chain only with no star: star kills keep climbing on the ground (see above).
inline bool resetsChain(bool landedNow, int starTicks) { return landedNow && starTicks <= 0; }

enum class Kind { None, Stomp, StarKill, Hurt };

struct Probe {
    bool overlap = false;          // boxes touch (caller builds them from Player::height(), never a fixed number)
    bool hittable = true;          // vfunction167: false for stomped / kicked / dying enemies
    bool stompable = true;         // false: Spiny, Piranha, Spike Top ...
    bool starImmune = false;       // Thwomp / Grinder / bosses (Revival rule, inferred)
    bool star = false;             // Mario's star timer > 0
    bool fallingAtStart = false;   // Mario's vy > 0 at the START of the enemy loop (before any bounce this tick)
    bool feetAbove = false;        // last tick's feet were above the enemy's top half
    bool stompedThisTick = false;  // an earlier enemy in this loop already bounced Mario
};

// One decision per enemy. The stomp test uses the velocity captured before the loop, so a bounce from the first stomp cannot
// turn a second overlapping enemy into a "side hit" (the chain bug).
inline Kind resolve(const Probe& p) {
    if (!p.overlap || !p.hittable) return Kind::None;
    if (p.star && !p.starImmune) return Kind::StarKill;
    const bool onTop = p.fallingAtStart && p.feetAbove;
    if (onTop && p.stompable) return Kind::Stomp;
    if (p.stompedThisTick && p.stompable) return Kind::None;  // already bouncing off its neighbour: no side hit from a stompable walker
    return Kind::Hurt;
}

}  // namespace mvr::contact
