// Style / theme switch cost on real data: applySettings() (what the editor does when a style or theme is picked), the
// first rendered frames after it, and the first play-test ticks. Run with MVR_TIMING=1 to see setupLevel's parts.
// Run: build/mvr_theme_apply_perf <game data folder> [more]   (reads only; nothing is written)
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>
#include <cstdlib>
#include "engine/audio/Audio.h"
#include "engine/render/TexturePrefetch.h"
#include "game/states/LevelViewer.h"

using namespace mvr;
static double nowMs() { return SDL_GetPerformanceCounter() * 1000.0 / SDL_GetPerformanceFrequency(); }

int main(int argc, char** argv) {
    if (argc < 2) { std::printf("usage: mvr_theme_apply_perf <game data folder> [more]\n"); return 2; }
    SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);  // silent always: the dummy device still does the decode / render work
    SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("theme apply perf", 0, 0, 1920, 1080, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_TARGETTEXTURE);
    if (!r) r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    SDL_RenderSetLogicalSize(r, 416, 240);
    std::vector<std::string> dirs(argv + 1, argv + argc);
    // MVR_AUDIO=1: open the real audio device (a silent dummy device: the music work is timed, nothing plays): music / SoundFont cost shows in the play
    // columns. MVR_PREFETCH=<ms>: ask for the style's pictures that long before applying (the picker's focus dwell).
    const bool audio = std::getenv("MVR_AUDIO") != nullptr && Audio::get().init();
    const char* pf = std::getenv("MVR_PREFETCH");
    const int dwell = pf ? std::max(0, std::atoi(pf)) : -1;
    std::printf("audio %s, prefetch %s\n", audio ? "on" : "off", dwell >= 0 ? "on" : "off");
    LevelViewer viewer(r, dirs);
    for (int i = 0; i < 3; ++i) viewer.render(1.0);
    const auto styles = viewer.styleNames();
    std::printf("%zu styles\n%-16s %-18s %9s %9s %9s %9s\n", styles.size(), "style", "theme", "apply ms", "1st frame", "play 30", "worst");
    int shown = 0;
    for (const std::string& st : styles) {
        const auto themes = viewer.previewThemes(st);
        if (themes.empty()) continue;
        for (size_t ti = 0; ti < std::min<size_t>(2, themes.size()); ++ti) {  // theme 0: style switch; theme 1: theme-only switch
            auto& raw = viewer.levelData();
            raw["GameTheme"] = st;
            raw["Theme"] = themes[ti];
            std::fprintf(stderr, "--- %s / %s\n", st.c_str(), themes[ti].c_str());
            if (dwell >= 0) { viewer.prefetchStyle(st, themes[ti]); SDL_Delay(static_cast<Uint32>(dwell)); }
            const double a0 = nowMs();
            viewer.applySettings();
            const double a = nowMs() - a0;
            const double f0 = nowMs();
            viewer.render(1.0);
            const double f = nowMs() - f0;
            viewer.setPlaying(true);
            const double p0 = nowMs();
            double worst = 0;
            for (int i = 0; i < 30; ++i) {
                const double t0 = nowMs();
                viewer.tick();
                viewer.render(1.0);
                worst = std::max(worst, nowMs() - t0);
            }
            const double p = nowMs() - p0;
            std::printf("%-16s %-18s %9.1f %9.1f %9.1f %9.1f\n", st.c_str(), themes[ti].c_str(), a, f, p, worst);
        }
        if (++shown >= 16) break;
    }
    const auto ps = prefetch::stats();
    std::printf("prefetch: %d files requested, %d used, %d not started in time\n", ps.requested, ps.hits, ps.queuedMisses);
    Audio::get().shutdown();
    prefetch::shutdown();
    if (dwell >= 0 && ps.hits == 0) {
        std::printf("FAIL: prefetch was requested but no decoded picture was ever taken (the keys do not match)\n");
        return 1;
    }
    return 0;
}
