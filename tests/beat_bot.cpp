// Official-levels-beatable check, slice 2: a bot plays each level on the real engine and records its inputs; a clear is only
// counted once game/levels/ClearReplay.h verifyReplay() reproduces it (same inputs, same tick, no death). Levels it cannot clear
// get a stuck report: furthest progress, the cause it can see (wall / pit / enemy / water / no progress after a pipe) and a
// screenshot of the stuck point. Silent: run with SDL_AUDIODRIVER=dummy (build_lock sets it).
//   build/mvr_beat_bot <out dir> <data folder>... [--root N] [--only "a;b"] [--attempts K] [--ticks N]
//   <out dir>/beat_bot.md (report), replays/<level>.replay (base64(zlib(inputs)), the server's format), shots/<level>.png
// The bot (v2) is a reactive runner: hold right + run, jump walls / enemies, jump pits right at their edge (variants shift it),
// swim in water; when it makes no progress it walks to the nearest vine (climbs it, hops off to the right), pipe (Down on a
// top mouth, walks into a side mouth) or door (Up), each tried at most twice per stage, then wiggles.
// It gives no power-ups, so every clear is unassisted. K attempts per level with different jump timings (seeded, so
// reproducible); every attempt starts from a fresh start like the clear check does.
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>
#include "game/levels/ClearReplay.h"
#include "game/states/LevelViewer.h"

namespace fs = std::filesystem;
using namespace mvr;

namespace {
constexpr int T = Level::kTileSize;

std::string safe(std::string s) {
    for (char& c : s) if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_')) c = '_';
    return s;
}

struct Variant { int holdFrames, lookahead; bool jumpEnemies; int edgeBias; };  // edgeBias: pixels, jump this much earlier (+) / later (-) at a pit edge
const Variant kVariants[] = {{16, 2, true, 0}, {26, 2, true, -3}, {34, 3, true, 3}, {20, 3, false, -6}, {30, 2, true, 6}, {38, 3, true, 0}, {12, 2, true, -2}, {24, 3, true, 8}};

// Things the bot can walk to when it is stuck: a placed vine to climb, a pipe to enter, a door.
struct Target {
    enum Kind { Vine, PipeDown, PipeRight, PipeLeft, Door } kind;
    float x = 0;       // where to stand (centre x)
    float y = 0;       // feet y at the entrance / vine bottom
    float top = 0;     // vines: the top (px)
    int used = 0;      // how many times it was tried
};

std::vector<Target> targetsOf(LevelViewer& v) {
    std::vector<Target> out;
    const auto& raw = v.level().raw;
    if (auto it = raw.find("EventObject"); it != raw.end() && it->is_array())
        for (const auto& o : *it) {
            if (!o.is_object()) continue;
            const int type = o.value("Type", 0);
            const float x = static_cast<float>(o.value("X", 0.0)), y = static_cast<float>(o.value("Y", 0.0));
            if (type == 6019) { Target t{Target::Vine, x, y, y - 16.0f * std::max(1, o.value("Length", 3))}; out.push_back(t); }
            else if (type == 6023) out.push_back({Target::Door, x, y, 0, 0});
        }
    if (auto it = raw.find("MapObject"); it != raw.end() && it->is_array())
        for (const auto& o : *it) {
            if (!o.is_object() || o.value("Type", 0) != 1001) continue;
            const int tx = o.value("X", 0), ty = o.value("Y", 0), len = std::max(1, o.value("Length", 2)), dir = o.value("Direction", 0);
            if (dir == 1) out.push_back({Target::PipeDown, tx * 16.0f + 16.0f, ty * 16.0f, 0, 0});                          // mouth on top: stand on it, press Down
            else if (dir == 2) out.push_back({Target::PipeRight, tx * 16.0f - 10.0f, (ty + 2) * 16.0f, 0, 0});               // mouth at the left end: walk right into it
            else if (dir == 5) out.push_back({Target::PipeLeft, (tx + len) * 16.0f + 10.0f, (ty + 2) * 16.0f, 0, 0});       // mouth at the right end: walk left into it
        }
    return out;
}

struct Bot {
    Variant var;
    int jumpLeft = 0;
    int stuckTicks = 0;
    float bestX = -1e9f;
    int lastStage = -1;
    uint32_t rng = 12345;
    uint32_t next() { rng = rng * 1664525u + 1013904223u; return rng >> 16; }

