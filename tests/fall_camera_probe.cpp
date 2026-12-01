// Falling-camera probe (ours): the camera's vertical motion during a long fall in real play, before (the old Revival follow) vs
// after (the steady dive follow, game/states/StageCamera.h).
// Run: build/mvr_fall_camera_probe <game data folder> [more folders] [--csv <file>]
// Two cases on the tall levels: Mario dropped from the top, and Anthony's case, Mario standing on a ledge mid-view who walks off
// into a long drop. It reports the camera Y step per tick over the fall: a steady fall has steps that change slowly; the old
// camera sat still, lurched ~11 px, crawled at ~2.5 and lurched again. "jerk" = the largest change of step from one tick to the
// next. Exit 0 = the new camera is never less steady than the old one.
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include "engine/platform/Screen.h"
#include "game/states/LevelViewer.h"

using namespace mvr;

struct Run { std::vector<double> camY; int fallTicks = 0; };

static void shoot(LevelViewer& v, SDL_Renderer* r, SDL_Texture* tex) {
    SDL_SetRenderTarget(r, tex);
    v.render(1.0);
    SDL_SetRenderTarget(r, nullptr);
}

static Run drop(LevelViewer& v, size_t li, float x, bool legacy, SDL_Renderer* r, SDL_Texture* tex) {
    Run run;
    v.setStopAtGoal(true);
    v.openLevel(li);
    v.setLegacyFallCamera(legacy);
    v.startPlaytest(x, 40);
    int cur = 0;
    for (int t = 0; t < 400; ++t) {
        v.tick();
        shoot(v, r, tex);
        run.camY.push_back(v.cameraY());
        cur = v.playerVy() > 1.0f ? cur + 1 : 0;
        run.fallTicks = std::max(run.fallTicks, cur);
    }
    return run;
}

// A solid tile with open air to its right and 22+ tiles of open column below that: a ledge to walk off.
static bool findLedge(const Level& L, int& tx, int& ty) {
    for (int y = 6; y < L.heightTiles - 26; ++y)
        for (int x = 4; x < L.widthTiles - 4; ++x) {
            if (!L.tileAt(x, y) || L.tileAt(x, y - 1) || L.tileAt(x, y - 2) || L.tileAt(x + 1, y)) continue;
            bool open = true;
            for (int k = 0; k < 22 && open; ++k) open = !L.tileAt(x + 1, y + k) && !L.tileAt(x + 2, y + k);
            if (open) { tx = x; ty = y; return true; }
        }
    return false;
}

static Run ledgeDrop(LevelViewer& v, size_t li, int tx, int ty, bool legacy, SDL_Renderer* r, SDL_Texture* tex) {
    Run run;
    v.setStopAtGoal(true);
    v.openLevel(li);
    v.setLegacyFallCamera(legacy);
    v.startPlaytest(tx * 16 + 8.0f, ty * 16.0f);
    int cur = 0;
    for (int t = 0; t < 260; ++t) {
        PlayerInput in;
        in.right = t >= 30 && t < 38;  // settle 30 ticks (the camera snaps to him), then step off the ledge
        v.setTestInput(in);
        v.tick();
        shoot(v, r, tex);
        run.camY.push_back(v.cameraY());
        cur = v.playerVy() > 1.0f ? cur + 1 : 0;
        run.fallTicks = std::max(run.fallTicks, cur);
    }
    return run;
}

// Over the ticks where the camera is moving down fast: the biggest step and the biggest change of step between ticks.
static void camStats(const std::vector<double>& y, double& maxStep, double& jerk, double& rms) {
    maxStep = jerk = rms = 0;
    int n = 0;
    double prevStep = 0;
    for (size_t i = 1; i < y.size(); ++i) {
        const double step = y[i] - y[i - 1];
        if (step < 1.5) { prevStep = 0; continue; }
        maxStep = std::max(maxStep, step);
        if (prevStep > 0) { jerk = std::max(jerk, std::fabs(step - prevStep)); rms += (step - prevStep) * (step - prevStep); ++n; }
        prevStep = step;
    }
    rms = n ? std::sqrt(rms / n) : 0;
}

