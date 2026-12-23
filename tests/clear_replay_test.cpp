// Clear check replay: record a scripted run to the goal, then re-play the recording and check it clears on the very same tick.
// Run: build/mvr_clear_tests <game data folder> [more folders]   (each needs Resources/Map)
// 1. Input masks and the replay encoding round-trip.
// 2. Some shipped level is cleared by a simple scripted autoplay (run right, jump now and then); its recording re-plays to the goal
//    on exactly the last tick (determinism), and the same recording on a second viewer does too.
// 3. A damaged recording (cut short, or inputs changed) does not verify.
// 5. / 6. The replay is the same whatever was played before it, and with a message box in the run (nothing is drawn then).
#include <memory>
#include <SDL.h>
#include <SDL_image.h>
#include <cstdio>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>
#include "game/levels/ClearReplay.h"
#include "game/states/LevelViewer.h"

using namespace mvr;

static int failures = 0;
static void check(bool ok, const std::string& what) {
    if (!ok) {
        ++failures;
        std::printf("FAIL %s\n", what.c_str());
    }
}

static bool scriptRun = true;  // false: the script never presses Run (an Always run player, N-28)
static PlayerInput script(int t) {
    PlayerInput in;
    in.right = true;
    in.run = scriptRun;
    in.jump = (t % 50) < 25;  // press and release jump twice a second
    return in;
}

