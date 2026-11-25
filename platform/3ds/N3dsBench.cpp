// 3DS benchmark (ours): with sdmc:/3ds/MultiverseRevival/perf_run.txt on the SD card the game skips the title, plays the
// listed levels on its own (run right, jump every 50 ticks, like tests/release_check.cpp) with the normal top + bottom
// screen drawing, and appends one line per level to perf.txt:
//   <level>  <style/theme>  cpu avg / max ms per frame (tick + draw, without the wait for the screen), fps, peak RAM, textures
// then quits. perf_run.txt: "ticks=<n>" (default 900 = 15 s), then one line per level: part of its file path (the first
// level whose path contains it). Lines starting with '#' are ignored. Delete the file to play normally.
#ifdef __3DS__
#include <3ds.h>
#include <SDL.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>
#include "engine/core/Prof.h"
#include "engine/net/Http.h"
#include "engine/platform/Window.h"
#include "game/states/LevelViewer.h"
#include "platform/3ds/N3dsRender.h"
#include "platform/3ds/N3dsSystem.h"

namespace mvr::n3ds {

namespace {
constexpr int kWarmUp = 60;  // frames played before measuring (lazy picture loading)
const char* kRunFile = "sdmc:/3ds/MultiverseRevival/perf_run.txt";
const char* kOutFile = "sdmc:/3ds/MultiverseRevival/perf.txt";
}  // namespace

bool benchRequested() {
    std::ifstream f(kRunFile);
    return static_cast<bool>(f);
}

int runBench(Window& window, LevelViewer& v) {
    std::ifstream in(kRunFile);
    int ticks = 900;
    std::vector<std::string> wanted;
    for (std::string line; std::getline(in, line);) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        if (line.rfind("ticks=", 0) == 0) ticks = std::max(60, std::atoi(line.c_str() + 6));
        else if (line.rfind("slider=", 0) == 0) SDL_N3DS_ForceSlider(static_cast<float>(std::atof(line.c_str() + 7)));
        else wanted.push_back(line);
    }
    std::FILE* out = std::fopen(kOutFile, "a");
    if (!out) return 1;
    std::fprintf(out, "# bench %s, %d ticks a level, %s\n", isNew3ds() ? "New 3DS" : "old 3DS", ticks, "cpu ms = tick + draw");
    std::fflush(out);
    SDL_Renderer* r = window.renderer();
    SDL_N3DS_SetFrameCap(0);  // measure the real frame time
    auto key = [&](SDL_Keycode k, bool down) {
        SDL_Event e{};
        e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
        e.key.keysym.sym = k;
        e.key.keysym.scancode = SDL_GetScancodeFromKey(k);
        v.handleEvent(e);
    };
    using Clock = std::chrono::steady_clock;
    for (const std::string& want : wanted) {
        if (want == "online" || want.rfind("online ", 0) == 0) {  // one request to the level server, through httpc
            const std::string url = want.size() > 7 ? want.substr(7) : std::string("https://levels.antonretro.com/api/health");
            const auto t0 = Clock::now();
            const net::HttpResponse res = net::httpRequest("GET", url, "", {}, 8000);
            std::fprintf(out, "online %s\tstatus %d\t%.0f ms\t%s\t%.80s\n", url.c_str(), res.status,
                         std::chrono::duration<double, std::milli>(Clock::now() - t0).count(), res.error.c_str(), res.body.c_str());
            std::fflush(out);
            continue;
        }
        if (want.rfind("styles ", 0) == 0) {  // "styles <level>": that level in every style, RAM and speed for each
            // "styles <level> | NSMB,SMO": only those styles (the part after '|').
            std::string lv = want.substr(7), only;
            if (const size_t bar = lv.find('|'); bar != std::string::npos) {
                only = "," + lv.substr(bar + 1) + ",";
                lv = lv.substr(0, bar);
                while (!lv.empty() && lv.back() == ' ') lv.pop_back();
                only.erase(std::remove(only.begin(), only.end(), ' '), only.end());
            }
            size_t li = v.levelCount();
            for (size_t i = 0; i < v.levelCount(); ++i)
                if (v.levelPath(i).find(lv) != std::string::npos) { li = i; break; }
            if (li == v.levelCount()) { std::fprintf(out, "styles: %s not found\n", lv.c_str()); continue; }
            v.openLevel(li);
            const std::vector<std::string> styles = v.styleNames();
            for (const std::string& st : styles) {
                if (!aptMainLoop()) break;
                if (!only.empty() && only.find("," + st + ",") == std::string::npos) continue;
                for (int i = 0; i < prof::kSlots; ++i) prof::slots()[i].ms = 0;
                double tickSum = 0, runSum = 0;
                Uint32 maxQuads = 0, maxDraws = 0;
                SDL_N3DS_TakeRunMs();
                v.openLevel(li);  // fresh each time: the previous style's pictures are freed with its texture cache
                v.levelData()["GameTheme"] = st;
                const auto l0 = Clock::now();
                v.applySettings();
                const double loadS = std::chrono::duration<double>(Clock::now() - l0).count();
                v.startPlaytest();
                key(SDLK_RIGHT, true);
                unsigned long peak = 0;
                size_t peakTex = 0;
                double sum = 0;
                const int n = 180, warm = kWarmUp;
                for (int t = 0; t < n + warm && aptMainLoop(); ++t) {
                    if (t == warm) {  // measure from here: the first frames load pictures on first use
                        for (int i = 0; i < prof::kSlots; ++i) prof::slots()[i].ms = 0;
                        sum = tickSum = runSum = 0;
                        maxQuads = maxDraws = 0;
                        SDL_N3DS_TakeRunMs();
                    }
                    SDL_Event e;
                    while (SDL_PollEvent(&e)) {}
                    const auto t0 = Clock::now();
                    v.tick();
                    if (v.takeEvent() != LevelViewer::Event::None) { v.continueAfterDeath(); key(SDLK_RIGHT, true); }
                    tickSum += std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
                    window.beginWorld();
                    v.render(1.0);
                    window.endWorld();
                    window.beginBottom();
                    v.renderHud();
                    window.endBottom();
                    SDL_RenderFlush(r);
                    sum += std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
                    window.present();
                    peak = std::max(peak, heapUsed() + linearUsed());
                    size_t tex = 0;
                    Uint32 q = 0, d = 0;
                    SDL_N3DS_GetRenderStats(&tex, nullptr, &q, &d);
                    peakTex = std::max(peakTex, tex);
                    maxQuads = std::max(maxQuads, q);
                    maxDraws = std::max(maxDraws, d);
                    runSum += SDL_N3DS_TakeRunMs();
                }
                key(SDLK_RIGHT, false);
                std::fprintf(out, "style %-16s\ttheme %s\tcpu %.1f ms\tpeak %.1f MB\ttextures %.1f MB\tload %.1f s\tfree linear %.1f MB\n",
                             st.c_str(), v.themeName().c_str(), sum / n, peak / 1048576.0, peakTex / 1048576.0, loadS,
                             (linearTotal() - linearUsed()) / 1048576.0);
                std::fprintf(out, "  tick %.1f ms, driver %.1f ms, quads %u, draw calls %u, world ms/frame:", tickSum / n, runSum / n, static_cast<unsigned>(maxQuads),
                             static_cast<unsigned>(maxDraws));
                for (int i = 0; i < prof::kSlots; ++i)
                    if (prof::slots()[i].name && prof::slots()[i].ms > 0.05 * n) std::fprintf(out, " %s %.1f", prof::slots()[i].name, prof::slots()[i].ms / n);
                std::fprintf(out, "\n");
                std::fflush(out);
            }
            continue;
        }
        size_t idx = v.levelCount();
        for (size_t i = 0; i < v.levelCount(); ++i)
            if (v.levelPath(i).find(want) != std::string::npos) { idx = i; break; }
        if (idx == v.levelCount()) {
            std::fprintf(out, "%s\tnot found\n", want.c_str());
            std::fflush(out);
            continue;
        }
        const auto load0 = Clock::now();
        v.openLevel(idx);
        const double loadS = std::chrono::duration<double>(Clock::now() - load0).count();
        unsigned long peak = 0;
        size_t peakTex = 0;
        double sum = 0, worst = 0, tickSum = 0, worldSum = 0, waitSum = 0;
        Uint32 maxQuads = 0;
        for (int i = 0; i < prof::kSlots; ++i) prof::slots()[i].ms = 0;
        v.startPlaytest();
        key(SDLK_RIGHT, true);
        key(SDLK_x, true);
        auto wall0 = Clock::now();
        for (int t = 0; t < ticks + kWarmUp && aptMainLoop(); ++t) {
            if (t == kWarmUp) {  // measure from here: the first frames load pictures on first use
                for (int i = 0; i < prof::kSlots; ++i) prof::slots()[i].ms = 0;
                sum = worst = tickSum = worldSum = waitSum = 0;
                maxQuads = 0;
                wall0 = Clock::now();
                SDL_N3DS_TakeWaitMs();
            }
            SDL_Event e;
            while (SDL_PollEvent(&e)) {
                if (e.type == SDL_QUIT) { std::fclose(out); return 0; }
            }
            if (t % 50 == 0) key(SDLK_z, true);
            if (t % 50 == 25) key(SDLK_z, false);
            const auto t0 = Clock::now();
            v.tick();
            if (v.takeEvent() != LevelViewer::Event::None) {
                v.continueAfterDeath();
                key(SDLK_RIGHT, true);
                key(SDLK_x, true);
            }
            const auto t1 = Clock::now();
            tickSum += std::chrono::duration<double, std::milli>(t1 - t0).count();
            SDL_N3DS_TakeWaitMs();
            window.beginWorld();
            v.render(1.0);
            window.endWorld();
            SDL_RenderFlush(r);
            worldSum += std::chrono::duration<double, std::milli>(Clock::now() - t1).count();
            waitSum += SDL_N3DS_TakeWaitMs();
            window.beginUi();
            window.endUi();
            window.beginBottom();
            SDL_SetRenderDrawColor(r, 20, 24, 48, 255);
            SDL_RenderClear(r);
            v.renderHud();
            window.endBottom();
            SDL_RenderFlush(r);
            const double ms = std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
            sum += ms;
            if (ms > worst && t > kWarmUp) worst = ms;
            window.present();
            const unsigned long used = heapUsed() + linearUsed();
            if (used > peak) peak = used;
            size_t tex = 0;
            Uint32 quads = 0;
            SDL_N3DS_GetRenderStats(&tex, nullptr, &quads, nullptr);
            if (tex > peakTex) peakTex = tex;
            if (quads > maxQuads) maxQuads = quads;
        }
        const double wallS = std::chrono::duration<double>(Clock::now() - wall0).count();
        key(SDLK_RIGHT, false);
        key(SDLK_x, false);
        key(SDLK_z, false);
        std::fprintf(out, "%s%s\t%s/%s\tcpu avg %.1f (tick %.1f world %.1f of it gpu wait %.1f) max %.1f ms\t%.1f fps\tpeak %.1f MB\ttextures %.1f MB\tquads %u\tload %.1f s\n",
                     SDL_N3DS_StereoState() == 1 ? "[3D] " : SDL_N3DS_StereoState() == 2 ? "[3D paused] " : "", v.currentFile().c_str(), v.styleName().c_str(), v.themeName().c_str(), sum / ticks, tickSum / ticks, worldSum / ticks, waitSum / ticks, worst, ticks / wallS,
                     peak / 1048576.0, peakTex / 1048576.0, static_cast<unsigned>(maxQuads), loadS);
        std::fprintf(out, "  world ms/frame:");
        for (int i = 0; i < prof::kSlots; ++i)
            if (prof::slots()[i].name) std::fprintf(out, " %s %.2f", prof::slots()[i].name, prof::slots()[i].ms / ticks);
        std::fprintf(out, "\n");
        std::fflush(out);
    }
    std::fprintf(out, "# bench done\n");
    std::fclose(out);
    return 0;
}

}  // namespace mvr::n3ds
#endif
