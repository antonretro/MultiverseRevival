// Mario's animation timing against the original (2019 FUN_0063b240 / FUN_00470270 / ControllableObject::vfunction52;
// rules in game/player/PlayerAnim.h). Walks and runs Mario in every style and measures the frames shown per second:
//   walk step rule : style MarioUsesSameSpeedForRunAnimation false -> 60 / (period(|vx|) * delay)
//   same-speed rule: true (NSMB, NSMBR, NSMBU, NSMBWii)             -> 60 / delay
// delay = the sheet animation's Delay, else 1 (steps) / 2 (same-speed) for Walk, Run and RunMax.
// Run: build/mvr_mario_anim_tests <game data folder> [more, newest first]    (prints a table; exit code 0 = all passed)
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include "engine/assets/StyleCatalog.h"
#include "game/player/PlayerAnim.h"
#include "game/objects/Enemy.h"
#include "game/states/LevelViewer.h"

using namespace mvr;

static int failures = 0;
#define CHECK(cond, msg)                                                                         \
    do {                                                                                         \
        if (!(cond)) { std::printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } \
        else std::printf("ok:   %s\n", msg);                                                     \
    } while (0)

static void key(LevelViewer& v, SDL_Keycode k, bool down) {
    SDL_Event e{};
    e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
    e.key.keysym.sym = k;
    e.key.keysym.scancode = SDL_GetScancodeFromKey(k);
    v.handleEvent(e);
}

struct Measure { std::string anim; double fps = 0, vx = 0; int delay = 0, frames = 0; };

// Hold right (and run) until speed settles, then count the frame changes over 120 ticks.
static Measure measure(LevelViewer& v, bool run) {
    key(v, SDLK_RIGHT, true);
    if (run) key(v, SDLK_x, true);
    for (int i = 0; i < 90; ++i) v.tick();
    Measure m;
    auto last = v.marioPose();
    int changes = 0;
    const int N = 120;
    for (int i = 0; i < N; ++i) {
        v.tick();
        const auto p = v.marioPose();
        if (p.slot != last.slot || p.frame != last.frame) ++changes;
        last = p;
    }
    m.anim = last.anim;
    m.delay = last.delay;
    m.frames = last.frames;
    m.fps = changes * 60.0 / N;
    m.vx = std::fabs(v.playerVx());
    key(v, SDLK_RIGHT, false);
    if (run) key(v, SDLK_x, false);
    for (int i = 0; i < 90; ++i) v.tick();
    return m;
}

