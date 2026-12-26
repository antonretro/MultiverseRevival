#pragma once
// Two area events the original only names in its editor (never built there, no art), so the rules are ours [ours]:
//   6055 Environment Switcher  inside its area the stage's lighting / weather becomes "Environment" (the same list as the stage's own);
//                              "KeepEnvironment" keeps it after leaving, until another switcher or the stage starts again.
//   6058 Teleporter            touching its area moves Mario to the Teleporter whose Index is this one's TargetIndex, once per touch:
//                              he has to step out before any teleporter works again.
// X / Y = the feet spot (bottom centre), Width / Height in tiles, like the BGM Area.
#include <vector>

namespace mvr {

struct StageArea {
    float x = 0, y = 0;
    int widthTiles = 2, heightTiles = 2;
    float left() const { return x - widthTiles * 8.0f; }
    float right() const { return x + widthTiles * 8.0f; }
    float top() const { return y - heightTiles * 16.0f; }
    bool contains(float px, float py) const { return px >= left() && px < right() && py >= top() && py < y; }
    bool touches(float l, float t, float r, float b) const { return l < right() && r > left() && t < y && b > top(); }
};

struct EnvironmentSwitch : StageArea {
    int environment = 0;
    bool keep = false;
};

struct Teleporter : StageArea {
    int index = 0, targetIndex = 0;
};

// The lighting that counts now. own = the stage's.
class EnvironmentNow {
public:
    void reset() { kept_ = now_ = -1; }
    void tick(const std::vector<EnvironmentSwitch>& all, float px, float py) {
        now_ = -1;
        for (const EnvironmentSwitch& s : all)
            if (s.contains(px, py)) {
                now_ = s.environment;
                if (s.keep) kept_ = s.environment;
                break;
            }
    }
    int value(int own) const { return now_ >= 0 ? now_ : kept_ >= 0 ? kept_ : own; }

private:
    int now_ = -1, kept_ = -1;
};

// The teleporter Mario goes to this tick, or null. l t r b = his box.
class TeleportRule {
public:
    void reset() { inside_ = false; }
    const Teleporter* tick(const std::vector<Teleporter>& all, float l, float t, float r, float b) {
        const Teleporter* at = nullptr;
        for (const Teleporter& p : all)
            if (p.touches(l, t, r, b)) { at = &p; break; }
        if (!at) { inside_ = false; return nullptr; }
        if (inside_) return nullptr;
        for (const Teleporter& to : all)
            if (&to != at && to.index == at->targetIndex) { inside_ = true; return &to; }
        return nullptr;
    }

private:
    bool inside_ = false;  // standing in one since the last trip
};

}  // namespace mvr