// Plays `script` on level `idx` from the clear-check start; returns the recording when it reaches the goal within `maxTicks`.
static bool tryClear(LevelViewer& v, size_t idx, int maxTicks, std::vector<uint8_t>& rec, int* boxTicks = nullptr) {
    rec.clear();
    v.setInputRecorder(&rec);
    v.newGame();
    v.setStopAtGoal(true);
    v.openLevel(idx);
    v.setPlaying(true);
    v.releaseInput();
    bool cleared = false;
    for (int t = 0; t < maxTicks; ++t) {
        v.setTestInput(script(t));
        v.tick();
        if (boxTicks) { *boxTicks += v.lastTickWasDialogue(); v.render(1.0); }
        const LevelViewer::Event ev = v.takeEvent();
        if (ev == LevelViewer::Event::Cleared) { cleared = true; break; }
        if (ev != LevelViewer::Event::None) break;
    }
    v.setInputRecorder(nullptr);
    return cleared;
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::printf("usage: mvr_clear_tests <game data folder> [more folders]\n");
        return 2;
    }
    // 1. masks and encoding
    for (int m = 0; m < 64; ++m) check(inputMask(inputFromMask(static_cast<uint8_t>(m))) == m, "mask round trip " + std::to_string(m));
    {
        const std::vector<uint8_t> r = {0, 2, 18, 50, 50, 0};
        check(decodeReplay(encodeReplay(r)) == r, "replay encode/decode");
        check(encodeReplay({}).empty() && decodeReplay("@@@").empty(), "empty and damaged replay text");
    }

    std::vector<std::string> dirs(argv + 1, argv + argc);
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("clear test", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    // The viewer owns textures made on this renderer: destroy it BEFORE the renderer (the other order freed them twice and crashed at exit).
    auto viewer = std::make_unique<LevelViewer>(r, dirs);
    LevelViewer& v = *viewer;

    std::vector<uint8_t> rec;
    size_t found = SIZE_MAX;
    const size_t n = v.levelCount();
    for (size_t i = 0; i < n && i < 120 && found == SIZE_MAX; ++i)
        if (tryClear(v, i, 3000, rec) && rec.size() > 30) found = i;
    if (found == SIZE_MAX) {
        std::printf("FAIL no level was cleared by the scripted autoplay in the first %zu levels\n", std::min<size_t>(n, 120));
        return 1;
    }
    std::printf("level %zu (%s) cleared in %zu ticks\n", found, v.levelPath(found).c_str(), rec.size());

    // 2. determinism
    std::string why;
    check(verifyReplay(v, found, rec, why), "the recording re-plays to the goal on the same tick: " + why);
    check(verifyReplay(v, found, rec, why), "and again on the same viewer: " + why);
    {
        LevelViewer v2(r, dirs);
        check(verifyReplay(v2, found, rec, why), "and on a second viewer: " + why);
    }

    // 3. a damaged recording does not verify
    {
        std::vector<uint8_t> cut(rec.begin(), rec.end() - 1);
        check(!verifyReplay(v, found, cut, why), "a recording cut by one tick does not verify");
        std::vector<uint8_t> longer = rec;
        longer.push_back(2);
        check(!verifyReplay(v, found, longer, why), "a recording with an extra tick does not verify (cleared early)");
        std::vector<uint8_t> idle(rec.size(), 0);
        check(!verifyReplay(v, found, idle, why), "doing nothing does not clear the level");
        check(!verifyReplay(v, found, {}, why), "an empty recording does not verify");
    }

    // 4. N-28 Always run: the recording holds the raw buttons (no Run here); the proof's always_run makes the replay run too.
    {
        scriptRun = false;
        v.setAlwaysRun(true);
        std::vector<uint8_t> arRec;
        const bool cleared = tryClear(v, found, 3000, arRec);
        v.setAlwaysRun(false);
        scriptRun = true;
        check(cleared, "with Always run and no Run button the same level is cleared");
        if (cleared) {
            size_t withRun = 0;
            for (uint8_t m : arRec) withRun += (m & 16) != 0;
            check(withRun == 0, "the Always run recording has no Run bit (raw buttons)");
            check(verifyReplay(v, found, arRec, why, true), "it re-plays with always_run on: " + why);
            check(!v.alwaysRun(), "verifyReplay puts the viewer's own Always run setting back");
            const bool plain = verifyReplay(v, found, arRec, why, false);
            std::printf("      Always run replay without the flag: %s\n", plain ? "still clears on the same tick" : why.c_str());
        }
    }

    // 5. what an earlier play left behind changes nothing: he died / stopped facing left, on a P-run, any time later
    for (const int before : {1, 37, 260}) {
        v.newGame();
        v.openLevel(found);
        v.setPlaying(true);
        for (int t = 0; t < before; ++t) {
            PlayerInput in;
            in.left = in.run = true;
            in.jump = t % 9 > 4;
            v.setTestInput(in);
            v.tick();
            v.takeEvent();
        }
        check(verifyReplay(v, found, rec, why), "it re-plays after " + std::to_string(before) + " ticks of running left: " + why);
    }

    // 6. a clear with a message box in it: recorded with the box on screen, read and closed; the replay draws nothing.
    {
        // Next to the start: the level is short, and the script would jump over a speaker further on.
        v.newGame();
        v.openLevel(found);
        v.setPlaying(true);
        v.setTestInput({});
        v.tick();
        const float x = v.playerX() + 24.0f, y = v.playerY() - 8.0f;
        v.openLevel(found);
        nlohmann::json& d = v.levelData();
        d["EventObject"].push_back({{"Type", 6032}, {"X", x}, {"Y", y}, {"Message", "Hello! Jump over the gaps ahead."}, {"Trigger", 0}});
        const std::string file = (std::filesystem::temp_directory_path() / "mvr_clear_test_box.sfmb_map").string();
        v.saveLevelAs(file, false);
        const size_t boxed = v.addLevelFile(file);
        v.setClassicDialogue(true);  // the pixel box is laid out by render() itself (the kit box needs the app's UI pass)
        std::vector<uint8_t> boxRec;
        int boxTicks = 0;
        const bool cleared = tryClear(v, boxed, 6000, boxRec, &boxTicks);
        check(boxTicks > 5, "the message box opened and stayed until it was read (" + std::to_string(boxTicks) + " ticks)");
        check(cleared, "the level with the box is cleared");
        if (cleared) {
            check(verifyReplay(v, boxed, boxRec, why), "the clear with a message box re-plays: " + why);
            check(verifyReplay(v, boxed, boxRec, why), "and again: " + why);
        }
        v.setClassicDialogue(false);
        std::error_code ec;
        std::filesystem::remove(file, ec);
    }

    viewer.reset();
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    std::printf(failures ? "clear replay tests: %d FAILED\n" : "clear replay tests passed\n", failures);
    return failures ? 1 : 0;
}
