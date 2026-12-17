#include "game/levels/ClearReplay.h"
#include <stdexcept>
#include "engine/assets/Codec.h"
#include "game/states/LevelViewer.h"

namespace mvr {

std::string encodeReplay(const std::vector<uint8_t>& inputs) {
    if (inputs.empty()) return {};
    return codec::base64Encode(codec::zlibDeflate(inputs));
}

std::vector<uint8_t> decodeReplay(const std::string& text) {
    try {
        return codec::zlibInflate(codec::base64Decode(text));
    } catch (const std::exception&) {
        return {};
    }
}

bool verifyReplay(LevelViewer& v, size_t levelIndex, const std::vector<uint8_t>& inputs, std::string& why, bool alwaysRun) {
    if (inputs.empty()) { why = "no inputs"; return false; }
    struct AlwaysRunGuard {  // the replay plays with the recording's Always run; the viewer's own setting comes back after
        LevelViewer& v;
        bool was;
        ~AlwaysRunGuard() { v.setAlwaysRun(was); }
    } guard{v, v.alwaysRun()};
    v.setAlwaysRun(alwaysRun);
    // Same start as the clear check itself (app/main.cpp startLevel): new game, open the level, play, nothing held.
    v.setInputRecorder(nullptr);
    // Runs inside the fade-out's switch, where the app's transition gate is still on: the replay is played with the gate off
    // (the recording already holds no input for the gated ticks; the app sets its gate again on its next tick).
    v.setInputLock(LevelViewer::kLockApp, false);
    v.setInputLock(LevelViewer::kLockEditor, false);
    v.newGame();
    v.setStopAtGoal(true);
    v.openLevel(levelIndex);
    v.setPlaying(true);
    v.releaseInput();
    for (size_t t = 0; t < inputs.size(); ++t) {
        v.setTestInput(inputFromMask(inputs[t]));
        v.tick();
        switch (v.takeEvent()) {
            case LevelViewer::Event::None: break;
            case LevelViewer::Event::Cleared:
                if (t + 1 == inputs.size()) return true;
                why = "cleared early, at tick " + std::to_string(t + 1) + " of " + std::to_string(inputs.size());
                return false;
            default:
                why = "the replay dies or runs out of time at tick " + std::to_string(t + 1);
                return false;
        }
    }
    why = "the replay ends before the goal";
    return false;
}

}  // namespace mvr