int main(int argc, char** argv) {
    std::vector<std::string> dirs(argv + 1, argv + argc);

    // The rule itself.
    CHECK(playeranim::walkPeriod(0.5f) == 9 && playeranim::walkPeriod(0.7f) == 8 && playeranim::walkPeriod(1.0f) == 7 &&
              playeranim::walkPeriod(1.2f) == 6 && playeranim::walkPeriod(1.5f) == 5 && playeranim::walkPeriod(1.8f) == 4 &&
              playeranim::walkPeriod(2.2f) == 3 && playeranim::walkPeriod(3.1f) == 2,
          "walk step period by speed: 9 8 7 6 5 4 3 2 ticks (vfunction52 thresholds 0.6 0.8 1.1 1.3 1.6 2.0 2.5)");
    CHECK(playeranim::frameSlot(0, 3, 1, false) == 0 && playeranim::frameSlot(4, 3, 1, false) == 1 &&
              playeranim::frameSlot(5, 3, 2, false) == 2 && playeranim::frameSlot(6, 3, 2, false) == 0,
          "loop: frame = (counter % (frames * delay)) / delay");
    CHECK(playeranim::frameSlot(100, 4, 2, true) == 3 && playeranim::frameSlot(3, 4, 2, true) == 1,
          "play-once: holds on the last frame");
    CHECK(std::string(playeranim::groundAnim(1.5f, false, 3.11f)) == "Walk" && std::string(playeranim::groundAnim(2.0f, false, 3.11f)) == "Run" &&
              std::string(playeranim::groundAnim(3.125f, true, 3.11f)) == "RunMax" && std::string(playeranim::groundAnim(3.125f, true, 3.5f)) == "Run",
          "ground animation: Walk below 2.0, Run above, RunMax from MarioMinimumSpeedForRun while running");
    CHECK(playeranim::timing("Walk", 0, false).delay == 1 && playeranim::timing("Walk", 0, true).delay == 2 &&
              playeranim::timing("Run", 3, true).delay == 3 && playeranim::timing("Idle", 0, false).delay == 5,
          "default delays: Walk 1 (2 when the style uses one speed), Idle 5, the sheet's Delay wins");

    if (dirs.empty()) { std::printf("(no game data folder given: rule checks only)\n"); return failures ? 1 : 0; }
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("mario anim", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    {
        StyleCatalog cat;
        cat.setDataDirs(dirs);
        LevelViewer v(r, dirs);
        v.setStopAtGoal(true);
        std::printf("\n%-12s %-7s %7s %6s %5s | %-7s %7s %6s %5s   (frames per second; [old] = the earlier placeholder)\n", "style", "walk", "fps", "[old]", "delay", "run", "fps", "[old]", "delay");
        int styles = 0;
        for (const std::string& style : cat.styles()) {
            v.newLevel("anim");
            v.levelData()["GameTheme"] = style;
            v.applySettings();
            v.startPlaytest(40, 208);
            for (int i = 0; i < 5; ++i) v.tick();
            PlayerInput up;
            up.up = true;
            v.setTestInput(up);
            for (int i = 0; i < 12; ++i) v.tick();
            const auto pose = v.marioPose();
            std::printf("GH-54 %s: %s frame %d\n", style.c_str(), pose.anim.c_str(), pose.frame);
            CHECK(pose.frame >= 0 && (pose.anim == "LookUp" || pose.anim == "Idle"),
                  "GH-54: stationary Up shows an available frame");
            v.setTestInput({});
            v.tick();
            CHECK(v.marioPose().anim == "Idle", "GH-54: back to idle on release");
            const bool same = v.marioSameSpeedAnim();
            const Measure w = measure(v, false);
            const Measure ru = measure(v, true);
            // Some styles specify the distance of one loop in pixels (SM64 has a
            // 15 px stride). Count changes over the same 120 stable-speed ticks.
            const float stride = cat.settings(style).rawValue("MvrWalkStridePx", 0.0f);
            auto expect = [&](const Measure& m) {
                if (!same && stride > 0)
                    return 60.0 * m.vx * m.frames / (stride * m.delay);
                return 60.0 / (m.delay * (same ? 1 : playeranim::walkPeriod(m.vx)));
            };
            auto old = [](const Measure& m) { return 60.0 * std::max(0.15, m.vx * 0.12); };
            std::printf("%-12s %-7s %7.1f %6.1f %5d | %-7s %7.1f %6.1f %5d   vx %.2f / %.2f%s\n", style.c_str(), w.anim.c_str(), w.fps, old(w), w.delay,
                        ru.anim.c_str(), ru.fps, old(ru), ru.delay, w.vx, ru.vx, same ? "  same-speed" : "");
            ++styles;
            if (w.frames > 1) {
                char buf[160];
                std::snprintf(buf, sizeof buf, "%s: walk shows %.1f fps, the rule gives %.1f", style.c_str(), w.fps, expect(w));
                CHECK(std::fabs(w.fps - expect(w)) < 0.6, buf);
            }
            if (ru.frames > 1) {
                char buf[160];
                std::snprintf(buf, sizeof buf, "%s: %s shows %.1f fps, the rule gives %.1f", style.c_str(), ru.anim.c_str(), ru.fps, expect(ru));
                CHECK(std::fabs(ru.fps - expect(ru)) < 0.6, buf);
            }
            // Enemy facing in this style: the sheets face right and are mirrored while the enemy heads left.
            {
                v.newLevel("facing");
                v.levelData()["GameTheme"] = style;
                v.levelData()["Enemy"] = nlohmann::json::array();
                int x = 20;
                for (int type : {3001, 3002, 3004, 3017, 3018, 3019, 3043})
                    v.levelData()["Enemy"].push_back({{"Type", type}, {"X", (x += 3) * 16 + 8}, {"Y", 208}});
                v.applySettings();
                v.startPlaytest(60, 208);
                for (int i = 0; i < 90; ++i) v.tick();
                int walkers = 0, wrong = 0;
                for (const Enemy& e : v.enemies())
                    if (e.state() == Enemy::State::Walk && e.vx() != 0 && e.kind() != Enemy::Kind::Piranha) {
                        ++walkers;
                        if (e.flipX() != (e.vx() < 0)) ++wrong;
                    }
                char buf[160];
                std::snprintf(buf, sizeof buf, "%s: %d walking enemies, each mirrored exactly when heading left", style.c_str(), walkers);
                CHECK(wrong == 0, buf);
            }
            if (style == "SMB") {
                CHECK(w.anim == "Walk" && std::fabs(w.fps - 12.0) < 0.6, "SMB walk (1.5 px/tick): step every 5 ticks, delay 1 -> 12 fps");
                CHECK(ru.anim == "Run" && std::fabs(ru.fps - 30.0) < 0.6, "SMB run (3.125 < MarioMinimumSpeedForRun 3.5): Run, step every 2 ticks -> 30 fps");
            }
            if (style == "NSMB") {
                CHECK(same && w.anim == "Walk" && w.delay == 1 && std::fabs(w.fps - 60.0) < 0.6, "NSMB walk: one speed, sheet Delay 1 -> 60 fps");
                CHECK(ru.anim == "RunMax" && ru.delay == 2 && std::fabs(ru.fps - 30.0) < 0.6, "NSMB RunMax: no Delay on the sheet, default 2 -> 30 fps");
            }
            if (style == "NSMBWii") CHECK(same && w.delay == 2 && std::fabs(w.fps - 30.0) < 0.6, "NSMBWii walk: sheet Delay 2 -> 30 fps");
        }
        CHECK(styles >= 10, "styles measured");
    }
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    std::printf("\n%s (%d failures)\n", failures ? "FAILED" : "all passed", failures);
    return failures ? 1 : 0;
}
