#include "engine/ui/Anim.h"
#include <algorithm>
#include <cmath>
#include <memory>
#include <unordered_map>

namespace mvr::anim {

namespace {
struct State {
    bool reduce = false, light = false, menuAnims = true;
    float timeScale = 1, clock = 0, dt = 0;
    CueSink sink;
    struct Eased {
        SpringValue spring;
        float lastSeen = 0;
        bool exp = false;
        float tau = tHover / 3;
    };
    std::unordered_map<uint32_t, Eased> eased;
};
State& st() {
    static State s;
    return s;
}
constexpr float kSub = 1.0f / 240.0f;  // largest integration step (stable up to k = 600 at these dampings)
constexpr float kForget = 2.0f;        // seconds an unused eased id is kept
}  // namespace

// ---------------------------------------------------------------- Bezier

float Bezier::at(float x) const {
    if (x <= 0) return 0;
    if (x >= 1) return 1;
    // B(t) = 3(1-t)^2 t p1 + 3(1-t) t^2 p2 + t^3, for x and y.
    auto bx = [&](float t) { const float u = 1 - t; return 3 * u * u * t * x1 + 3 * u * t * t * x2 + t * t * t; };
    auto by = [&](float t) { const float u = 1 - t; return 3 * u * u * t * y1 + 3 * u * t * t * y2 + t * t * t; };
    auto dx = [&](float t) { const float u = 1 - t; return 3 * u * u * x1 + 6 * u * t * (x2 - x1) + 3 * t * t * (1 - x2); };
    float t = x;
    for (int i = 0; i < 8; ++i) {
        const float err = bx(t) - x;
        if (std::fabs(err) < 1e-5f) return by(t);
        const float d = dx(t);
        if (std::fabs(d) < 1e-6f) break;
        t -= err / d;
        if (t < 0 || t > 1) break;
    }
    float lo = 0, hi = 1;  // bisection fallback
    t = x;
    for (int i = 0; i < 40; ++i) {
        const float v = bx(t);
        if (std::fabs(v - x) < 1e-6f) break;
        if (v < x) lo = t; else hi = t;
        t = (lo + hi) / 2;
    }
    return by(t);
}

// ---------------------------------------------------------------- SpringValue

void SpringValue::set(float t) {
    target = t;
    if (st().reduce) snap(t);
}

void SpringValue::snap(float v) {
    value = target = v;
    velocity = 0;
}

bool SpringValue::resting() const { return std::fabs(value - target) < 1e-3f && std::fabs(velocity) < 1e-2f; }

bool SpringValue::step(float dt) {
    if (st().reduce) { snap(target); return false; }
    if (resting()) { value = target; velocity = 0; return false; }
    const int n = std::max(1, static_cast<int>(std::ceil(dt / kSub)));
    const float h = dt / static_cast<float>(n);
    for (int i = 0; i < n; ++i) {  // semi-implicit Euler, unit mass
        const float a = -s.k * (value - target) - s.c * velocity;
        velocity += a * h;
        value += velocity * h;
    }
    if (resting()) { value = target; velocity = 0; return false; }
    return true;
}

// ---------------------------------------------------------------- Tween

namespace {
float effectiveDuration(float d) { return st().reduce ? std::min(d, tFast) : d; }
}

float Tween::value() const {
    const float d = effectiveDuration(duration);
    const float p = d <= 0 ? 1 : std::clamp(t / d, 0.0f, 1.0f);
    return from + (to - from) * (st().reduce ? p : curve.at(p));
}

bool Tween::step(float dt) {
    t += dt;
    return !done();
}

bool Tween::done() const { return t >= effectiveDuration(duration); }

// ---------------------------------------------------------------- stagger

float stagger(int i, float step, int cap) {
    if (st().reduce || i <= 0) return 0;
    if (st().light) cap = std::min(cap, 5);
    return static_cast<float>(std::min(i, cap)) * step;
}

// ---------------------------------------------------------------- Sequence

Sequence& Sequence::then(Step step) {
    steps_.push_back({std::move(step), false});
    return *this;
}

Sequence& Sequence::wait(float seconds) {
    auto left = std::make_shared<float>(seconds);
    return then([left](float dt) { *left -= dt; return *left <= 0; });
}

Sequence& Sequence::cue(UiSfx sfx, float rumble, int rumbleMs) {
    steps_.push_back({[sfx, rumble, rumbleMs](float) { anim::cue(sfx, rumble, rumbleMs); return true; }, true});
    return *this;
}

Sequence& Sequence::call(std::function<void()> fn) {
    return then([fn = std::move(fn)](float) { fn(); return true; });
}

Sequence& Sequence::together(std::initializer_list<Step> steps) {
    auto list = std::make_shared<std::vector<Step>>(steps);
    auto finished = std::make_shared<std::vector<bool>>(list->size(), false);
    return then([list, finished](float dt) {
        bool all = true;
        for (size_t i = 0; i < list->size(); ++i) {
            if (!(*finished)[i]) (*finished)[i] = (*list)[i](dt);
            all = all && (*finished)[i];
        }
        return all;
    });
}

bool Sequence::step(float dt) {
    // Zero-time steps (cues, calls) run in the same frame as the step before them finished.
    while (at_ < steps_.size()) {
        Item& it = steps_[at_];
        if (skipping_ && it.isCue) { ++at_; continue; }
        if (!it.step(dt)) return true;
        ++at_;
        dt = 0;
    }
    skipping_ = false;
    return false;
}

void Sequence::skip() {
    skipping_ = true;
    for (int guard = 0; guard < 10000 && !done(); ++guard) step(1000.0f);
    skipping_ = false;
}

// ---------------------------------------------------------------- per-id values

float ease(uint32_t key, float target, Spring s) {
    State& g = st();
    auto [it, fresh] = g.eased.try_emplace(key);
    State::Eased& e = it->second;
    e.lastSeen = g.clock;
    e.exp = false;
    e.spring.s = s;
    if (fresh) e.spring.snap(target);
    else e.spring.set(target);
    return e.spring.value;
}

float fade(uint32_t key, float target, float duration) {
    State& g = st();
    auto [it, fresh] = g.eased.try_emplace(key);
    State::Eased& e = it->second;
    e.lastSeen = g.clock;
    e.exp = true;
    e.tau = std::max(1e-3f, effectiveDuration(duration) / 3);
    if (fresh) e.spring.snap(target);
    e.spring.target = target;
    return e.spring.value;
}

void snapId(uint32_t key, float value) {
    State::Eased& e = st().eased[key];
    e.lastSeen = st().clock;
    e.spring.snap(value);
}

uint32_t id(const char* name, uint32_t salt) {
    uint32_t h = 2166136261u;
    for (const char* p = name; p && *p; ++p) h = (h ^ static_cast<uint8_t>(*p)) * 16777619u;
    return salt ? id(h, salt) : h;
}

void tick(float dt) {
    State& g = st();
    dt = std::clamp(dt, 0.0f, 1.0f / 20.0f) * g.timeScale;
    g.dt = dt;
    g.clock += dt;
    for (auto it = g.eased.begin(); it != g.eased.end();) {
        State::Eased& e = it->second;
        if (g.clock - e.lastSeen > kForget) { it = g.eased.erase(it); continue; }
        if (e.exp) {
            SpringValue& v = e.spring;
            v.value += (v.target - v.value) * (1 - std::exp(-dt / e.tau));
            if (std::fabs(v.target - v.value) < 1e-3f) v.value = v.target;
        } else {
            e.spring.step(dt);
        }
        ++it;
    }
}

float now() { return st().clock; }
float lastDt() { return st().dt; }

float breathe(float period) {
    if (st().reduce) return 0.5f;
    return 0.5f - 0.5f * std::cos(st().clock / period * 6.2831853f);
}

bool reduceMotion() { return st().reduce; }
void setReduceMotion(bool on) { st().reduce = on; }
bool menuAnimations() { return st().menuAnims; }
void setMenuAnimations(bool on) { st().menuAnims = on; }
float openProgress(float elapsed) { return st().reduce || !st().menuAnims ? 1.0f : std::clamp(elapsed / kMenuOpen, 0.0f, 1.0f); }
bool light() { return st().light; }
void setLight(bool on) { st().light = on; }
void setTimeScale(float s) { st().timeScale = std::clamp(s, 0.05f, 4.0f); }

void setCueSink(CueSink sink) { st().sink = std::move(sink); }
void cue(UiSfx sfx, float rumble, int rumbleMs) {
    if (st().sink && sfx != UiSfx::None) st().sink(sfx, rumble, rumbleMs);
}

}  // namespace mvr::anim
