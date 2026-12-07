// The level bot as a player feature (Beta 5.5): the reactive runner from tests/beat_bot.cpp, moved into the game so the editor can
// run it ("Can this be beaten?", "Watch bot play"). It reads the level only through LevelViewer's read-only views, so it plays
// exactly what the engine plays. One LevelBot = one attempt; the editor makes a new one per try (different jump timings).
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include "game/player/Player.h"

namespace mvr {

class LevelViewer;

struct BotSettings {
    int skill = 1;                 // 0 Rookie, 1 Normal, 2 Expert: how far ahead it looks and how early it reacts
    int speed = 1;                 // Watch bot play: simulation ticks per frame (1, 2 or 4)
    std::string character = "Mario";  // "Mario", "Luigi", "Toad" (Blue Toad), "YellowToad"
    int power = 0;                 // index into kBotPowers
    // Allowed moves
    bool run = true, stomp = true, swim = true, vines = true, pipes = true, doors = true;
    int tries = 3;                 // 1..8 attempts, each with different jump timings
    bool showPath = true;          // draw the path after a check
    bool ghost = true;             // a ghost Mario walks the path in the editor
};

struct BotPower { const char* label; bool big; int form; };  // form = powerup::Form value
inline constexpr std::array<BotPower, 5> kBotPowers = {{{"Small", false, 0}, {"Super", true, 0}, {"Fire", true, 1}, {"Ice", true, 3}, {"Raccoon", true, 4}}};
inline constexpr std::array<const char*, 3> kBotSkills = {"Rookie", "Normal", "Expert"};

// Things the bot walks to when it makes no progress: a placed vine to climb, a pipe to enter, a door.
struct BotTarget {
    enum Kind { Vine, PipeDown, PipeRight, PipeLeft, Door } kind = Vine;
    float x = 0, y = 0, top = 0;
    int used = 0;
};

class LevelBot {
public:
    void begin(const BotSettings& s, int attempt);
    PlayerInput think(LevelViewer& v, int tick);
    // What the bot sees as the reason it is stuck / died (call right after the attempt ends; x, y = Mario's last position).
    static std::string deathCause(LevelViewer& v, float x, float y);
    static std::string stuckCause(LevelViewer& v, float x, float y);  // (x, y) = where it got furthest

private:
    struct Variant { int holdFrames, lookahead; bool jumpEnemies; int edgeBias; };
    Variant var_{16, 2, true, 0};
    BotSettings set_;
    int jumpLeft_ = 0, stuckTicks_ = 0, lastStage_ = -1;
    float bestX_ = -1e9f;
    uint32_t rng_ = 12345;
    uint32_t next() { rng_ = rng_ * 1664525u + 1013904223u; return rng_ >> 16; }
    std::vector<BotTarget> targets_;
    int cur_ = -1, curTicks_ = 0, phase_ = 0, phaseTicks_ = 0, afterVine_ = 0, noRise_ = 0;
    float lastY_ = 0;
    int pickTarget(float x, float y) const;
};

}  // namespace mvr
