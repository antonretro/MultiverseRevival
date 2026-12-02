#pragma once
#include <algorithm>
#include <cmath>

// How an ability card arrives (Anthony: "spin in, STOP, then slide and click into the holder, being clicked into the system").
// One timeline shared by the stage-intro cards and the lives-screen holder (HUD session). All timings are ours [guess];
// ticks are 60 Hz game frames. Pure maths: no drawing, no sound (the caller plays the click when `snap` is true).
//   0 .. kFade            fades in (alpha 0 -> 1) while it already spins
//   0 .. kSpin            spins `kTurns` full turns, slowing down (ease-out), and ends face-on
//   kSpin .. +kHold       stands still, face-on
//   .. +kSlide            slides down kDrop px into its place (ease-in)
//   at the end of the slide   `snap` is true for that one tick; it dips kDip px and settles back over kSettle ticks
namespace mvr::abilities {

// Anthony: "the cartridges can spin, they just need to spin fast and give you enough time to look at them": a quick 2-turn spin,
// then half a second standing face-on before it slides in.
inline constexpr int kFade = 6, kSpin = 20, kHold = 30, kSlide = 10, kSettle = 4;
inline constexpr int kSnapTick = kSpin + kHold + kSlide;  // the tick the click happens on
inline constexpr int kInsertTicks = kSnapTick + kSettle;  // after this the card is at rest
inline constexpr float kTurns = 2.0f, kDrop = 14.0f, kDip = 2.0f;

struct InsertPose {
    float turn = 0;    // 0..1: fraction of a full turn the card has made (0 = face-on); use turn * frameCount for a frame sprite
    float scaleX = 1;  // |cos(2 pi turn)|: the width factor for a flat drawn card
    float dy = 0;      // px ABOVE its resting place (negative = the settle dip below it)
    float alpha = 0;   // 0..1
    bool snap = false; // the click tick
    bool done = false; // at rest from here on
};

inline InsertPose cardInsertAnim(int t) {
    InsertPose p;
    if (t < 0) { p.dy = kDrop; return p; }
    p.alpha = std::min(1.0f, static_cast<float>(t) / kFade);
    const float sp = std::min(1.0f, static_cast<float>(t) / kSpin);
    const float eased = 1.0f - (1.0f - sp) * (1.0f - sp);              // ease-out: fast first, slowing to a stop
    const float turns = kTurns * eased;                                 // ends on exactly kTurns (a whole number): face-on
    p.turn = turns - std::floor(turns);
    p.scaleX = std::fabs(std::cos(6.2831853f * p.turn));
    if (t >= kSpin + kHold) {
        const float sl = std::min(1.0f, static_cast<float>(t - kSpin - kHold) / kSlide);
        p.dy = kDrop * (1.0f - sl * sl);                                // ease-in: starts slow, lands fast
    } else if (t >= kSpin) {
        p.dy = kDrop;
    }
    if (t == kSnapTick) p.snap = true;
    if (t > kSnapTick && t < kInsertTicks) p.dy = -kDip * (1.0f - static_cast<float>(t - kSnapTick) / kSettle);  // small dip, back up
    p.done = t >= kInsertTicks;
    return p;
}

}  // namespace mvr::abilities
