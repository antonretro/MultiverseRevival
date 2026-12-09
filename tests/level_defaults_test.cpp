// Loader defaults vs Demo 2.1 (release gate, phase 1 load check): a stage key the file does not have gets the value the
// original's Stage property table gives it. Each default here was read back from Demo 2.1's own loaded Stage by
// tools/accuracy/parity/orig_dump.py (and is cited in engine/assets/Level.cpp).
// Run: build/mvr_level_defaults_tests   (exit code 0 = all passed; no game data needed)
#include <cstdio>
#include <string>
#include "engine/assets/Level.h"
#include "game/objects/CustomEnemyPreset.h"

using namespace mvr;

static int failures = 0;
#define CHECK(cond, msg)                                                                         \
    do {                                                                                         \
        if (!(cond)) { std::printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } \
        else std::printf("ok:   %s\n", msg);                                                     \
    } while (0)

int main() {
    // 1 page of empty tiles: base64(zlib(512 zero bytes)) is not needed, the one-char-per-tile v0.9 form is simplest.
    const std::string tiles(16 * 16, 'A');
    nlohmann::json base = {{"MaxPage", 1}, {"TileData", tiles}};

    Level none = levelFromJson(base, "no creator");
    CHECK(none.creator == "Unknown", "no \"Creator\" key -> \"Unknown\" (Demo 2.1 Stage default, FUN_00427450)");

    nlohmann::json empty = base;
    empty["Creator"] = "";
    CHECK(levelFromJson(empty, "empty creator").creator.empty(), "\"Creator\": \"\" stays empty (the original keeps the file's value)");

    nlohmann::json named = base;
    named["Creator"] = "Pixelcraftian";
    CHECK(levelFromJson(named, "named").creator == "Pixelcraftian", "a Creator in the file is kept");

    // Sub-stages load through the same function: an entry without "Creator" gets the same default.
    nlohmann::json sub = base;
    sub["Name"] = "Sub1";
    CHECK(levelFromJson(sub, "sub").creator == "Unknown", "a sub-stage without \"Creator\" -> \"Unknown\" too");

    CHECK(!none.raw.contains("Creator"), "the default is not written into the level data (saves stay as they were)");

    // Custom enemy BehaviorPreset (Demo 2.1 FUN_004b07a0): values read back from the original's loaded enemies in three
    // Discord levels (load parity check) -- preset 3 forced JumpStyle 3, WalkStyle 1, OnStomp 3, OnHitSpinJump 5, OnDie 0,
    // OnHitShell 0, Weapon 0 over the file's 2/3/1/0/1/2/6; preset 2 forced Behavior 2, JumpStyle 0 over 3/7.
    const nlohmann::json p3 = behaviorPresetJson(3);
    CHECK(p3["JumpStyle"] == 3 && p3["WalkStyle"] == 1 && p3["OnStomp"] == 3 && p3["OnHitSpinJump"] == 5, "preset 3 (Goombrat) jump/walk/stomp");
    CHECK(p3["OnDie"] == 0 && p3["OnHitShell"] == 0 && p3["Weapon"] == 0, "preset 3 clears OnDie / OnHitShell / Weapon");
    const nlohmann::json p2 = behaviorPresetJson(2);
    CHECK(p2["Behavior"] == 2 && p2["JumpStyle"] == 0, "preset 2 (Goomba) -> Behavior 2 Walk, JumpStyle 0");
    CHECK(behaviorPresetJson(4)["JumpSpeed"] == 5.0 && behaviorPresetJson(5)["FlySpeed"] == 1.5, "float fields (0x40a00000, 0x3fc00000)");
    CHECK(behaviorPresetJson(0).empty() && behaviorPresetJson(1).empty() && behaviorPresetJson(9).empty(), "presets 0, 1 and unknown change nothing");

    std::printf(failures ? "\n%d FAILED\n" : "\nall passed\n", failures);
    return failures ? 1 : 0;
}
