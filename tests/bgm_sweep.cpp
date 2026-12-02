// Which music each style x theme plays. For every style and every theme it lists, a blank stage is opened and the theme's BGM name is
// read back (LevelViewer::themeBgm, after SoundLibrary::resolveBgm picked a stand-in for a missing track: its "BGM: <style>/<theme> has
// no ... track, playing ..." log line is captured). Writes a TSV: style, theme, wanted track, played track, stand-in (yes/no).
//   build/mvr_bgm_sweep <out.tsv> [data folders...] (default: the play copy's data_folders.txt)
#include <SDL.h>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include "game/states/LevelViewer.h"

namespace fs = std::filesystem;
using namespace mvr;

static std::string gWanted, gPlayed;
static void logFn(void*, int, SDL_LogPriority, const char* m) {
    const std::string s = m ? m : "";
    // "BGM: <style>/<theme> has no \"X\" track, playing \"Y\""
    if (s.rfind("BGM: ", 0) != 0) return;
    const size_t a = s.find("has no \""), b = s.find("\" track, playing \"");
    if (a == std::string::npos || b == std::string::npos) return;
    gWanted = s.substr(a + 8, b - a - 8);
    gPlayed = s.substr(b + 18, s.size() - b - 19);
}

int main(int argc, char** argv) {
    if (argc < 2) { std::printf("usage: mvr_bgm_sweep <out.tsv> [data folders...]\n"); return 2; }
    std::vector<std::string> dirs(argv + 2, argv + argc);
    if (dirs.empty()) {
        const char* home = std::getenv("USERPROFILE");
        const fs::path play = home ? fs::path(home) / "Downloads" / "Multiverse Revival" : fs::path();
        if (FILE* f = home ? std::fopen((play / "data_folders.txt").string().c_str(), "r") : nullptr) {
            char line[1024];
            while (std::fgets(line, sizeof line, f)) {
                std::string l = line;
                while (!l.empty() && (l.back() == '\n' || l.back() == '\r' || l.back() == ' ')) l.pop_back();
                if (l.empty() || l[0] == '#') continue;
                if (fs::is_directory(play / l)) dirs.push_back((play / l).string());
            }
            std::fclose(f);
        }
    }
    SDL_Init(SDL_INIT_VIDEO);
    SDL_LogSetOutputFunction(logFn, nullptr);
    SDL_Window* win = SDL_CreateWindow("bgm", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    std::ofstream out(argv[1]);
    out << "style\ttheme\twanted\tplayed\tstandin\n";
    int rows = 0, standins = 0;
    {
        LevelViewer v(r, dirs);
        for (const std::string& style : v.catalog().styles())
            for (const std::string& theme : v.catalog().themes(style)) {
                gWanted.clear();
                gPlayed.clear();
                v.newLevel("bgm");
                v.levelData()["GameTheme"] = style;
                v.levelData()["Theme"] = theme;
                v.applySettings();
                const std::string played = v.themeBgm();
                const bool standin = !gPlayed.empty();
                out << style << '\t' << theme << '\t' << (standin ? gWanted : played) << '\t' << played << '\t' << (standin ? "yes" : "no") << '\n';
                ++rows;
                standins += standin;
            }
    }
    out.close();
    std::printf("%d style x theme rows, %d play a stand-in track\n", rows, standins);
    std::fflush(stdout);
    std::_Exit(0);
}
