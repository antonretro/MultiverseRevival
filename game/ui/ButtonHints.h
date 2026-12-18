#pragma once

#include "engine/assets/AbilityFlag.h"
#include "engine/platform/GamePad.h"
#include "game/player/PowerUp.h"
#include "game/states/GameConfig.h"
#include <SDL.h>
#include <array>
#include <string>

namespace mvr::hints {
using C = GameConfig;
using F = powerup::Form;
struct Hint {
    const char* label;
    C::Action key, second = C::kActionCount, third = C::kActionCount;
};

// Build the list without formatting strings or allocating in the play loop.
struct List {
    std::array<Hint, ability::kCount + 12> entries{};
    int count = 0;
    void add(Hint h) { entries[count++] = h; }
};

inline List collect(const C& c, int flags, F form, bool holding, bool alwaysRun,
                    bool mounted = false, bool inWater = false, bool touch = false, bool rotor = false) {
    List result;
    if (!c.buttonHints) return result;
    const bool jump = !(flags & ability::NoJump);
    if (mounted) result.add({"Tongue", C::kRun});
    else if (!holding) switch (form) {
    case F::Fire: result.add({"Fireball", C::kRun}); break;
    case F::Ice: result.add({"Ice ball", C::kRun}); break;
    case F::Bubble: result.add({"Bubble", C::kRun}); break;
    case F::Boomerang: result.add({"Boomerang", C::kRun}); break;
    case F::Hammer: result.add({"Hammer", C::kRun}); break;
    case F::Penguin:
        result.add({"Ice ball", C::kRun});
        result.add({"Slide", C::kDown, C::kRun});
        break;
    case F::Shell: result.add({"Shell dash", C::kRun}); break;
    case F::Tanooki: case F::Raccoon:
        result.add({"Tail swipe", C::kRun});
        if (jump) result.add({"Hold to float", C::kJump});
        break;
    case F::Cloud: if (jump) result.add({"Jump again", C::kJump}); break;
    case F::Weird: if (jump) result.add({"High jump", C::kJump}); break;
    case F::Frog: result.add({"Swim", C::kJump}); break;
    default: break; // No extra button for a mushroom or star.
    }
    const bool propeller = rotor || form == F::Propeller;
    if (propeller && jump && !holding && !mounted && !inWater) result.add({"Propeller", C::kUp, C::kJump});
    if (c.buttonHints < 2) return result;
    if (flags & ability::ItemBox) result.add({"Use item", C::kItem});
    if (flags & ability::CarryObject) result.add({holding ? "Release to throw" : "Hold to carry", C::kRun});
    const bool canSpin = jump && !mounted && !holding && !inWater && !propeller;
    if (canSpin && (flags & ability::SpinJump))
        result.add(c.spinJumpKeyType == 1 || (touch && c.spinJumpKeyType == 2)
                       ? Hint{"Spin jump", C::kUp, C::kJump} : Hint{"Spin jump", C::kSpin});
    if (canSpin && (flags & ability::AirSpin) && form != F::Cloud && form != F::Bubble)
        result.add({"Air spin", c.airSpinKeyType == 1 || (touch && c.airSpinKeyType == 2) ? C::kJump : C::kSpin});
    if (flags & ability::GroundPound) result.add({"Ground pound", C::kDown});
    if (flags & ability::SlopeSlide) result.add({"Slope slide", C::kDown});
    if (jump) {
        if (c.wallJump && (flags & ability::WallJump)) result.add({"Wall jump", C::kJump});
        if (flags & ability::HighJumpOutOfWater) result.add({"Water jump", C::kJump});
        if (flags & ability::SuperJump) result.add({"Hold to charge", C::kDown});
        if (flags & ability::DoubleJump) result.add({"Jump on landing", C::kJump});
        if (flags & ability::TripleJump) result.add({"Chain jumps", C::kJump});
        if (flags & ability::LongJump) result.add({"Long jump", C::kRun, C::kDown, C::kJump});
    }
    if (c.buttonHints < 3) return result;
    if (jump) result.add({"Jump", C::kJump});
    if (!(flags & (ability::NoAccel | ability::AutoAccel)) && !alwaysRun) result.add({"Run", C::kRun});
    if (!(flags & ability::AutoWalk)) {
        result.add({"Move left", C::kLeft});
        result.add({"Move right", C::kRight});
    }
    result.add({"Crouch", C::kDown});
    result.add({"Enter door", C::kUp});
    result.add({"Pause", C::kPause});
    return result;
}

inline std::string keys(const Hint& hint, const C& c, bool pad, bool touch) {
    std::string out;
    for (auto action : {hint.key, hint.second, hint.third}) {
        if (action == C::kActionCount) break;
        const char* label = nullptr;
        if (touch) {
            if (action == C::kSpin) return {}; // No separate Spin button on the touch overlay.
            label = action == C::kPause ? "Start" : C::actionName(action);
        } else if (pad) {
            for (int b : c.pad[action]) if (b >= 0) {
                label = padButtonLabel(b, PadPrompts::style);
                break;
            }
        } else label = SDL_GetKeyName(c.keys[action]);
        if (!label || !*label) return {};
        if (!out.empty()) out += " + ";
        out += label;
    }
    return out;
}
} // namespace mvr::hints
