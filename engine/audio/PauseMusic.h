#pragma once
#include <algorithm>

namespace mvr {

// What the stage music does while the pause menu is up (Options > Sound > Music when paused, GameConfig "PauseMusic"; ours,
// Beta 6). Pure logic, ticked once per frame by the app (game/screens/AppFrame.cpp), which hands `gain` to
// Audio::setBgmGain and `held` to Audio::pauseBGM.
//   Lower: the music fades to kLowGain over kFade seconds and back up the same way on Continue.
//   Off:   the music is held (silent) at once and resumes where it was - Demo 2.1's own pause (FMOD Channel::setPaused on
//          its music channels in GameStatePause's enter @00622940 [C]).
//   Keep:  unchanged.
struct PauseMusic {
    enum Mode { Lower, Off, Keep };
    static constexpr float kLowGain = 0.3f;  // ~30% (ours)
    static constexpr float kFade = 0.25f;    // seconds for the whole 1 -> 0.3 move (ours: "a quick fade")

    float gain = 1.0f;  // music volume factor, 1 = the player's Music volume
    bool held = false;  // the music is paused (Off)

    void tick(int mode, bool paused, float dt) {
        const float target = paused && mode == Lower ? kLowGain : 1.0f;
        const float step = (1.0f - kLowGain) * std::max(0.0f, dt) / kFade;
        gain = gain < target ? std::min(target, gain + step) : std::max(target, gain - step);
        held = paused && mode == Off;
    }
};

}  // namespace mvr
