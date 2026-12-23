#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "game/player/Player.h"

namespace mvr {

class LevelViewer;

// Clear check: the creator beats their level start to goal once, and the game records what the player held on every 60 Hz tick
// (one byte per tick: L=1 R=2 U=4 D=8 Run=16 Jump=32). The same bytes, fed back tick by tick, must reach the goal on the very
// same tick. That replay goes to the server as part of the clear proof (docs/server_api.md), and the game checks it itself first.
constexpr int kClearFps = 60;

constexpr uint8_t kTalkTapBit = 128;  // a click / tap on a talk prompt this tick (LevelViewer::requestTalk); older replays never set it

inline uint8_t inputMask(const PlayerInput& in) {
    return static_cast<uint8_t>((in.left ? 1 : 0) | (in.right ? 2 : 0) | (in.up ? 4 : 0) | (in.down ? 8 : 0) | (in.run ? 16 : 0) | (in.jump ? 32 : 0) |
                                (in.item ? 64 : 0));  // Item=64 (item box release; older replays never set it)
}
inline PlayerInput inputFromMask(uint8_t m) {
    PlayerInput in;
    in.left = m & 1;
    in.right = m & 2;
    in.up = m & 4;
    in.down = m & 8;
    in.run = m & 16;
    in.jump = m & 32;
    in.item = m & 64;
    return in;
}

// The replay as the server wants it: base64(zlib(bytes)). Empty replay -> "".
std::string encodeReplay(const std::vector<uint8_t>& inputs);
std::vector<uint8_t> decodeReplay(const std::string& text);  // empty on damage

// Re-plays `inputs` on level `levelIndex` of `v` from a fresh start (new game, no checkpoint) and reports whether the level is
// cleared on exactly the last tick (and not before, and without dying). `v` is left in an unspecified state: reopen a level
// before using it. `why` explains a failure. The viewer needs no window: a software renderer is enough.
// `alwaysRun`: the run was played with Options > Always run on (the proof's "always_run", N-28). The recording holds the raw
// buttons, so the replay turns the option on itself; the viewer's own setting is put back afterwards.
bool verifyReplay(LevelViewer& v, size_t levelIndex, const std::vector<uint8_t>& inputs, std::string& why, bool alwaysRun = false);

}  // namespace mvr
