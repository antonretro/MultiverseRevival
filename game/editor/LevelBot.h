// The level bot as a player feature (Beta 5.5): the reactive runner from tests/beat_bot.cpp, moved into the game so the editor can
// run it ("Can this be beaten?", "Watch bot play"). It reads the level only through LevelViewer's read-only views, so it plays
// exactly what the engine plays. One LevelBot = one attempt; the editor makes a new one per try (different jump timings).
// b6 (Splunkin Groveyard): a route planner on top. Each stage gets a map of the places Mario can stand and the walks, jumps and
// drops between them (jump arcs simulated against the real collision, crates included); the stage graph (pipes, doors, boundary
// warps with their StageName) says which exit leads to the goal; a shortest-path pass from the goal (or that exit) gives every
// place a cost, and the bot takes the move that lowers it. Enemies, lifts and moving hazards are handled as it goes (stomp, jump
// over, wait). Moves it tried that did not work cost more next time, so it backtracks and tries another way.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include "game/player/Player.h"

namespace mvr {

class LevelViewer;

struct BotSettings {
    // ---- saved with the level (Design.Bot): they decide the verdict, so everyone who opens the level re-checks the same way
    std::string character = "Mario";  // "Mario", "Luigi", "Toad" (Blue Toad), "YellowToad"
    int power = 0;                 // index into kBotPowers
    int skill = 1;                 // 0 Rookie, 1 Normal, 2 Expert: how far ahead it looks and how early it reacts
    int effort = 1;                // 0 Fast, 1 Normal, 2 Thorough: how many tries (kBotEfforts)
    int timeLimit = 1;             // 0 one minute, 1 two, 2 five: the longest one try may play (kBotTimes)
    // Allowed moves
    bool run = true, stomp = true, swim = true, vines = true, pipes = true, doors = true;
    bool spin = false, pound = false, wall = false;  // off by default: the bot plays as it always did until you let it
    bool cardsOnly = true;         // spin / pound / wall only where the level's ability cards allow them
    bool goals = true;             // the clear conditions (coins, keys, ...) must be met to clear; off = the flag is enough
    int tries = 3;                 // 1..8 attempts, each with different jump timings (set by effort)
    // ---- the player's own (editor_ui.json): how the answer is shown
    float speed = 1.0f;            // Watch bot play: 0.5, 1, 2 or 4 simulation ticks per frame
    bool showPath = true;          // draw the path after a check
    bool ghost = true;             // a ghost Mario walks the path in the editor
    // Collect (b6, Anthony: "play more like a person"): short detours for coins, ? blocks and bricks with something in them and
    // the power-up that comes out, then it plays with the power-up (fireballs / ice balls / hammers at enemies ahead, the tail up
    // close, big Mario breaks bricks in his way). Never a long way back, never a pit for a coin. The player's own choice, one per
    // button: on for "Watch bot play" (it is a show), off for "Can this be beaten?" (the verdict stays fast).
    bool collectWatch = true, collectCheck = false;
    bool collect = false;          // this run's switch (the editor sets it from the two above when a run starts)
};

struct BotEffort { const char* label; int tries; int idleTicks; };
inline constexpr std::array<BotEffort, 3> kBotEfforts = {{{"Fast", 1, 300}, {"Normal", 3, 600}, {"Thorough", 8, 900}}};
struct BotTime { const char* label; int ticks; };
inline constexpr std::array<BotTime, 3> kBotTimes = {{{"1 min", 3600}, {"2 min", 7200}, {"5 min", 18000}}};
inline constexpr std::array<float, 4> kBotSpeeds = {0.5f, 1.0f, 2.0f, 4.0f};

struct BotPower { const char* label; bool big; int form; };  // form = powerup::Form value
inline constexpr std::array<BotPower, 5> kBotPowers = {{{"Small", false, 0}, {"Super", true, 0}, {"Fire", true, 1}, {"Ice", true, 3}, {"Raccoon", true, 4}}};
inline constexpr std::array<const char*, 3> kBotSkills = {"Rookie", "Normal", "Expert"};

class LevelBot {
public:
    void begin(const BotSettings& s, int attempt);
    PlayerInput think(LevelViewer& v, int tick);
    // What the bot sees as the reason it is stuck / died (call right after the attempt ends; x, y = Mario's last position).
    static std::string deathCause(LevelViewer& v, float x, float y);
    static std::string stuckCause(LevelViewer& v, float x, float y);  // (x, y) = where it got furthest

    // ---- what the bot reads (also tests/levelbot_probe.cpp): all built from LevelViewer's read-only views
    struct Threat {
        const char* name = "";
        float x = 0, y = 0, hw = 8, h = 16, vx = 0;  // y = feet (bottom of the box)
        bool stompable = true;   // a jump on its head is safe
        bool shot = false;       // a projectile (hammer, fireball, boomerang): jump it / wait, never stomp
        int delay = 0;           // > 0: a shot not fired yet, leaving (x, y) this many ticks from now
    };
    static std::vector<Threat> threats(const LevelViewer& v);
    struct Mark { float x, y; char ch; };  // the map's labels: G goal, P/D/B exits, V vine, C crate
    static std::vector<Mark> marks(LevelViewer& v);
    static bool tileHurts(const LevelViewer& v, int tx, int ty);
    std::string debugLine() const;  // the current plan in one line (probe traces)
    int coinsTaken() const { return coinsSeen_; }
    // the map as built (probe): per tile, 0 / 1 stand / 2 vine, and the cost to the goal from there (1e30 = no way)
    const std::vector<uint8_t>& standMap() const { return stand_; }
    const std::vector<float>& costMap() const { return cost_; }