    // stuck behaviour
    std::vector<Target> targets;
    int cur = -1, curTicks = 0, phase = 0, phaseTicks = 0, afterVine = 0;
    float lastY = 0;
    int noRise = 0;

    int pickTarget(float x, float y) {
        int best = -1;
        float bd = 1e9f;
        for (size_t i = 0; i < targets.size(); ++i) {
            const Target& t = targets[i];
            if (t.used >= 2) continue;
            const float d = std::fabs(t.x - x) + 0.5f * std::fabs(t.y - y) + 200.0f * static_cast<float>(t.used);
            if (d < bd) { bd = d; best = static_cast<int>(i); }
        }
        return best;
    }

    PlayerInput think(LevelViewer& v, int tick) {
        PlayerInput in;
        const float x = v.playerX(), y = v.playerY();
        const int tx = static_cast<int>(std::floor(x / T)), fy = static_cast<int>(std::floor((y - 1) / T));
        auto solid = [&](int cx, int cy) { return v.beatCollision(cx, cy) == TileCollision::Solid; };
        auto ground = [&](int cx, int cy) { const TileCollision c = v.beatCollision(cx, cy); return c == TileCollision::Solid || c == TileCollision::SemiSolid; };
        in.run = true;
        in.right = true;
        if (v.stage() != lastStage) { lastStage = v.stage(); bestX = -1e9f; stuckTicks = 0; targets = targetsOf(v); cur = -1; phase = 0; afterVine = 0; }
        if (x > bestX + 1.0f) { bestX = x; stuckTicks = 0; if (cur < 0) phase = 0; }
        else ++stuckTicks;
        const bool onGround = v.playerOnGround();

        // ---- a chosen target (vine / pipe / door), after the bot has made no progress for a while
        if (cur < 0 && stuckTicks > 50 && afterVine <= 0) {
            cur = pickTarget(x, y);
            curTicks = 0; phase = 0; phaseTicks = 0; noRise = 0; lastY = y;
            if (cur >= 0) ++targets[static_cast<size_t>(cur)].used;
        }
        if (afterVine > 0) { --afterVine; stuckTicks = 0; }  // walking on after leaving a vine: the normal rules, no breaker
        if (cur >= 0) {
            Target& t = targets[static_cast<size_t>(cur)];
            ++curTicks;
            const float dx = t.x - x;
            const float h = v.playerBig() ? 32.0f : 16.0f;
            if (t.kind == Target::Vine) {
                const bool touching = x + 6 >= t.x - 8 && x - 6 <= t.x + 8 && y - h <= t.y - 4 && y >= t.top;
                if (phase == 0) {  // go under it and jump up holding Up: the grab needs the body to touch it
                    in.right = dx > 4; in.left = dx < -4;
                    in.run = std::fabs(dx) > 40;
                    in.up = std::fabs(dx) < 10;
                    if (onGround && std::fabs(dx) < 10 && !touching) in.jump = (curTicks % 20) < 12;
                    if (touching && v.stage() == lastStage && std::fabs(dx) < 10) { phase = 1; phaseTicks = 0; lastY = y; noRise = 0; }
                } else {  // climbing: Up until the height stops changing, then hop off to the right
                    in.right = false; in.left = false; in.run = false;
                    in.up = true;
                    ++phaseTicks;
                    if (y < lastY - 0.2f) { lastY = y; noRise = 0; } else ++noRise;
                    if (noRise > 12 || y <= t.top + 2.0f) { in.up = false; in.right = true; in.jump = true; afterVine = 90; cur = -1; phase = 0; }
                }
                if (curTicks > 400) { cur = -1; phase = 0; }
                return in;
            }
            if (t.kind == Target::Door) {
                in.right = dx > 3; in.left = dx < -3; in.run = std::fabs(dx) > 40;
                if (std::fabs(dx) <= 6) { in.up = true; in.right = false; in.left = false; ++phaseTicks; }
                if (phaseTicks > 45 || curTicks > 400) { cur = -1; phaseTicks = 0; }
                return in;
            }
            if (t.kind == Target::PipeDown) {
                in.right = dx > 3; in.left = dx < -3; in.run = std::fabs(dx) > 40;
                if (std::fabs(dx) <= 6 && onGround) { in.down = true; in.right = false; in.left = false; ++phaseTicks; }
                if (phaseTicks > 45 || curTicks > 400) { cur = -1; phaseTicks = 0; }
                return in;
            }
            // horizontal pipes: get to the stand point, then walk into the mouth
            const bool intoRight = t.kind == Target::PipeRight;
            in.right = intoRight ? true : false;
            in.left = !intoRight;
            in.run = false;
            if ((intoRight && x < t.x - 4) || (!intoRight && x > t.x + 4)) { in.right = x < t.x; in.left = x > t.x; in.run = true; }
            if (curTicks > 300) { cur = -1; }
            return in;
        }

        // ---- the ordinary runner
        if (v.playerInWater()) {  // swim: right + a stroke every ~20 ticks
            in.jump = (tick % 20) < 6 || (tick % 7) == 0;
            return in;
        }
        bool wall = false, pit = false, enemy = false;
        int wallH = 0;
        for (int d = 1; d <= var.lookahead && !wall; ++d)
            if (solid(tx + d, fy) || (v.playerBig() && solid(tx + d, fy - 1))) {
                wall = true;
                for (int h = 0; h < 8 && solid(tx + d, fy - h); ++h) ++wallH;
            }
        if (!wall && onGround) {
            // Pit edge: the next cell has no ground. Jump only when Mario's centre is close to the edge (the run-jump distance is
            // what clears wide pits), shifted by the variant's edgeBias.
            bool supported = false;
            for (int dy = 1; dy <= 2 && !supported; ++dy) supported = ground(tx + 1, fy + dy);
            const bool groundHere = ground(tx, fy + 1);
            if (!supported && groundHere) {
                const float edge = (tx + 1) * 16.0f - x;  // px to the edge
                pit = edge < 9.0f + static_cast<float>(var.edgeBias);
            }
        }
        // Enemy on approach (b65): the trigger distance grows with the closing speed (a Goomba walking at him while he runs
        // closes ~4 px a tick, so a fixed 44 px came too late), and one just behind his centre still counts.
        if (var.jumpEnemies) {
            const float pvx = v.playerVx();
            for (const Enemy& e : v.enemies()) {
                // Level with him, or below and ahead (walking off a ledge onto them: CandyNights 1-1's cave, two Goombas
                // 48 px down; a jump there comes down on top of them instead of into their side).
                const float dy = e.y() - y;
                if (e.state() != Enemy::State::Walk || dy <= -24.0f || dy >= 80.0f) continue;
                const float ahead = e.x() - x, closing = std::max(0.0f, pvx - e.vx());
                if (ahead > -8.0f && ahead < 30.0f + 14.0f * closing) enemy = true;
            }
        }
        // Low ceiling (b65): under a ledge a full jump bonks and drops him back onto the enemy; a short hop clears a Goomba.
        int headroom = 0;
        while (headroom < 4 && !solid(tx, fy - 1 - headroom)) ++headroom;
        if (onGround && (wall || pit || enemy) && jumpLeft <= 0) {
            jumpLeft = (wallH >= 3 || pit) ? var.holdFrames + 12 : var.holdFrames;
            if (enemy && !wall && !pit && headroom < 4) jumpLeft = std::min(jumpLeft, 6);
        }
        if (jumpLeft > 0) { in.jump = true; --jumpLeft; }
        // last-resort wiggle when stuck a long time and no target worked
        if (stuckTicks > 220) {
            const int m = (stuckTicks / 40) % 4;
            if (m == 0) in.jump = (stuckTicks % 24) < 14;
            else if (m == 1) { in.right = false; in.left = true; }
            else if (m == 2) { in.right = (next() & 1) != 0; in.left = !in.right; in.jump = (next() & 3) == 0; }
        }
        return in;
    }
};

// What killed Mario, as seen right after the death event: a fall (below the stage), the nearest basic enemy, a hazard tile at his
// feet / body, time up, or "other" (a boss, fire bar, Thwomp... the object lists the bot cannot see yet).
std::string deathCauseOf(LevelViewer& v, float x, float y) {  // (x, y) = Mario one tick BEFORE the death started
    const float worldH = static_cast<float>(v.level().heightTiles * T);
    if (y > worldH - 20) return "fell into a pit / out of the stage";
    const Enemy* best = nullptr;
    float bd = 1e9f;
    for (const Enemy& e : v.enemies()) {
        const float d = std::fabs(e.x() - x) + std::fabs(e.y() - y);
        if (d < bd) { bd = d; best = &e; }
    }
    if (best && bd < 40.0f) {
        static const char* names[] = {"Goomba", "GreenKoopa", "RedKoopa", "Buzzy", "Spiny", "Piranha", "BulletBill", "SpikeTop"};
        return std::string("enemy ") + names[static_cast<int>(best->kind())];
    }
    const int tx = static_cast<int>(std::floor(x / T)), ty = static_cast<int>(std::floor((y - 8) / T));
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx) {
            const int id = v.level().tileAt(tx + dx, ty + dy);
            if (id == 66 || id == 136) return "hazard tile " + std::to_string(id) + (id == 66 ? " (spike)" : " (death block)");
        }
    return "other (a boss / bar / Thwomp / lava... not visible to the bot) near x tile " + std::to_string(tx);
}

