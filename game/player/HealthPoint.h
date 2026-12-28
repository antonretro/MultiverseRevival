#pragma once
#include <algorithm>

namespace mvr {

// The HP system (wiki 6.2): hearts on top of the power-up, lost one per hit.
// Original (v7.8): stage keys "InitialHP" (stage+0x278) and "MaxHP" (stage+0x27c), both default 3, InitialHP clamped
// to MaxHP (Stage.c parse @ 1903) (confirmed). HP mode = stage "AbilityFlag" bit 0x1000 (FUN_0055fd60, push 0x1000
// @ 0x0067872b), NOT MaxHP > 0 (confirmed). Damage FUN_0067db90 (Demo 2.1 FUN_005e5d30), pickups
// ControllableObject::vfunction169, GameStateLoseHP (state 0x1d) @ 0x005cafb0, HUD hearts FUN_0054a500.
//   damage      HP - 1, then:                                                                   (confirmed structure)
//                 HP 0         -> die
//                 HP 1         -> small: LoseHP (+ "HPLose"); bigger: shrink to small ("PowerDown")
//                 HP 2         -> a tier-2 power (Fire, Boomerang, suits …) drops to Big; else LoseHP
//                 HP 3 or more -> LoseHP, power kept
//   LoseHP      40 ticks with the world frozen, Mario blinking (drawn when t % 4 < 2)             (confirmed)
//   after       240 invincible ticks (0xf0)                                                     (value confirmed;
//                                                                                                  meaning inferred)
//   Heart       "HPGet", HP + 1 (capped at the player's max), 500 points (200 when HP mode is off) (confirmed)
//   Container   "HPMaxGet", max + 1 (capped at the stage MaxHP), HP + 1, 1000 points; no refill    (confirmed)
//   start       player max = HP = InitialHP; the slots up to the stage MaxHP show as locked      (inferred: the
//                                                                                                  player max at start)
// Power meter (ours, the SM64 style's ThemeSettings "PowerMeter": n): HP mode with n wedges, full at the start; every hit
// costs one wedge and Mario never shrinks or loses his power-up (Super Mario 64's rule); 0 wedges = die.
struct HealthPoint {
    static constexpr int kAbilityFlagHP = 0x1000;
    static constexpr int kLoseHpTicks = 40;
    static constexpr int kInvincibleTicks = 240;

    bool enabled = false;
    bool meter = false;  // the style's power meter (ours)
    int hp = 3, max = 3, stageMax = 3;

    void setup(int abilityFlag, int initialHP, int maxHP) {
        enabled = (abilityFlag & kAbilityFlagHP) == kAbilityFlagHP;
        stageMax = std::max(1, maxHP);
        hp = max = std::clamp(initialHP, 1, stageMax);
        meter = false;
    }
    // Through a pipe or a door to another area of the same level: the hearts he has and the ones he earned stay his. In TheLBcats'
    // "Until Death Do Us Part" (his own video) the second heart he found is still open, not a locked slot, in the next area.
    void carryOver(const HealthPoint& was) {
        if (!enabled || !was.enabled || meter != was.meter || was.hp <= 0) return;
        max = std::clamp(was.max, 1, stageMax);
        hp = std::clamp(was.hp, 1, max);
    }
    // A style with a power meter: HP mode whatever the level says, `wedges` full (ours).
    void setupMeter(int wedges) {
        enabled = meter = true;
        hp = max = stageMax = std::max(1, wedges);
    }

    // What a hit does. `power`: 0 small, 1 big, 2 a tier-2 form (Fire Flower, Boomerang Flower, suits).
    enum class Hit { Die, LoseHP, ShrinkToSmall, DropToBig };
    Hit hurt(int power) {
        hp = std::max(0, hp - 1);
        if (hp == 0) return Hit::Die;
        if (meter) return Hit::LoseHP;
        if (hp == 1) return power == 0 ? Hit::LoseHP : Hit::ShrinkToSmall;
        if (hp == 2) return power == 2 ? Hit::DropToBig : Hit::LoseHP;
        return Hit::LoseHP;
    }
    void heart() { hp = std::min(hp + 1, max); }
    void container() {
        max = std::min(max + 1, stageMax);
        hp = std::min(hp + 1, max);
    }
};

}  // namespace mvr
