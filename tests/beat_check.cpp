// Official-levels-beatable check, slice 1: the STATIC pass. A static check can only prove a level is NOT beatable (no goal,
// goal cut off even for a very generous Mario); it can never prove one beatable. Proof (a replay the engine verifies) is the
// bot of slice 2. Per level and stage:
//   NO_START          no Starting Point (1003) in the main stage (the viewer falls back to a default spot)
//   NO_GOAL           no goal object in any stage (Flagpole 6001, Castle 6002, Goal Box 6028, Goal Post 6029, Axe 6006,
//                     Magic Orb 2050, a Door or Boundary Warp with IsEndOfStage)
//   UNBUILT_GOAL      every goal in the level is an object the game has not built (objectStatus Todo)
//   UNREACHABLE_STATIC  even with an over-generous Mario (jump 5 tiles up, 8 across, any drop, vines / pipes / doors as edges,
//                     whole water levels swimmable) no goal cell can be reached from the start
//   OK_STATIC         a goal is reachable in that generous model. NOT a proof of beatable.
//   LOAD_ERROR        the level did not load
// Also lists the unbuilt objects each level uses (they may block the way).
//   build/mvr_beat_check <out.md> <data folder>... [--root N] [--csv <file>]    --root N: only levels from data folder N (0 = first)
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <queue>
#include <set>
#include <string>
#include <vector>
#include "game/editor/Palette.h"
#include "game/states/LevelViewer.h"

using namespace mvr;
using json = nlohmann::json;