struct Result { bool cleared = false; bool dead = false; int ticks = 0; int deathAt = 0; float bestProg = 0; float bestX = 0; int bestStage = 0; std::vector<uint8_t> inputs; int bestTick = 0; std::string cause; std::string deathCause; };

// Short deviations the death-repair search tries at a chosen tick (the engine is deterministic, so a prefix of recorded inputs
// replays exactly and only what comes after the deviation changes). Each: how many ticks it lasts, and what it does to the input
// the bot would have given.
constexpr int kAlts = 12;
int altDuration(int a) {
    static const int d[kAlts] = {8, 14, 22, 32, 10, 25, 45, 30, 30, 20, 12, 22};
    return d[a % kAlts];
}
PlayerInput applyAlt(int a, int j, PlayerInput in) {
    switch (a % kAlts) {
        case 0: in.jump = j < 8; break;                                         // short hop
        case 1: in.jump = j < 14; break;
        case 2: in.jump = j < 22; break;
        case 3: in.jump = j < 32; break;                                        // full jump
        case 4: case 5: case 6: in.right = false; in.run = false; break;       // stop and wait (10 / 25 / 45 ticks)
        case 7: in.run = false; break;                                          // walk
        case 8: in.run = false; in.jump = j < 16; break;                        // walk-jump
        case 9: in.right = false; in.run = false; in.down = true; break;       // duck
        case 10: in.right = false; in.left = true; break;                       // back off
        default: in.right = false; in.run = false; in.jump = j < 14; break;    // hop straight up
    }
    return in;
}

