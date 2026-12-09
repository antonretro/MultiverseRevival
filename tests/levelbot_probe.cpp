// Level bot probe (ours, b6): runs the editor's level bot (game/editor/LevelBot.cpp) on one level headless and fast, the way
// "Can this be beaten?" does (play-test from Design.PlayBot / the start point, stop at the goal), and prints a trace: where it
// is every N ticks, every stage change, and on a death the threats it could see. For tuning the bot on real levels.
//   build/mvr_levelbot_probe <level file> <data folder>... [--tries N] [--every N] [--map <out.txt>] [--collect 0|1] [--ticks N]
// --map writes each stage's collision as text (# solid, = semi-solid, ^ hurts, ~ water, . air) with the bot's targets on it.
#include <SDL.h>
#include <SDL_image.h>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>
#include "game/editor/LevelBot.h"
#include "game/states/LevelViewer.h"

using namespace mvr;

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc < 3) { std::printf("usage: mvr_levelbot_probe <level> <data folder>... [--tries N] [--every N] [--map out.txt] [--collect 0|1]\n"); return 2; }
    const std::string level = argv[1];
    std::vector<std::string> dirs;
    int tries = 3, every = 60, maxTicks = 18000, collect = 0, attempt0 = 0;
    std::string mapOut;
    bool keepGoing = false;
    for (int i = 2; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--tries" && i + 1 < argc) tries = std::atoi(argv[++i]);
        else if (a == "--every" && i + 1 < argc) every = std::atoi(argv[++i]);
        else if (a == "--ticks" && i + 1 < argc) maxTicks = std::atoi(argv[++i]);
        else if (a == "--map" && i + 1 < argc) mapOut = argv[++i];
        else if (a == "--collect" && i + 1 < argc) collect = std::atoi(argv[++i]);
        else if (a == "--keep-going") keepGoing = true;  // no "stuck" stop: the whole --ticks (timings)
        else if (a == "--first" && i + 1 < argc) attempt0 = std::atoi(argv[++i]);
        else dirs.push_back(a);
    }
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("levelbot probe", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    LevelViewer viewer(r, dirs);
    viewer.openLevel(viewer.addLevelFile(level));
    if (!mapOut.empty()) {
        std::ofstream out(mapOut);
        for (int s = 0; s < LevelViewer::kStageCount; ++s) {
            if (!viewer.stageExists(s)) continue;
            viewer.switchStage(s);
            viewer.startPlaytest();  // the play state (crates, lifts) built
            const Level& lv = viewer.level();
            out << "== stage " << s << " " << lv.widthTiles << "x" << lv.heightTiles << "\n";
            std::vector<std::string> rows(static_cast<size_t>(lv.heightTiles), std::string(static_cast<size_t>(lv.widthTiles), '.'));
            for (int y = 0; y < lv.heightTiles; ++y)
                for (int x = 0; x < lv.widthTiles; ++x) {
                    const TileCollision c = viewer.beatCollision(x, y);
                    char ch = c == TileCollision::Solid ? '#' : c == TileCollision::SemiSolid ? '=' : c == TileCollision::None ? '.' : '?';
                    if (LevelBot::tileHurts(viewer, x, y)) ch = '^';
                    rows[static_cast<size_t>(y)][static_cast<size_t>(x)] = ch;
                }
            {  // where the bot can stand: o = it knows a way to the goal / exit from there, s = only the run-right fallback
                LevelBot mb;
                BotSettings ms;
                mb.begin(ms, 0);
                mb.think(viewer, 1);
                const auto& st = mb.standMap();
                const auto& cs = mb.costMap();
                for (size_t i = 0; i < st.size() && i < static_cast<size_t>(lv.widthTiles * lv.heightTiles); ++i)
                    if (st[i]) rows[i / lv.widthTiles][i % lv.widthTiles] = st[i] == 2 ? '|' : cs[i] < 100000.0f ? 'o' : 's';
            }
            for (const LevelBot::Mark& m : LevelBot::marks(viewer)) {
                const int x = static_cast<int>(m.x) / 16, y = static_cast<int>(m.y) / 16;
                if (x >= 0 && y >= 0 && x < lv.widthTiles && y < lv.heightTiles) rows[static_cast<size_t>(y)][static_cast<size_t>(x)] = m.ch;
            }
            for (int x0 = 0; x0 < lv.widthTiles; x0 += 200) {
                out << "-- columns " << x0 << ".." << std::min(lv.widthTiles, x0 + 200) - 1 << "\n";
                std::string ruler;
                for (int x = x0; x < std::min(lv.widthTiles, x0 + 200); ++x) ruler += (x % 10 == 0) ? static_cast<char>('0' + (x / 10) % 10) : ' ';
                out << "    " << ruler << "\n";
                for (int y = 0; y < lv.heightTiles; ++y) {
                    char num[8];
                    std::snprintf(num, sizeof num, "%3d ", y);
                    out << num << rows[static_cast<size_t>(y)].substr(static_cast<size_t>(x0), 200) << "\n";
                }
            }
            viewer.stopPlaytest();
        }
        viewer.switchStage(0);
        std::printf("map written: %s\n", mapOut.c_str());
    }
    BotSettings set;
    set.collect = collect != 0;
    float px = -1, py = -1;
    if (auto d = viewer.levelData().find("Design"); d != viewer.levelData().end() && d->is_object())
        if (auto p = d->find("PlayBot"); p != d->end() && p->is_object() && p->contains("X")) { px = p->value("X", -1.0f); py = p->value("Y", -1.0f); }
    int cleared = -1;
    for (int at = attempt0; at < attempt0 + tries && cleared < 0; ++at) {
        if (viewer.stage() != 0) viewer.switchStage(0);
        viewer.setCharacter(set.character);
        viewer.setStopAtGoal(true);
        viewer.startPlaytest(px, py);
        viewer.setPowerState(false, 0);
        LevelBot bot;
        bot.begin(set, at);
        const int lives0 = viewer.lives();
        int stage = viewer.stage(), idle = 0;
        float prog = -1e9f;
        std::printf("=== try %d\n", at);
        double thinkMax = 0, thinkSum = 0;
        int thinkMaxAt = -1, over8 = 0, thinkN = 0;
        for (int t = 0; t < maxTicks; ++t) {
            const auto c0 = std::chrono::steady_clock::now();
            const PlayerInput in = bot.think(viewer, t);
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - c0).count();
            if (t > 0) {  // the first tick builds the whole map at once
                thinkSum += ms; ++thinkN;
                if (ms > thinkMax) { thinkMax = ms; thinkMaxAt = t; }
                if (ms > 8.0) ++over8;
            }
            viewer.setTestInput(in);
            const float x0 = viewer.playerX(), y0 = viewer.playerY();
            const std::vector<LevelBot::Threat> before = LevelBot::threats(viewer);  // what was there the tick before (a shot pops when it hits)
            viewer.tick();
            if (viewer.stage() != stage) { std::printf("  t%-6d stage %d -> %d at %.0f,%.0f\n", t, stage, viewer.stage(), viewer.playerX(), viewer.playerY()); stage = viewer.stage(); }
            if (every > 0 && t % every == 0)
                std::printf("  t%-6d s%d x%7.1f y%6.1f g%d big%d in[%s%s%s%s%s%s] %s\n", t, viewer.stage(), viewer.playerX(), viewer.playerY(), viewer.playerOnGround() ? 1 : 0,
                            viewer.playerBig() ? 1 : 0, in.left ? "L" : "", in.right ? "R" : "", in.jump ? "J" : "", in.down ? "D" : "", in.up ? "U" : "", in.run ? "r" : "",
                            bot.debugLine().c_str());
            const float p = static_cast<float>(viewer.stage()) * 100000.0f + viewer.playerX();
            if (p > prog + 1) { prog = p; idle = 0; } else ++idle;
            if (viewer.lives() < lives0) {
                std::printf("  t%-6d DIED at %.0f,%.0f (s%d): %s\n", t, x0, y0, viewer.stage(), LevelBot::deathCause(viewer, x0, y0).c_str());
                std::printf("    %s\n", bot.debugLine().c_str());
                for (const LevelBot::Threat& th : before)
                    if (std::abs(th.x - x0) < 40 && std::abs(th.y - y0) < 60)
                        std::printf("    touching before: %-14s x%.0f y%.0f hw%.0f h%.0f vx%.2f\n", th.name, th.x, th.y, th.hw, th.h, th.vx);
                for (const LevelBot::Threat& th : LevelBot::threats(viewer))
                    if (std::abs(th.x - x0) < 200)
                        std::printf("    threat %-14s x%.0f y%.0f hw%.0f h%.0f vx%.2f stomp%d\n", th.name, th.x, th.y, th.hw, th.h, th.vx, th.stompable ? 1 : 0);
                for (const Enemy& e : viewer.enemies())
                    if (std::abs(e.x() - x0) < 200)
                        std::printf("    enemy kind%d state%d active%d harmful%d x%.0f y%.0f h%.0f\n", static_cast<int>(e.kind()), static_cast<int>(e.state()), e.active() ? 1 : 0,
                                    e.harmful() ? 1 : 0, e.x(), e.y(), e.height());
                for (const CustomEnemy& ce : viewer.batch3().customEnemies)
                    if (std::abs(ce.x() - x0) < 200)
                        std::printf("    custom alive%d x%.0f y%.0f hw%.0f h%.0f %s\n", ce.alive() ? 1 : 0, ce.x(), ce.y(), ce.halfWidth(), ce.height(), ce.spec().templateId.c_str());
                break;
            }
            LevelViewer::Event ev = viewer.takeEvent();
            if (ev == LevelViewer::Event::Cleared) { std::printf("  t%-6d CLEARED (s%d x%.0f)\n", t, viewer.stage(), viewer.playerX()); cleared = at; break; }
            if (ev == LevelViewer::Event::Died || ev == LevelViewer::Event::TimeUp || ev == LevelViewer::Event::GameOver) { std::printf("  t%-6d event died\n", t); break; }
            if (idle > 900 && !keepGoing) { std::printf("  t%-6d STUCK at %.0f,%.0f s%d: %s | %s\n", t, viewer.playerX(), viewer.playerY(), viewer.stage(),
                                          LevelBot::stuckCause(viewer, viewer.playerX(), viewer.playerY()).c_str(), bot.debugLine().c_str()); break; }
        }
        std::printf("  coins %d\n", viewer.coins());
        std::printf("  think() after the first tick: avg %.3f ms, max %.2f ms (t%d), over 8 ms: %d of %d ticks\n", thinkN ? thinkSum / thinkN : 0.0, thinkMax,
                    thinkMaxAt, over8, thinkN);
        viewer.stopPlaytest();
    }
    std::printf("RESULT %s\n", cleared >= 0 ? "CLEARED" : "NOT CLEARED");
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return cleared >= 0 ? 0 : 1;
}