static void writeCsv(const std::string& path, const Run& a, const Run& b) {
    if (FILE* f = std::fopen(path.c_str(), "w")) {
        std::fprintf(f, "tick,before_camY,after_camY\n");
        for (size_t i = 0; i < a.camY.size() && i < b.camY.size(); ++i) std::fprintf(f, "%zu,%.3f,%.3f\n", i, a.camY[i], b.camY[i]);
        std::fclose(f);
    }
}

int main(int argc, char** argv) {
    std::vector<std::string> dirs;
    std::string csv;
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--csv" && i + 1 < argc) csv = argv[++i];
        else dirs.push_back(argv[i]);
    }
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("probe", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    screenLayout() = ScreenLayout();
    screenLayout().pixelPerfect = true;
    SDL_Texture* tex = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 416, 240);
    LevelViewer v(r, dirs);
    std::vector<std::pair<int, size_t>> tall;  // the levels tall enough to fall in, tallest first
    for (size_t li = 0; li < v.levelCount(); ++li) {
        v.openLevel(li);
        if (v.level().heightTiles >= 40) tall.push_back({v.level().heightTiles, li});
    }
    std::sort(tall.rbegin(), tall.rend());
    if (tall.size() > 12) tall.resize(12);
    std::printf("%zu tall levels tried\n", tall.size());
    int bad = 0, falls = 0, ledges = 0;

    std::printf("Dropped from the top:\n%-6s %-9s %6s | %-34s | %-34s\n", "level", "x", "fall", "BEFORE max step / jerk / rms", "AFTER max step / jerk / rms");
    for (auto [h, li] : tall) {
        (void)h;
        for (float x : {96.f, 224.f, 352.f, 480.f, 608.f}) {
            Run a = drop(v, li, x, true, r, tex);
            if (a.fallTicks < 40) continue;  // not a long fall
            Run b = drop(v, li, x, false, r, tex);
            double am, aj, ar, bm, bj, br;
            camStats(a.camY, am, aj, ar);
            camStats(b.camY, bm, bj, br);
            std::printf("%-6zu %-9.0f %6d | %6.2f / %6.2f / %6.2f        | %6.2f / %6.2f / %6.2f\n", li, x, a.fallTicks, am, aj, ar, bm, bj, br);
            if (bj > aj + 0.01) ++bad;
            if (!csv.empty() && falls == 0) writeCsv(csv, a, b);
            ++falls;
        }
    }

    std::printf("\nWalking off a ledge mid-view:\n%-6s %-9s %6s | %-34s | %-34s\n", "level", "ledge", "fall", "BEFORE max step / jerk / rms", "AFTER max step / jerk / rms");
    for (auto [h, li] : tall) {
        (void)h;
        v.openLevel(li);
        int tx = 0, ty = 0;
        if (!findLedge(v.level(), tx, ty)) continue;
        Run a = ledgeDrop(v, li, tx, ty, true, r, tex);
        if (a.fallTicks < 30) continue;
        Run b = ledgeDrop(v, li, tx, ty, false, r, tex);
        double am, aj, ar, bm, bj, br;
        camStats(a.camY, am, aj, ar);
        camStats(b.camY, bm, bj, br);
        std::printf("%-6zu %3d,%-5d %6d | %6.2f / %6.2f / %6.2f        | %6.2f / %6.2f / %6.2f\n", li, tx, ty, a.fallTicks, am, aj, ar, bm, bj, br);
        if (bj > aj + 0.01) ++bad;
        if (!csv.empty() && ledges == 0) writeCsv(csv + ".ledge.csv", a, b);
        ++ledges;
    }
    if (falls == 0 && ledges == 0) { std::printf("no long falls found\n"); return 2; }
    std::printf(bad ? "FAIL: the new camera is less steady somewhere\n" : "ok: never less steady than before\n");
    return bad ? 1 : 0;
}