// `forced` (first forcedLen ticks) replays recorded inputs exactly; from altStart the alt deviation is applied on top of what
// the bot would do; afterwards the bot plays on. (The bot's own state is still updated during the forced part.)
Result run(LevelViewer& v, size_t index, const Variant& var, uint32_t seed, int maxTicks, const std::vector<uint8_t>* forced = nullptr,
           int forcedLen = 0, int alt = -1, int altStart = 0) {
    Result r;
    Bot bot;
    bot.var = var;
    bot.rng = seed;
    v.setInputRecorder(nullptr);
    v.newGame();
    v.setStopAtGoal(true);
    v.openLevel(index);
    v.setPlaying(true);
    v.releaseInput();
    const float levelW = static_cast<float>(v.level().widthTiles * T);
    float bestProgress = 0;
    int prevLives = v.lives();
    float preX = v.playerX(), preY = v.playerY();
    for (int t = 0; t < maxTicks; ++t) {
        PlayerInput in = bot.think(v, t);
        if (forced && t < forcedLen && t < static_cast<int>(forced->size())) in = inputFromMask((*forced)[static_cast<size_t>(t)]);
        else if (alt >= 0 && t >= altStart && t < altStart + altDuration(alt)) in = applyAlt(alt, t - altStart, in);
        r.inputs.push_back(inputMask(in));
        v.setTestInput(in);
        const float x0 = v.playerX(), y0 = v.playerY();
        v.tick();
        if (r.deathCause.empty() && v.lives() < prevLives) { r.deathCause = deathCauseOf(v, x0, y0); r.deathAt = t + 1; }  // the moment the death starts (the event comes after the death animation)
        prevLives = v.lives();
        (void)preX; (void)preY;
        const float prog = v.stage() == 0 ? v.playerX() : levelW + v.playerX();  // sub-stages count as further
        if (prog > bestProgress) { bestProgress = prog; r.bestProg = prog; r.bestTick = t + 1; r.bestStage = v.stage(); r.bestX = v.playerX(); }
        switch (v.takeEvent()) {
            case LevelViewer::Event::None: break;
            case LevelViewer::Event::Cleared: r.cleared = true; r.ticks = t + 1; return r;
            default:
                r.dead = true;
                r.ticks = t + 1;
                if (r.deathCause.empty()) r.deathCause = "time up / unknown";
                return r;
        }
    }
    r.ticks = maxTicks;
    return r;
}