    // ---- the stage map (public for the probe; one per stage, rebuilt when the stage or its solids change)
    enum class Move : uint8_t { Walk, Jump, Drop, Climb, Leave };
    struct Edge { int to; float cost; Move move; int8_t dir; uint8_t hold; float landX; };
    enum class Act : uint8_t { None, Goal, PipeDown, PipeUp, WalkRight, WalkLeft, DoorUp, ClimbTop, JumpTop, FallOut };
    struct Trigger { int node; float cost; Act act; float x; };  // a place where an action finishes the stage (goal / exit)

private:
    struct Variant { int holdFrames, lookahead; bool jumpEnemies; int edgeBias; };
    Variant var_{16, 2, true, 0};
    BotSettings set_;
    int attempt_ = 0;
    uint32_t rng_ = 12345;
    uint32_t next() { rng_ = rng_ * 1664525u + 1013904223u; return rng_ >> 16; }

    // the map
    int w_ = 0, h_ = 0, stage_ = -1, builtBig_ = -1;
    uint64_t solidHash_ = 0;
    std::vector<uint8_t> cell_;         // per tile: bit0 blocks, bit1 holds Mario up (solid / semi / crate top), bit2 hurts, bit3 vine
    std::vector<uint8_t> stand_;        // per tile: Mario can stand with his feet in this cell
    std::vector<std::vector<Edge>> out_;
    std::vector<float> cost_;           // per tile: the cheapest way to the goal / the right exit from here
    std::vector<int> trig_;             // per tile: index into trigs_ (-1 none)
    std::vector<Trigger> trigs_;
    std::vector<float> penalty_;        // per tile: moves out of here that failed (backtracking)
    std::vector<int> prevStages_;       // stages walked through (a return pipe goes back to the last)
    std::string targetText_;
    bool goalHere_ = false;
    // The map is (re)built a slice at a time (a few ms a tick): the plan in use stays until the new one is done.
    struct PendingBuild {
        bool active = false;
        int stage = -1, w = 0, h = 0, big = 0;
        size_t next = 0;  // the next tile whose moves are worked out
        std::vector<uint8_t> cell, stand;
        std::vector<std::vector<Edge>> out;
    };
    PendingBuild pend_;
    mutable int sims_ = 0;  // simulate() calls so far (the unit of the build's work budget)
    static constexpr int kSimsPerTick = 600;
    void build(LevelViewer& v);  // all at once (the first tick)
    void beginBuild(LevelViewer& v);
    bool buildSlice(int simBudget);  // true once every tile is done
    void finishBuild(LevelViewer& v);
    void swapPending();
    static uint64_t hashCells(const std::vector<uint8_t>& c);
    void rasterize(LevelViewer& v, std::vector<uint8_t>& out) const;
    void planCosts(LevelViewer& v);
    bool blocks(int x, int y) const;
    bool holds(int x, int y) const;
    bool canStand(int x, int y, bool big) const;
    bool simulate(float x0, float feet0, float vx, float vy0, int hold, int dir, bool big, int& landNode, float& landX, int& ticks) const;
    int nodeAt(float x, float y, bool onGround) const;

    // following the plan
    int curEdgeFrom_ = -1, curEdge_ = -1, edgeTicks_ = 0, airTicks_ = 0, jumpHeld_ = 0, holdWant_ = 0;
    float landX_ = 0;
    bool airborne_ = false, wasGround_ = true;
    int lastNode_ = -1, nodeTicks_ = 0, waitTicks_ = 0, actTicks_ = 0;
    float bestCost_ = 1e30f;
    int noBetter_ = 0;
    int prevRun_ = 0, prevJump_ = 0, shotCool_ = 0;
    int coinsSeen_ = 0;
    std::vector<std::pair<int, int>> piranhaDown_;  // piranha (x, y key) -> ticks it has been down in its pipe
    // the old reactive runner (when the map has no way: no goal reachable it knows of)
    int jumpLeft_ = 0, stuckTicks_ = 0;
    bool spinJump_ = false;
    float bestX_ = -1e9f;
    PlayerInput runner(LevelViewer& v, int tick, int dirWanted);
    // collect: a short detour (coin / block / power-up) the plan follows first
    int detour_ = -1, detourKind_ = 0, detourTicks_ = 0;
    float detourX_ = 0, detourY_ = 0;
    std::vector<int> detourDone_;
    std::vector<float> detourDist_;
    void pickDetour(LevelViewer& v, int here);
};

}  // namespace mvr
