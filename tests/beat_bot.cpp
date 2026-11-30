// Official-levels-beatable check, slice 2: a bot plays each level on the real engine and records its inputs; a clear is only
// counted once game/levels/ClearReplay.h verifyReplay() reproduces it (same inputs, same tick, no death). Levels it cannot clear
// get a stuck report: furthest progress, the cause it can see (wall / pit / enemy / water / no progress after a pipe) and a
// screenshot of the stuck point. Silent: run with SDL_AUDIODRIVER=dummy (build_lock sets it).
//   build/mvr_beat_bot <out dir> <data folder>... [--root N] [--only "a;b"] [--attempts K] [--ticks N]
//   <out dir>/beat_bot.md (report), replays/<level>.replay (base64(zlib(inputs)), the server's format), shots/<level>.png
// The bot (v1) is a plain reactive runner: hold right + run, jump walls / pits / enemies, swim up in water, and when no
// progress for 90 ticks cycle through breakers (repeat jumps, run-up from the left, Down on a pipe, Up on a door / vine).
// It gives no power-ups, so every clear is unassisted. K attempts per level with different jump timings (seeded, so
// reproducible); every attempt starts from a fresh start like the clear check does.
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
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

struct Variant { int holdFrames, lookahead; bool jumpEnemies; };
const Variant kVariants[] = {{16, 2, true}, {26, 2, true}, {34, 3, true}, {20, 3, false}, {30, 2, false}, {38, 3, true}, {12, 2, true}, {24, 3, true}};

struct Bot {
    Variant var;
    int jumpLeft = 0;
    int stuckTicks = 0, breaker = 0, breakerTicks = 0;
    float bestX = -1e9f;
    int lastStage = 0;
    uint32_t rng = 12345;
    uint32_t next() { rng = rng * 1664525u + 1013904223u; return rng >> 16; }

    PlayerInput think(LevelViewer& v, int tick) {
        PlayerInput in;
        const float x = v.playerX(), y = v.playerY();
        const int tx = static_cast<int>(std::floor(x / T)), fy = static_cast<int>(std::floor((y - 1) / T));
        auto solid = [&](int cx, int cy) { return v.beatCollision(cx, cy) == TileCollision::Solid; };
        auto ground = [&](int cx, int cy) { const TileCollision c = v.beatCollision(cx, cy); return c == TileCollision::Solid || c == TileCollision::SemiSolid; };
        in.run = true;
        in.right = true;
        if (v.stage() != lastStage) { lastStage = v.stage(); bestX = -1e9f; stuckTicks = 0; breaker = 0; }
        if (x > bestX + 1.0f) { bestX = x; stuckTicks = 0; breakerTicks = 0; breaker = 0; }
        else ++stuckTicks;

        const bool onGround = v.playerOnGround();
        if (v.playerInWater()) {  // swim: right + a stroke every ~20 ticks, more when low
            in.jump = (tick % 20) < 6 || (tick % 7) == 0;
            return in;
        }
        // what is ahead (cells to the right of Mario's body)
        bool wall = false, pit = false, enemy = false;
        int wallH = 0;
        for (int d = 1; d <= var.lookahead && !wall; ++d)
            if (solid(tx + d, fy) || (v.playerBig() && solid(tx + d, fy - 1))) {
                wall = true;
                for (int h = 0; h < 8 && solid(tx + d, fy - h); ++h) ++wallH;
            }
        if (!wall && onGround) {
            bool supported = false;
            for (int dy = 1; dy <= 2 && !supported; ++dy) supported = ground(tx + 1, fy + dy);  // ground next cell (or one step down)
            pit = !supported && !ground(tx + 2, fy + 1);
        }
        if (var.jumpEnemies)
            for (const Enemy& e : v.enemies())
                if (e.state() == Enemy::State::Walk && e.x() > x && e.x() - x < 40.0f && std::fabs(e.y() - y) < 24.0f) enemy = true;
        if (onGround && (wall || pit || enemy) && jumpLeft <= 0) jumpLeft = wallH >= 3 ? var.holdFrames + 10 : var.holdFrames;
        if (jumpLeft > 0) { in.jump = true; --jumpLeft; }

        // breakers when no progress for 90 ticks
        if (stuckTicks > 90) {
            ++breakerTicks;
            switch (breaker % 5) {
                case 0: in.jump = (breakerTicks % 24) < 14; break;                                   // repeated full jumps
                case 1: if (breakerTicks < 25) { in.right = false; in.left = true; } else in.jump = (breakerTicks % 30) < 20; break;  // run-up
                case 2: in.right = false; in.down = true; break;                                     // into a pipe
                case 3: in.right = false; in.up = true; break;                                       // a door / vine
                default: in.right = (next() & 1) != 0; in.left = !in.right; in.jump = (next() & 3) == 0; break;
            }
            if (breakerTicks > 40) { breakerTicks = 0; ++breaker; }
        }
        return in;
    }
};

struct Result { bool cleared = false; bool dead = false; int ticks = 0; float bestX = 0; int bestStage = 0; std::vector<uint8_t> inputs; int bestTick = 0; std::string cause; };

Result run(LevelViewer& v, size_t index, const Variant& var, uint32_t seed, int maxTicks) {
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
    for (int t = 0; t < maxTicks; ++t) {
        const PlayerInput in = bot.think(v, t);
        r.inputs.push_back(inputMask(in));
        v.setTestInput(in);
        v.tick();
        const float prog = v.stage() == 0 ? v.playerX() : levelW + v.playerX();  // sub-stages count as further
        if (prog > bestProgress) { bestProgress = prog; r.bestTick = t + 1; r.bestStage = v.stage(); r.bestX = v.playerX(); }
        switch (v.takeEvent()) {
            case LevelViewer::Event::None: break;
            case LevelViewer::Event::Cleared: r.cleared = true; r.ticks = t + 1; return r;
            default: r.dead = true; r.ticks = t + 1; return r;
        }
    }
    r.ticks = maxTicks;
    return r;
}

// What the bot saw at the end of a failed attempt, as a short cause.
std::string causeAt(LevelViewer& v, const Result& r) {
    if (r.dead) return "died";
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

int main(int argc, char** argv) {
    std::vector<std::string> pos, dirs, only;
    int onlyRoot = -1, attempts = 6, maxTicks = 7200;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--root" && i + 1 < argc) onlyRoot = std::atoi(argv[++i]);
        else if (a == "--attempts" && i + 1 < argc) attempts = std::clamp(std::atoi(argv[++i]), 1, 8);
        else if (a == "--ticks" && i + 1 < argc) maxTicks = std::atoi(argv[++i]);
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

    struct Row { std::string folder, level, status, detail, replay, shot; int attempts = 0; int ticks = 0; int percent = 0; };
    std::vector<Row> rows;
    int cleared = 0, total = 0;
    for (size_t i = 0; i < v.levelCount(); ++i) {
        if (onlyRoot >= 0 && static_cast<int>(v.levelRoot(i)) != onlyRoot) continue;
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
                row.detail = (row.detail.empty() ? "" : row.detail + "; ") + causeAt(v, best) + (best.dead ? " (best attempt died)" : "");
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