// Death-repair search: take the inputs of an attempt that died at tick D, and for deviations (kAlts) at ticks a little before D
// replay the prefix and let the bot play on. A deviation that gets further becomes the new prefix and the search goes on from
// its death. No knowledge of the hazard is needed (Thwomps, fire bars, bosses, enemy timing): the deterministic engine does
// the looking. Wall-clock budget `seconds`. Returns true and the clearing inputs in `out` when the level clears.
using Clock = std::chrono::steady_clock;
bool repairSearch(LevelViewer& v, size_t index, const Result& start, int seconds, int maxTicks, std::vector<uint8_t>& out, int& trials) {
    const auto t0 = Clock::now();
    std::vector<uint8_t> prefix = start.inputs;
    auto deathOf = [](const Result& r) { return r.deathAt > 0 ? r.deathAt : r.ticks; };  // the tick the fatal hit happened, not the end of the death animation
    int deathTick = deathOf(start);
    float best = start.bestProg;
    trials = 0;
    for (int round = 0; round < 60; ++round) {
        bool improved = false;
        for (int back : {6, 12, 18, 30, 45, 70, 100, 150, 220}) {
            const int k = deathTick - back;
            if (k < 0) continue;
            for (int alt = 0; alt < kAlts; ++alt) {
                if (std::chrono::duration<double>(Clock::now() - t0).count() > seconds) return false;
                Result r = run(v, index, kVariants[0], 777u, maxTicks, &prefix, k, alt, k);
                ++trials;
                if (r.cleared) { out = r.inputs; return true; }
                if (r.bestProg > best + 6.0f) {
                    best = r.bestProg;
                    prefix = r.inputs;
                    deathTick = deathOf(r);
                    improved = true;
                    break;
                }
            }
            if (improved) break;
        }
        if (!improved) return false;
    }
    return false;
}

// What the bot saw at the end of a failed attempt, as a short cause.
std::string causeAt(LevelViewer& v, const Result& r) {
    if (r.dead) return "died: " + r.deathCause;
    const int tx = static_cast<int>(std::floor(v.playerX() / T)), fy = static_cast<int>(std::floor((v.playerY() - 1) / T));
    if (v.playerInWater()) return "stuck swimming";
    int wallH = 0;
    for (int h = 0; h < 10 && v.beatCollision(tx + 1, fy - h) == TileCollision::Solid; ++h) ++wallH;
    if (wallH >= 3) return "wall " + std::to_string(wallH) + " tiles high at x tile " + std::to_string(tx + 1);
    if (wallH > 0) return "low wall at x tile " + std::to_string(tx + 1);
    bool ground = false;
    for (int dy = 1; dy <= 3; ++dy) ground = ground || v.beatCollision(tx + 1, fy + dy) != TileCollision::None;
    if (!ground) return "pit / gap at x tile " + std::to_string(tx + 1);
    return "no progress at x tile " + std::to_string(tx) + " (a door, key, switch or lift the bot cannot use?)";
}
}  // namespace