namespace {
constexpr int T = Level::kTileSize;

bool tileGroup(const std::string& g) { return g == "MapObject"; }
bool isGoalType(int t) { return t == 6001 || t == 6002 || t == 6028 || t == 6029 || t == 6006 || t == 2050; }

struct Goal { int tx, ty, type; };
struct Link { int tx, ty; std::string stage; };

struct StageInfo {
    int w = 0, h = 0;
    std::vector<uint8_t> passable, standable;  // w*h
    std::vector<Goal> goals;
    std::vector<Link> links;        // pipes / doors / warps that go to another stage
    std::vector<std::pair<int, int>> exits;  // every pipe / door / warp here (where an entry from another stage can land)
    std::vector<std::pair<int, int>> vines;  // climbable columns (vine objects / vine blocks)
    int startX = -1, startY = -1;
    bool water = false;
};

StageInfo scan(LevelViewer& v, bool mainStage) {
    StageInfo s;
    const Level& lv = v.level();
    s.w = lv.widthTiles;
    s.h = lv.heightTiles;
    s.passable.assign(static_cast<size_t>(s.w) * s.h, 0);
    s.standable.assign(s.passable.size(), 0);
    auto col = [&](int x, int y) { return x < 0 || x >= s.w ? TileCollision::Solid : y < 0 ? TileCollision::None : y >= s.h ? TileCollision::None : v.beatCollision(x, y); };
    for (int y = 0; y < s.h; ++y)
        for (int x = 0; x < s.w; ++x) {
            const bool pass = col(x, y) != TileCollision::Solid;
            s.passable[static_cast<size_t>(y) * s.w + x] = pass;
            const TileCollision below = col(x, y + 1);
            s.standable[static_cast<size_t>(y) * s.w + x] = pass && y + 1 < s.h && (below == TileCollision::Solid || below == TileCollision::SemiSolid);
        }
    const std::string theme = lv.theme;
    s.water = theme.find("nderwater") != std::string::npos || lv.raw.value("Environment", 0) == 2;
    for (const char* group : {"MapObject", "EventObject", "Item", "Enemy", "Vehicle", "Helmet"}) {
        auto it = lv.raw.find(group);
        if (it == lv.raw.end() || !it->is_array()) continue;
        for (const json& o : *it) {
            if (!o.is_object()) continue;
            const int type = o.value("Type", 0);
            const double fx = o.value("X", 0.0), fy = o.value("Y", 0.0);
            const int tx = tileGroup(group) ? static_cast<int>(fx) : static_cast<int>(fx) / T;
            const int ty = tileGroup(group) ? static_cast<int>(fy) : (static_cast<int>(fy) - 1) / T;
            if (type == 1003 && mainStage && s.startX < 0) { s.startX = tx; s.startY = ty; }
            const bool endFlag = o.value("IsEndOfStage", false);
            if (isGoalType(type) || ((type == 6023 || type == 6056) && endFlag)) s.goals.push_back({tx, ty, type});
            const std::string stage = o.value("StageName", std::string());
            if (type == 1001 || type == 1009 || type == 1010) {  // a pipe covers its whole length (the mouth is at an end, not at X / Y)
                const int len = std::max(1, o.value("Length", 2)), dir = o.value("Direction", 0);
                const bool horiz = type == 1009 || dir == 2 || dir == 5;
                for (int k = 0; k < len; ++k)
                    for (int j = 0; j < 2; ++j) {
                        const int cx = horiz ? tx + k : tx + j, cy = horiz ? ty + j : ty + k;
                        s.exits.push_back({cx, cy});
                        if (!stage.empty()) s.links.push_back({cx, cy, stage});
                    }
            } else if (type == 6023 || type == 6056 || type == 1006) {
                s.exits.push_back({tx, ty});
                if (!stage.empty()) s.links.push_back({tx, ty, stage});
            }
            // Platform objects only become collision in play, so add their tops by hand: Semi Solid / Island / Mushroom Island /
            // River Bridge / Solid are Width wide, lifts (6003 / 6010) anywhere along their path (generous).
            if (tileGroup(group) && (type == 1021 || type == 1013 || type == 1019 || type == 1016 || type == 1027)) {
                const int w = std::max(1, o.value("Width", 3));
                for (int x = tx; x < tx + w; ++x)
                    if (x >= 0 && x < s.w && ty - 1 >= 0 && ty - 1 < s.h) s.standable[static_cast<size_t>(ty - 1) * s.w + x] = 1;
            }
            if (!tileGroup(group) && (type == 6003 || type == 6010)) {
                const int len = std::max(1, o.value("Length", 3)), md = o.value("MoveDistance", 0) / T + 1;
                for (int dy = -md; dy <= md; ++dy)
                    for (int dx = -len / 2 - md; dx <= len / 2 + md; ++dx) {
                        const int x = tx + dx, y = ty + dy;
                        if (x >= 0 && x < s.w && y >= 0 && y < s.h) { s.standable[static_cast<size_t>(y) * s.w + x] = 1; s.passable[static_cast<size_t>(y) * s.w + x] = 1; }
                    }
            }
            if (type == 6019 || type == 6020) s.vines.push_back({tx, ty});
        }
    }
    return s;
}

// Flood fill from `entries` over the generous move model; returns the visited standable cells.
std::vector<uint8_t> reach(const StageInfo& s, const std::vector<std::pair<int, int>>& entries) {
    std::vector<uint8_t> seen(s.passable.size(), 0);
    std::queue<std::pair<int, int>> q;
    auto at = [&](int x, int y) -> size_t { return static_cast<size_t>(y) * s.w + x; };
    auto push = [&](int x, int y) {
        if (x < 0 || y < 0 || x >= s.w || y >= s.h || seen[at(x, y)]) return;
        if (!(s.water ? s.passable[at(x, y)] : s.standable[at(x, y)])) return;
        seen[at(x, y)] = 1;
        q.push({x, y});
    };
    for (auto [x, y] : entries) {
        int yy = y;
        while (yy < s.h && !(s.water ? s.passable[at(std::clamp(x, 0, s.w - 1), yy)] : s.standable[at(std::clamp(x, 0, s.w - 1), yy)])) ++yy;  // falls to the ground
        push(x, yy);
    }
    while (!q.empty()) {
        const auto [x, y] = q.front();
        q.pop();
        if (s.water) {
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) push(x + dx, y + dy);
            continue;
        }
        for (int dx = -8; dx <= 8; ++dx)
            for (int y2 = std::max(0, y - 5); y2 < s.h; ++y2) push(x + dx, y2);  // jump <= 5 up, any drop, <= 8 across (generous)
        for (const auto& [vx, vy] : s.vines)  // standing near a vine: the whole column (up to 16 tiles) is climbable
            if (std::abs(vx - x) <= 1 && vy >= y - 16 && vy <= y + 2)
                for (int y2 = std::max(0, vy - 16); y2 <= vy + 1 && y2 < s.h; ++y2)
                    for (int dx = -2; dx <= 2; ++dx) push(vx + dx, y2);
    }
    return seen;
}

bool near(const std::vector<uint8_t>& seen, const StageInfo& s, int tx, int ty, int rx, int up, int down) {
    for (int y = ty - up; y <= ty + down; ++y)
        for (int x = tx - rx; x <= tx + rx; ++x)
            if (x >= 0 && y >= 0 && x < s.w && y < s.h && seen[static_cast<size_t>(y) * s.w + x]) return true;
    return false;
}

struct Row { std::string folder, level, status, detail; };
}  // namespace

