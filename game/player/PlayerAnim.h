#pragma once
// Mario's animation timing, from the 2019 build (v5.22). Status per rule below: [C] read from code, [I] inferred.
//
// Which frame shows (FUN_00470270 loop / FUN_00470550 play-once, called by FUN_0063b240 with (name, counter, default delay)):
//   delay = the sheet animation's "Delay" when stored (not -1), else the default the caller passes;
//   loop:  frame = (counter % (frames * delay)) / delay          [C]
//   once:  frame = counter < frames * delay ? counter / delay : last frame   [C]
// The counter is the ticks since the state began (GameObjectBase +0xb8, reset on every state change) for everything
// except walking, where it is a step counter (ControllableObject +0xe8) that rises once every few ticks by speed.
// When the style says MarioUsesSameSpeedForRunAnimation (NSMB, NSMBR, NSMBU, NSMBWii) the walk animations use the
// tick counter too, so they run at one speed whatever Mario's speed, and their default delay is 2 (not 1) [C].
#include <cmath>
#include <cstring>
#include <string>
#include "engine/assets/Sprite.h"

namespace mvr::playeranim {

// Ticks per walk step by |vx| (ControllableObject::vfunction52, 0060e870; thresholds read with read_consts.py) [C]:
// <0.6 -> 9, <0.8 -> 8, <1.1 -> 7, <1.3 -> 6, <1.6 -> 5, <2.0 -> 4, <2.5 -> 3, else 2. The step counter goes up on
// the ticks where (ticks since the state began) % period == 0.
inline int walkPeriod(float vx) {
    const float v = std::fabs(vx);
    if (v < 0.6f) return 9;
    if (v < 0.8f) return 8;
    if (v < 1.1f) return 7;
    if (v < 1.3f) return 6;
    if (v < 1.6f) return 5;
    if (v < 2.0f) return 4;
    if (v < 2.5f) return 3;
    return 2;
}

// Ground animation by speed (FUN_0063b240 state 4 / 5) [C]: "RunMax" at or above the style's MarioMinimumSpeedForRun
// when the original's check at vtable +0x470 holds (we read it as "run held" [I]), else "Walk" below 2.0, else "Run".
inline const char* groundAnim(float vx, bool runHeld, float minSpeedForRun) {
    const float v = std::fabs(vx);
    if (runHeld && v >= minSpeedForRun) return "RunMax";
    return v < 2.0f ? "Walk" : "Run";
}

struct Timing {
    int delay = 2;
    bool once = false;
    bool stepCounter = false;  // true: count walk steps, not ticks
};

// CarryRun is timed like the walk animations: the picker passes it the same counter (the walk step counter) and the same
// default delay (1, or 2 with MarioUsesSameSpeedForRunAnimation) as Walk / Run / RunMax in the same branch [C: Demo 2.1
// picker case 4 / 5 ~0065a09d, 7.8 FUN_006a9xxx state 4 (_global.c ~318620 / 318680)]. Before, CarryRun advanced one frame
// every tick (60 frames a second): the legs spun so fast that carrying looked much faster than running (int51 playtest).
inline bool isWalkAnim(const std::string& n) { return n == "Walk" || n == "Run" || n == "RunMax" || n == "CarryRun"; }

// Default delay and loop/once per animation, with the sheet's own Delay overriding the delay [C].
// Defaults are the numbers FUN_0063b240 passes for each name; names it does not pass (Victory, ThrowBoomerang, ...) get
// 2 and loop [I].
inline Timing timing(const std::string& name, int sheetDelay, bool usesSameSpeed) {
    Timing t;
    auto d = [&](int def, bool once = false) { t.delay = def; t.once = once; };
    if (isWalkAnim(name)) { d(usesSameSpeed ? 2 : 1); t.stepCounter = !usesSameSpeed; }
    else if (name == "Idle") d(5);
    else if (name == "CarryIdle") d(7);
    else if (name == "Crouch" || name == "CarryCrouch" || name == "Skid") d(2, true);
    else if (name == "Jump" || name == "JumpDown" || name == "CarryJump" || name == "GroundPound") d(2, true);
    else if (name == "ThrowFire" || name == "ThrowIce" || name == "ThrowHammer" || name == "Kick") d(2, true);
    else if (name == "Swim" || name == "CarrySwim") d(4);
    else if (name == "SwimIdle") d(8);
    else if (name == "Climb") d(5);
    else if (name == "ClimbIdle" || name == "WallSlide" || name == "SpinJump") d(2);
    else if (name == "ClimbBack") d(5);  // 5 while climbing up / down, 4 only moving sideways (picker state 0x23 [C]); we climb vertically
    else if (name == "AirSpin") d(4);
    else if (name == "DieFreeze" || name == "Die") d(6);
    // On Yoshi while his tongue / spit pose runs: played once at 4 ticks a frame on 0x16 - Yoshi's pose timer, then held on the
    // last frame (Demo 2.1 picker ~0065bb6d: FUN_005a5d60(name "RideCommand", 0x16 - Yoshi+0x130, 4) [C]). It looped at 2
    // before, so the rider flickered between the two frames the whole time.
    else if (name == "RideCommand") d(4, true);
    if (sheetDelay > 0) t.delay = sheetDelay;
    return t;
}

inline int frameSlot(int counter, int frames, int delay, bool once) {
    if (frames <= 0) return 0;
    if (delay < 1) delay = 1;
    if (counter < 0) counter = 0;
    if (once) return counter < frames * delay ? counter / delay : frames - 1;
    return (counter % (frames * delay)) / delay;
}

// Animation frames shown per second at a steady state (for the check): ticks per frame = period * delay (steps) or delay (ticks).
inline double framesPerSecond(const Timing& t, int periodTicks) {
    return 60.0 / (t.delay * (t.stepCounter ? periodTicks : 1));
}

}  // namespace mvr::playeranim