// --script <file>: a hand-written replay. One segment per line, "<buttons> <ticks>": buttons joined by '+' from L R U D B (run)
// J (jump) I (item), or '-' for nothing; '#' starts a comment. The segments play from a fresh start on the first --file / --only
// level; the trace prints the player every `trace` ticks, the death cause, and a shot of the last frame. A clear is checked
// with verifyReplay and saved as replays/<level>.replay (the inputs cut at the clearing tick).
std::vector<uint8_t> readScript(const std::string& path) {
    std::vector<uint8_t> out;
    std::ifstream f(path);
    std::string line;
    while (std::getline(f, line)) {
        if (const size_t h = line.find('#'); h != std::string::npos) line.resize(h);
        std::istringstream in(line);
        std::string b;
        int n = 0;
        if (!(in >> b >> n) || n <= 0) continue;
        uint8_t m = 0;
        for (char c : b) m |= c == 'L' ? 1 : c == 'R' ? 2 : c == 'U' ? 4 : c == 'D' ? 8 : c == 'B' ? 16 : c == 'J' ? 32 : c == 'I' ? 64 : 0;
        out.insert(out.end(), static_cast<size_t>(n), m);
    }
    return out;
}

void saveShot(SDL_Renderer* rr, SDL_Texture* target, LevelViewer& v, const std::string& path) {
    std::vector<uint32_t> px(416 * 240);
    SDL_SetRenderTarget(rr, target);
    v.render(1.0);
    SDL_RenderReadPixels(rr, nullptr, SDL_PIXELFORMAT_ARGB8888, px.data(), 416 * 4);
    SDL_SetRenderTarget(rr, nullptr);
    SDL_Surface* sf = SDL_CreateRGBSurfaceWithFormatFrom(px.data(), 416, 240, 32, 416 * 4, SDL_PIXELFORMAT_ARGB8888);
    IMG_SavePNG(sf, path.c_str());
    SDL_FreeSurface(sf);
}

int playScript(LevelViewer& v, size_t index, const std::vector<uint8_t>& inputs, int trace, const fs::path& out, SDL_Renderer* rr, SDL_Texture* target) {
    const std::string label = v.levelLabel(index);
    v.setInputRecorder(nullptr);
    v.newGame();
    v.setStopAtGoal(true);
    v.openLevel(index);
    v.setPlaying(true);
    v.releaseInput();
    int prevLives = v.lives();
    std::printf("script %s: %zu ticks, level %d tiles wide\n", label.c_str(), inputs.size(), v.level().widthTiles);
    for (size_t t = 0; t < inputs.size(); ++t) {
        const float x0 = v.playerX(), y0 = v.playerY();
        v.setTestInput(inputFromMask(inputs[t]));
        v.tick();
        if (v.lives() < prevLives) {
            std::printf("t %zu: DIED (%s) at x %.1f y %.1f stage %d\n", t + 1, deathCauseOf(v, x0, y0).c_str(), x0, y0, v.stage());
            saveShot(rr, target, v, (out / "shots" / ("script_" + safe(label) + ".png")).string());
            return 1;
        }
        prevLives = v.lives();
        if (trace > 0 && (t + 1) % static_cast<size_t>(trace) == 0)
            std::printf("t %zu: stage %d x %.1f (tile %d) y %.1f in 0x%02x\n", t + 1, v.stage(), v.playerX(), static_cast<int>(v.playerX()) / T, v.playerY(), inputs[t]);
        const LevelViewer::Event e = v.takeEvent();
        if (e == LevelViewer::Event::Cleared) {
            std::vector<uint8_t> cut(inputs.begin(), inputs.begin() + static_cast<std::ptrdiff_t>(t + 1));
            std::string why;
            const bool ok = verifyReplay(v, index, cut, why);
            std::printf("t %zu: CLEARED; verifyReplay %s%s\n", t + 1, ok ? "ok" : "FAILED: ", ok ? "" : why.c_str());
            if (!ok) return 1;
            const std::string rp = (out / "replays" / (safe(label) + ".replay")).string();
            std::ofstream f(rp, std::ios::binary);
            const std::string enc = encodeReplay(cut);
            f.write(enc.data(), static_cast<std::streamsize>(enc.size()));
            std::printf("replay: %s\n", rp.c_str());
            return 0;
        }
        if (e != LevelViewer::Event::None) { std::printf("t %zu: level ended without a clear\n", t + 1); return 1; }
    }
    std::printf("end of script: stage %d x %.1f (tile %d) y %.1f, no clear\n", v.stage(), v.playerX(), static_cast<int>(v.playerX()) / T, v.playerY());
    saveShot(rr, target, v, (out / "shots" / ("script_" + safe(label) + ".png")).string());
    return 1;
}