int main(int argc, char** argv) {
    std::vector<std::string> pos, dirs;
    int onlyRoot = -1;
    std::string csv, debug;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--root" && i + 1 < argc) onlyRoot = std::atoi(argv[++i]);
        else if (a == "--csv" && i + 1 < argc) csv = argv[++i];
        else if (a == "--debug" && i + 1 < argc) debug = argv[++i];
        else pos.push_back(a);
    }
    if (pos.size() < 2) { std::printf("usage: mvr_beat_check <out.md> <data folder>... [--root N] [--csv file]\n"); return 2; }
    const std::string outMd = pos[0];
    dirs.assign(pos.begin() + 1, pos.end());
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("beat check", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    LevelViewer v(r, dirs);
    v.setPlaying(false);
    std::vector<Row> rows;
    std::map<std::string, std::map<std::string, int>> totals;  // folder -> status -> count
    for (size_t i = 0; i < v.levelCount(); ++i) {
        if (onlyRoot >= 0 && static_cast<int>(v.levelRoot(i)) != onlyRoot) continue;
        std::string folder = std::filesystem::path(dirs[std::min(v.levelRoot(i), dirs.size() - 1)]).filename().string();
        Row row{folder, v.levelLabel(i), "", ""};
        try {
            v.openLevel(i);
            if (v.status().find("ERROR: ") != std::string::npos) { row.status = "LOAD_ERROR"; row.detail = v.status().substr(v.status().find("ERROR: ") + 7); }
            else {
                std::vector<StageInfo> stages(LevelViewer::kStageCount);
                std::vector<bool> exists(LevelViewer::kStageCount, false);
                std::map<int, int> unbuilt;
                for (int st = 0; st < LevelViewer::kStageCount; ++st) {
                    if (st > 0 && !v.stageExists(st)) continue;
                    if (st > 0) v.switchStage(st);
                    stages[static_cast<size_t>(st)] = scan(v, st == 0);
                    exists[static_cast<size_t>(st)] = true;
                    for (const char* group : {"MapObject", "EventObject", "Item", "Enemy", "Vehicle", "Helmet"})
                        if (auto it = v.level().raw.find(group); it != v.level().raw.end() && it->is_array())
                            for (const json& o : *it)
                                if (o.is_object() && o.value("Type", 0) && objectStatus(o.value("Type", 0)) == ObjectStatus::Todo) ++unbuilt[o.value("Type", 0)];
                    if (st > 0) v.switchStage(0);
                }
                int goals = 0;
                bool anyBuiltGoal = false;
                for (size_t st = 0; st < stages.size(); ++st)
                    for (const Goal& g : stages[st].goals) { ++goals; anyBuiltGoal = anyBuiltGoal || objectStatus(g.type) != ObjectStatus::Todo; }
                std::string unb;
                for (const auto& [t, n] : unbuilt) unb += (unb.empty() ? "" : ", ") + std::to_string(t) + (paletteEntry(t) ? std::string(" ") + paletteEntry(t)->name : std::string()) + " x" + std::to_string(n);
                const StageInfo& m = stages[0];
                size_t exitCount = 0;
                for (const StageInfo& si : stages) exitCount += si.exits.size();
                if (goals == 0 && exitCount > 0) { row.status = "EXIT_ONLY"; row.detail = "no goal object; it ends through a pipe / door / warp (a bonus or sub level, judge it with its parent)"; }
                else if (goals == 0) { row.status = "NO_GOAL"; row.detail = "no goal object and no way out in any stage"; }
                else if (!anyBuiltGoal) { row.status = "UNBUILT_GOAL"; row.detail = "every goal is an unbuilt object"; }
                else {
                    // stage graph: the main stage from the start, other stages through pipes / doors / warps
                    std::vector<bool> reachedStage(stages.size(), false);
                    std::vector<std::vector<uint8_t>> sets(stages.size());
                    std::queue<int> work;
                    std::vector<std::pair<int, int>> mainEntry;
                    if (m.startX >= 0) mainEntry.push_back({m.startX, m.startY});
                    else mainEntry.push_back({2, 2});
                    sets[0] = reach(m, mainEntry);
                    reachedStage[0] = true;
                    work.push(0);
                    bool goalHit = false;
                    if (!debug.empty() && row.level.find(debug) != std::string::npos) {
                        long cnt = 0;
                        for (uint8_t b : sets[0]) cnt += b;
                        std::printf("DEBUG %s: main %dx%d start (%d,%d) reached cells %ld standable ", row.level.c_str(), m.w, m.h, m.startX, m.startY, cnt);
                        long st = 0;
                        for (uint8_t b : m.standable) st += b;
                        std::printf("%ld; goals:", st);
                        for (size_t k = 0; k < stages.size(); ++k) for (const Goal& g : stages[k].goals) std::printf(" [stage %zu type %d at %d,%d]", k, g.type, g.tx, g.ty);
                        std::printf("; links:");
                        for (const Link& l : m.links) std::printf(" (%d,%d)->%s", l.tx, l.ty, l.stage.c_str());
                        std::printf("\n");
                    }
                    int goalType = 0;
                    while (!work.empty()) {
                        const int st = work.front();
                        work.pop();
                        const StageInfo& s = stages[static_cast<size_t>(st)];
                        for (const Goal& g : s.goals)
                            if (objectStatus(g.type) != ObjectStatus::Todo && near(sets[static_cast<size_t>(st)], s, g.tx, g.ty, 2, g.type == 6001 ? 12 : 4, 2)) { goalHit = true; goalType = g.type; }
                        for (const Link& l : s.links) {
                            if (!near(sets[static_cast<size_t>(st)], s, l.tx, l.ty, 2, 3, 3)) continue;
                            int target = -1;
                            for (int k = 0; k < LevelViewer::kStageCount; ++k) if (LevelViewer::stageName(k) == l.stage) target = k;
                            if (target < 0 || !exists[static_cast<size_t>(target)] || reachedStage[static_cast<size_t>(target)]) continue;
                            reachedStage[static_cast<size_t>(target)] = true;
                            const StageInfo& t = stages[static_cast<size_t>(target)];
                            std::vector<std::pair<int, int>> entry = t.exits;
                            if (entry.empty()) entry.push_back({2, 2});
                            sets[static_cast<size_t>(target)] = reach(t, entry);
                            work.push(target);
                        }
                    }
                    if (goalHit) { row.status = "OK_STATIC"; row.detail = "a goal (" + std::to_string(goalType) + ") is reachable in the generous model (not a proof)"; }
                    else { row.status = "UNREACHABLE_STATIC"; row.detail = "no goal cell reachable from the start even when generous" + std::string(m.startX < 0 ? " (no start point)" : ""); }
                }
                if (m.startX < 0 && row.status != "NO_GOAL") row.detail += (row.detail.empty() ? "" : "; ") + std::string("NO_START (default spot used)");
                if (!unb.empty()) row.detail += (row.detail.empty() ? "" : "; ") + std::string("unbuilt: ") + unb;
            }
        } catch (const std::exception& ex) {
            row.status = "LOAD_ERROR";
            row.detail = ex.what();
        }
        ++totals[row.folder][row.status];
        rows.push_back(std::move(row));
    }
    std::ofstream md(outMd);
    md << "# Official levels beatable: static pass (slice 1)\n\nTool `tests/beat_check.cpp`. A static check only proves a level is NOT beatable; OK_STATIC is not a proof (the bot with a verified replay, slice 2, is). "
          "The move model is over-generous on purpose (jump 5 up, 8 across, any drop, vines / pipes / doors as links, water levels swimmable), so UNREACHABLE_STATIC is a real finding and OK_STATIC proves nothing.\n\n";
    md << "| folder | levels | OK_STATIC | UNREACHABLE_STATIC | NO_GOAL | UNBUILT_GOAL | LOAD_ERROR |\n|---|---|---|---|---|---|---|\n";
    for (const auto& [f, m] : totals) {
        int n = 0;
        for (const auto& [k, c] : m) n += c;
        auto g = [&](const char* k) { auto it = m.find(k); return it == m.end() ? 0 : it->second; };
        md << "| " << f << " | " << n << " | " << g("OK_STATIC") << " | " << g("UNREACHABLE_STATIC") << " | " << g("NO_GOAL") << " | " << g("UNBUILT_GOAL") << " | " << g("LOAD_ERROR") << " |\n";
    }
    md << "\n## Not OK_STATIC\n\n| folder | level | status | detail |\n|---|---|---|---|\n";
    for (const Row& rw : rows)
        if (rw.status != "OK_STATIC") md << "| " << rw.folder << " | " << rw.level << " | " << rw.status << " | " << rw.detail << " |\n";
    md << "\n## Levels using unbuilt objects (OK_STATIC)\n\n| folder | level | detail |\n|---|---|---|\n";
    for (const Row& rw : rows)
        if (rw.status == "OK_STATIC" && rw.detail.find("unbuilt:") != std::string::npos) md << "| " << rw.folder << " | " << rw.level << " | " << rw.detail << " |\n";
    md.close();
    if (!csv.empty()) {
        std::ofstream c(csv);
        c << "folder,level,status,detail\n";
        for (const Row& rw : rows) c << '"' << rw.folder << "\",\"" << rw.level << "\"," << rw.status << ",\"" << rw.detail << "\"\n";
    }
    std::printf("%zu levels\n", rows.size());
    for (const auto& [f, m] : totals) {
        std::printf("%s:", f.c_str());
        for (const auto& [k, c] : m) std::printf(" %s=%d", k.c_str(), c);
        std::printf("\n");
    }
    std::fflush(stdout);
    std::_Exit(0);
}
