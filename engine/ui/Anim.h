#pragma once
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <vector>

namespace mvr {

// UI sound cues (docs/ui_design_system.md section 7). Each screen maps them to a sound file through
// anim::setCueSink (the kit's default sink maps them to the game's MenuTok / MenuTak).
enum class UiSfx { None, Move, Ok, Back, Tab, On, Off, Deny, Pop, Note, Fanfare, Count, Flip, Tick, Like, Dock, Place, Delete };

// The UI motion helper (docs/ui_design_system.md section 17.4, ours). Springs for position and scale, cubic-bezier
// tweens for fades and colour, stagger, sequences, and per-widget eased values for immediate-mode screens.
// Frame-rate independent: springs integrate in sub-steps of at most 1/240 s, so 30, 60 and 144 fps look the same.
// Reduce motion (Options > Reduce motion): springs snap, tweens last at most 90 ms, stagger is 0, breathe is still.
// Light mode (New 3DS): stagger caps at 5 and callers skip glows / confetti (anim::light()).
namespace anim {

struct Spring {
    float k, c;  // stiffness, damping (unit mass)
};
// Section 17.1: damping ratio = c / (2 sqrt(k)).
inline constexpr Spring kGentle{170, 26}, kSnappy{400, 28}, kBouncy{520, 20}, kWobbly{180, 12};

struct Bezier {
    float x1, y1, x2, y2;  // CSS cubic-bezier(x1, y1, x2, y2)
    // y for progress x in 0..1 (Newton steps, bisection when the slope is flat).
    float at(float x) const;
};
inline constexpr Bezier kOut{.2f, 0, 0, 1}, kIn{.3f, 0, 1, 1}, kInOut{.65f, 0, .35f, 1}, kBack{.34f, 1.56f, .64f, 1},
    kSnap{.2f, 1.4f, .4f, 1}, kDecel{0, 0, 0, 1}, kLinear{0, 0, 1, 1};

// Section 6 durations (seconds).
inline constexpr float tFast = .09f, tHover = .14f, tMove = .16f, tPanel = .24f, tPanelOut = .18f, tScreen = .32f,
                       tSpring = .42f, tBreath = 1.2f;

// A spring that can be retargeted at any time; it keeps its velocity, so it never jumps.
struct SpringValue {
    float value = 0, velocity = 0, target = 0;
    Spring s = kSnappy;
    void set(float t);   // new target (snaps under Reduce motion)
    void snap(float v);  // jump there, at rest
    bool step(float dt); // true while moving
    bool resting() const;
};
struct SpringVec2 {
    SpringValue x, y;
    void set(float tx, float ty) { x.set(tx); y.set(ty); }
    void snap(float vx, float vy) { x.snap(vx); y.snap(vy); }
    bool step(float dt) { const bool a = x.step(dt); return y.step(dt) || a; }
};

// A time-based tween along a curve. Under Reduce motion it lasts at most 90 ms.
struct Tween {
    float from = 0, to = 1, duration = tMove, t = 0;
    Bezier curve = kOut;
    float value() const;
    bool step(float dt);  // true while running
    bool done() const;
    void restart(float f, float tTo) { from = f; to = tTo; t = 0; }
};

// Reading-order stagger delay: min(i, cap) * step (cap 5 in light mode; 0 under Reduce motion).
float stagger(int i, float step = .040f, int cap = 9);

// Steps run one after another; together() runs several at once. Each step returns true when it is finished.
class Sequence {
public:
    using Step = std::function<bool(float dt)>;
    Sequence& then(Step step);
    Sequence& wait(float seconds);
    Sequence& cue(UiSfx sfx, float rumble = 0, int rumbleMs = 0);  // plays through the cue sink, takes no time
    Sequence& call(std::function<void()> fn);                      // runs once, takes no time
    Sequence& together(std::initializer_list<Step> steps);
    bool step(float dt);  // true while running
    void skip();          // any button jumps to the end (steps finish, cues are not played)
    bool done() const { return at_ >= steps_.size(); }
    void clear() { steps_.clear(); at_ = 0; }

private:
    struct Item {
        Step step;
        bool isCue = false;
    };
    std::vector<Item> steps_;
    size_t at_ = 0;
    bool skipping_ = false;
};

// Per-widget eased values for immediate-mode UI, keyed by a hit id (anim::id("tabs") ^ index...).
// The first call for an id snaps to the target; later calls retarget the spring. Values not asked for in ~2 s are
// forgotten. tick() advances them.
float ease(uint32_t id, float target, Spring s = kSnappy);
// Exponential ease (section 6): v += (target - v) * (1 - exp(-dt / tau)), tau = duration / 3. For washes and fades.
float fade(uint32_t id, float target, float duration = tHover);
// Jumps an id to a value (no motion), e.g. when a screen opens.
void snapId(uint32_t id, float value);
// Stable ids from strings and numbers (FNV-1a).
uint32_t id(const char* name, uint32_t salt = 0);
inline uint32_t id(uint32_t base, uint32_t salt) { return (base ^ (salt + 0x9E3779B9u + (base << 6) + (base >> 2))); }

void tick(float dt);  // once per drawn frame; dt is clamped to 1/20 s and scaled by the slow-motion factor
float now();          // UI clock (seconds since start, slow-motion aware)
float lastDt();       // the dt of the last tick (after clamp and scale)
// 0..1 sine loop (tBreath); 0.5 under Reduce motion.
float breathe(float period = tBreath);

bool reduceMotion();
void setReduceMotion(bool on);
// Menu open / close animations (b55): ~0.15 s, never block input; Options > Comfort > Menu animations turns them off (as does Reduce motion).
inline constexpr float kMenuOpen = .15f;
bool menuAnimations();
void setMenuAnimations(bool on);
float openProgress(float elapsedSeconds);  // 0..1 for a panel that opened elapsedSeconds ago; 1 at once when animations are off
bool light();  // New 3DS budget
void setLight(bool on);
void setTimeScale(float s);  // --anim-slow: 0.25

// Sound / rumble cues from sequences and widgets go here (the screen or the game decides what to play).
using CueSink = std::function<void(UiSfx sfx, float rumble, int rumbleMs)>;
void setCueSink(CueSink sink);
void cue(UiSfx sfx, float rumble = 0, int rumbleMs = 0);

}  // namespace anim
}  // namespace mvr