int main(int argc, char** argv) {
    std::vector<std::string> pos, dirs, only, files;  // files: level files outside the data folders (tools/check_levels.ps1)
    std::string script;
    int trace = 30;
    int onlyRoot = -1, attempts = 6, maxTicks = 7200, repairSeconds = 40;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--root" && i + 1 < argc) onlyRoot = std::atoi(argv[++i]);
        else if (a == "--attempts" && i + 1 < argc) attempts = std::clamp(std::atoi(argv[++i]), 1, 8);
        else if (a == "--ticks" && i + 1 < argc) maxTicks = std::atoi(argv[++i]);
        else if (a == "--file" && i + 1 < argc) files.push_back(argv[++i]);
        else if (a == "--script" && i + 1 < argc) script = argv[++i];
        else if (a == "--trace" && i + 1 < argc) trace = std::atoi(argv[++i]);
        else if (a == "--repair" && i + 1 < argc) repairSeconds = std::atoi(argv[++i]);  // seconds of death-repair search per level (0 = off)
        else if (a == "--only" && i + 1 < argc) {
            std::string s = argv[++i], cur;
            for (char c : s + ";") { if (c == ';') { if (!cur.empty()) only.push_back(cur); cur.clear(); } else cur += c; }
        } else pos.push_back(a);
    }
    if (pos.size() < 2) { std::printf("usage: mvr_beat_bot <out dir> <data folder>... [--root N] [--only \"a;b\"] [--attempts K] [--ticks N]\n"); return 2; }
    const fs::path out = pos[0];
    dirs.assign(pos.begin() + 1, pos.end());
    fs::create_directories(out / "replays");
    fs::create_directories(out / "shots");
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("beat bot", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* rr = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    SDL_Texture* target = SDL_CreateTexture(rr, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 416, 240);
    LevelViewer v(rr, dirs);
    std::set<size_t> fileIdx;
    for (const std::string& f : files) fileIdx.insert(v.addLevelFile(f));
    if (!script.empty()) {  // hand replay: the first --file level, else the first level matching --only
        for (size_t i = 0; i < v.levelCount(); ++i) {
            const std::string label = v.levelLabel(i);
            if (!fileIdx.empty() ? fileIdx.count(i) != 0 : (only.empty() || label.find(only[0]) != std::string::npos))
                return playScript(v, i, readScript(script), trace, out, rr, target);
        }
        std::printf("script: no matching level\n");
        return 2;
    }

    struct Row { std::string folder, level, status, detail, replay, shot; int attempts = 0; int ticks = 0; int percent = 0; };
    std::vector<Row> rows;
    int cleared = 0, total = 0;
    std::map<std::string, int> deathTally;  // death cause (without the position) -> levels whose best attempt died of it
    for (size_t i = 0; i < v.levelCount(); ++i) {
        if (!fileIdx.empty()) { if (!fileIdx.count(i)) continue; }
        else if (onlyRoot >= 0 && static_cast<int>(v.levelRoot(i)) != onlyRoot) continue;
        const std::string label = v.levelLabel(i);
        if (!only.empty() && std::none_of(only.begin(), only.end(), [&](const std::string& o) { return label.find(o) != std::string::npos; })) continue;
        ++total;
        Row row;
        row.folder = fs::path(dirs[std::min(v.levelRoot(i), dirs.size() - 1)]).filename().string();
        row.level = label;
        Result best;
        bool have = false;
        try {
            for (int k = 0; k < attempts; ++k) {
                Result r = run(v, i, kVariants[k % 8], 777u + static_cast<uint32_t>(k) * 101u, maxTicks);
                ++row.attempts;
                if (r.cleared) {
                    std::string why;
                    if (verifyReplay(v, i, r.inputs, why)) {
                        row.status = "CLEARED";
                        row.ticks = r.ticks;
                        row.replay = (out / "replays" / (safe(label) + ".replay")).string();
                        std::ofstream f(row.replay, std::ios::binary);
                        const std::string enc = encodeReplay(r.inputs);
                        f.write(enc.data(), static_cast<std::streamsize>(enc.size()));
                        ++cleared;
                        have = false;
                        break;
                    }
                    row.detail = "bot cleared but the replay did not verify: " + why;
                    r.cleared = false;
                }
                if (!have || r.bestX > best.bestX || r.bestStage > best.bestStage) { best = std::move(r); have = true; }
            }
            if (row.status.empty() && repairSeconds > 0 && have && best.dead) {  // the plain bot died: search deviations before the death
                std::vector<uint8_t> found;
                int trials = 0;
                if (repairSearch(v, i, best, repairSeconds, maxTicks, found, trials)) {
                    std::string why;
                    if (verifyReplay(v, i, found, why)) {
                        row.status = "CLEARED";
                        row.ticks = static_cast<int>(found.size());
                        row.detail = "found by the death-repair search (" + std::to_string(trials) + " trials)";
                        row.replay = (out / "replays" / (safe(label) + ".replay")).string();
                        std::ofstream f(row.replay, std::ios::binary);
                        const std::string enc = encodeReplay(found);
                        f.write(enc.data(), static_cast<std::streamsize>(enc.size()));
                        ++cleared;
                    } else row.detail = "repair search cleared but the replay did not verify: " + why;
                } else row.detail = "repair search: " + std::to_string(trials) + " trials, no clear";
            }
            if (row.status.empty()) {
                row.status = "STUCK";
                // re-play the best attempt up to its best tick and look at the scene
                v.setInputRecorder(nullptr);
                v.newGame();
                v.setStopAtGoal(true);
                v.openLevel(i);
                v.setPlaying(true);
                v.releaseInput();
                for (int t = 0; t < best.bestTick && t < static_cast<int>(best.inputs.size()); ++t) { v.setTestInput(inputFromMask(best.inputs[static_cast<size_t>(t)])); v.tick(); v.takeEvent(); }
                row.detail = (row.detail.empty() ? "" : row.detail + "; ") + causeAt(v, best);
                if (best.dead) { std::string c = best.deathCause; const size_t nr = c.find(" near x tile"); if (nr != std::string::npos) c.resize(nr); ++deathTally[c]; }
                row.percent = static_cast<int>(100.0f * best.bestX / std::max(1.0f, static_cast<float>(v.level().widthTiles * T)));
                std::vector<uint32_t> px(416 * 240);
                SDL_SetRenderTarget(rr, target);
                v.render(1.0);
                SDL_RenderReadPixels(rr, nullptr, SDL_PIXELFORMAT_ARGB8888, px.data(), 416 * 4);
                SDL_SetRenderTarget(rr, nullptr);
                SDL_Surface* sf = SDL_CreateRGBSurfaceWithFormatFrom(px.data(), 416, 240, 32, 416 * 4, SDL_PIXELFORMAT_ARGB8888);
                row.shot = (out / "shots" / (safe(label) + ".png")).string();
                IMG_SavePNG(sf, row.shot.c_str());
                SDL_FreeSurface(sf);
            }
        } catch (const std::exception& ex) {
            row.status = "ERROR";
            row.detail = ex.what();
        }
        std::printf("%s: %s%s\n", label.c_str(), row.status.c_str(), row.detail.empty() ? "" : (" (" + row.detail + ")").c_str());
        std::fflush(stdout);
        rows.push_back(std::move(row));
    }
    std::ofstream md(out / "beat_bot.md");
    md << "# Official levels beatable: bot (slice 2)\n\nTool `tests/beat_bot.cpp`. CLEARED = the bot's inputs were replayed by the engine (verifyReplay: same inputs, clears on the last tick, no death). "
          "The bot (v1) is a reactive runner and gives no power-ups, so a clear is unassisted; STUCK means this bot did not get through, not that the level is unbeatable: read the cause and the shot.\n\n"
       << cleared << " of " << total << " levels cleared.\n\n| folder | level | status | attempts | ticks | progress | detail | replay | shot |\n|---|---|---|---|---|---|---|---|---|\n";
    for (const Row& r : rows)
        md << "| " << r.folder << " | " << r.level << " | " << r.status << " | " << r.attempts << " | " << (r.ticks ? std::to_string(r.ticks) : "") << " | " << (r.percent ? std::to_string(r.percent) + "%" : "")
           << " | " << r.detail << " | " << (r.replay.empty() ? "" : fs::path(r.replay).filename().string()) << " | " << (r.shot.empty() ? "" : fs::path(r.shot).filename().string()) << " |\n";
    md.close();
    std::printf("%d of %d cleared\n", cleared, total);
    std::fflush(stdout);
    std::_Exit(0);
}
