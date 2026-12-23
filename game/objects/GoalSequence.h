#pragma once
#include <string>

namespace mvr {

// The numbers of the stage-end sequences. Evidence: the Demo 2.1 / 7.8 GameStates (FlagDown, HitGoalBox, HitGoalPost,
// CutBridge, RescuePrincess) only switch the music cue and the object states: FlagDown plays "LevelComplete" once (confirmed,
// GameStateFlagDown::vfunction4), HitGoalBox / HitGoalPost / HitGoalOrb play their own BGM of the same name (confirmed
// strings). The decomps hold NO fireworks, no flag-height score table and no time bonus (no such string in Mario78 /
// MarioDemo21 / Mario2019). The rules below are therefore the classic Super Mario Bros. ones, all [inferred]:
//   flag score by grab height   100 / 400 / 800 / 2000 / 5000                                          [I]
//   time countdown              1 time unit per tick converts to 50 points each                        [I]
//   fireworks                   SMB style only; last digit of the time left on the pole: 1 -> 1, 3 -> 3, 6 -> 6 [I]
namespace goalseq {

constexpr int kPointsPerTimeUnit = 50;  // [I]

// Every goal state's entry (FlagDown @00639900, HitGoalBox @00639c80, HitGoalPost @00639f10, HitGoalOrb @0063a1a0, Demo 2.1)
// calls FUN_005ca270: each enemy still in play is taken away in an EffectPop (0x1390) and scores by a combo that starts at
// 0 for this goal: 100, 200, 400, 500, 1000, 2000, 4000, 8000 (DAT_00c32f80 / DAT_00c33070), then 10000 each [C].
inline int clearScore(int nth) {
    static constexpr int kTable[8] = {100, 200, 400, 500, 1000, 2000, 4000, 8000};
    return nth < 0 ? 100 : nth < 8 ? kTable[nth] : 10000;
}
constexpr int kGoalBoxTallyDelay = 220;  // GameStateHitGoalBox (7.8): the time counts down from tick 0xdc [C]
constexpr int kFireworkInterval = 30;   // ticks between fireworks: Demo 2.1 `(t - start) % 0x1e == 0` (_global.c:429394) [C]
constexpr int kFireworkTail = 30;       // ticks after the last firework [I]

// A-80, flagpole "PlayerCanJumpOver" = false: Demo 2.1 FUN_004d3cf0 puts two InvisibleOneWayWalls (6066) at pole x -/+ 16, 32 px
// wide and 1024 px tall, their bottom at Y - Length * 16, Length 9 by default [C]; the right one's Direction is 2 (Left) and the left one keeps the
// default 0 (Right) [I]. They let Mario in from either side but not past the pole's middle, so he drops onto the pole.
// Returns the feet x after the walls. `prevX` = before this tick's move, `half` = half his width.
constexpr float kPoleWallHeight = 1024.0f;
constexpr float kPoleHeight = 144.0f;
inline float poleWallX(float prevX, float x, float feetY, float half, float poleX, float poleTopY) {
    if (feetY > poleTopY || feetY < poleTopY - kPoleWallHeight) return x;
    if (prevX < poleX) return x + half > poleX ? poleX - half : x;
    return x - half < poleX ? poleX + half : x;
}

// `heightPx` = how far above the pole base he grabbed (pixels).
inline int flagScore(float heightPx) {
    const float tiles = heightPx / 16.0f;
    if (tiles >= 9.0f) return 5000;
    if (tiles >= 7.0f) return 2000;
    if (tiles >= 5.0f) return 800;
    if (tiles >= 3.0f) return 400;
    return 100;
}

// Fireworks fired for the time left when the pole was grabbed; only the SMB style fires them.
inline int fireworkCount(int timeLeft, const std::string& style) {
    if (style != "SMB") return 0;
    const int d = timeLeft % 10;
    return (d == 1 || d == 3 || d == 6) ? d : 0;
}

// Ticks the Done phase lasts before the stage clear: count down the timer, then the fireworks.
struct Countdown {
    int timeLeft = 0, score = 0, fireworks = 0, fired = 0, wait = 0;
    bool counting() const { return timeLeft > 0; }
    // One tick. Returns true once everything is finished.
    bool tick() {
        if (timeLeft > 0) { --timeLeft; score += kPointsPerTimeUnit; return false; }
        if (fired < fireworks) { if (++wait >= kFireworkInterval) { wait = 0; ++fired; } return false; }
        return ++wait >= kFireworkTail;
    }
    bool fireworkDue() const { return timeLeft <= 0 && fired < fireworks && wait == kFireworkInterval - 1; }
};

}  // namespace goalseq
}  // namespace mvr
