// 3068 Custom Enemy "BehaviorPreset": what each preset overwrites once the enemy's own properties are loaded.
// Demo 2.1 FUN_004b07a0 (_global.c:126119-126205) [C], called from the custom enemy's init FUN_004b06e0 before the first tick:
// it switches on BehaviorPreset (+0x14c) and stores fixed values over the fields, so a preset beats whatever the file says.
// Field offsets -> keys from the property table FUN_0049d0f0 (_global.c:110194+) [C]:
//   0x150 Behavior, 0x17c WingPosition, 0x1cc WalkStyle, 0x1d0 JumpStyle, 0x1d4 JumpSpeed (float), 0x1d8 FlyStyle,
//   0x1dc FlyAngle, 0x1e0 FlySpeed (float), 0x20c Weapon, 0x21c OnStomp, 0x220 OnHitSpinJump, 0x22c OnHitFireBall,
//   0x230 OnHitIceBall, 0x234 OnHitBoomerang, 0x238 OnHitShell, 0x23c OnHitObject, 0x240 OnDie.
// The preset also writes +0x224 and +0x228, which have no property name (not in the table, so no file key): not modelled.
// Presets 0 (Custom) and 1 (Undefined) change nothing. Seen in the load parity check: 3 Discord levels whose files keep
// old field values under a preset (mxtemplate, multiverse_is_breaking, The_Pipe_Underground_Demo).
// Header-only and engine-free so the level parity dump reports the same effective values the game plays with.
#pragma once
#include <nlohmann/json.hpp>
#include <utility>
#include <vector>

namespace mvr {

inline std::vector<std::pair<const char*, double>> behaviorPresetFields(int preset) {
    using F = std::vector<std::pair<const char*, double>>;
    // The shared tails of FUN_004b07a0 (labels LAB_004b09b4 / 09c8 / 09f0), in its store order.
    const F tailC = {{"OnHitIceBall", 0}, {"OnHitBoomerang", 0}, {"OnDie", 0}};                       // LAB_004b09f0
    F tailB = {{"OnHitObject", 4}, {"OnHitShell", 0}};                                              // LAB_004b09c8
    tailB.insert(tailB.end(), tailC.begin(), tailC.end());
    F tailA = {{"FlyStyle", 0}, {"OnHitFireBall", 0}};                                              // LAB_004b09b4
    tailA.insert(tailA.end(), tailB.begin(), tailB.end());
    F weapon0 = {{"Weapon", 0}};  // the `break` path stores Weapon 0 before LAB_004b09b4
    weapon0.insert(weapon0.end(), tailA.begin(), tailA.end());
    auto cat = [](F a, const F& b) { a.insert(a.end(), b.begin(), b.end()); return a; };
    switch (preset) {
        case 2:  // Goomba
            return cat({{"Behavior", 2}, {"WalkStyle", 0}, {"JumpStyle", 0}, {"WingPosition", 2}, {"OnStomp", 3}, {"OnHitSpinJump", 5}}, weapon0);
        case 3:  // Goombrat
            return cat({{"Behavior", 2}, {"WalkStyle", 1}, {"JumpStyle", 3}, {"WingPosition", 2}, {"OnStomp", 3}, {"OnHitSpinJump", 5}}, weapon0);
        case 4:  // Hammer Bro (JumpSpeed 0x40a00000 = 5.0f)
            return cat({{"Behavior", 1}, {"JumpStyle", 6}, {"JumpSpeed", 5.0}, {"WingPosition", 1}, {"OnStomp", 3}, {"OnHitSpinJump", 5}, {"Weapon", 1}}, tailA);
        case 5:  // Bullet Bill (FlySpeed 0x3fc00000 = 1.5f)
            return cat({{"Behavior", 3}, {"FlyStyle", 1}, {"FlyAngle", 0}, {"FlySpeed", 1.5}, {"WingPosition", 1}, {"OnStomp", 4},
                        {"OnHitSpinJump", 4}, {"OnHitFireBall", 3}, {"Weapon", 0}}, tailB);
        case 6:  // Nipper Plant
            return cat({{"Behavior", 1}, {"JumpStyle", 8}, {"FlyStyle", 0}, {"WingPosition", 2}, {"OnStomp", 1}, {"OnHitSpinJump", 0},
                        {"OnHitFireBall", 3}, {"OnHitShell", 3}, {"OnHitObject", 0}, {"Weapon", 0}}, tailC);
        case 7:  // SkipSquek
            return cat({{"OnStomp", 4}, {"OnHitSpinJump", 4}, {"WingPosition", 1}, {"JumpStyle", 7}, {"Behavior", 1}}, weapon0);
        case 8:  // Spike SkipSquek
            return cat({{"OnStomp", 1}, {"OnHitSpinJump", 0}, {"WingPosition", 1}, {"JumpStyle", 7}, {"Behavior", 1}}, weapon0);
        default:
            return {};
    }
}

// The values a preset forces, as a JSON object (key -> number); empty for 0, 1 and unknown presets.
inline nlohmann::json behaviorPresetJson(int preset) {
    nlohmann::json o = nlohmann::json::object();
    for (const auto& [k, v] : behaviorPresetFields(preset)) {
        if (v == static_cast<double>(static_cast<int>(v))) o[k] = static_cast<int>(v);
        else o[k] = v;
    }
    return o;
}

}  // namespace mvr
