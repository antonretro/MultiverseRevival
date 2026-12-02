// No stand-in path: the four objects that used to be drawn with art of ours / a borrowed frame now use real art in every style.
//   Crate 6065 (Demo 2.1 Crate.png, all five kinds), Rugby Ball 3076 (E_CharginChuck "PassinBall"), a winged custom enemy (E_Wing, else
//   data/ours E_Wing) and Solid 1027 SubType 1 (the style's own pieces) are placed in a blank stage per style, played a while and
//   drawn; the game's own fallback notes (LevelViewer::fallbacks) must hold no STANDIN / PLACEHOLDER / MISSING_ART.
//   build/mvr_standin_test [data folders...] [--styles A,B,...] [--out <shots folder>]   (default folders: the play copy's data_folders.txt)
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <sstream>
#include <string>
#include <vector>
#include "game/states/LevelViewer.h"

namespace fs = std::filesystem;
using namespace mvr;

int main(int argc, char** argv) {
    std::vector<std::string> dirs;
    std::string outDir, stylesArg = "SMB,SMB3,SMW,NSMB,NSMBU";
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--out" && i + 1 < argc) outDir = argv[++i];
        else if (a == "--styles" && i + 1 < argc) stylesArg = argv[++i];
        else dirs.push_back(a);
    }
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
    if (dirs.empty()) { std::printf("no data folders (pass them or have the play copy's data_folders.txt)\n"); return 2; }
    constexpr int W = 416, H = 240;
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("standin test", 0, 0, W, H, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, W, H);
    if (!outDir.empty()) fs::create_directories(outDir);
    int failed = 0, checked = 0;
    {
        LevelViewer v(r, dirs);
        v.setHideNoArt(false);
        std::stringstream ss(stylesArg);
        for (std::string style; std::getline(ss, style, ',');) {
            const auto themes = v.catalog().themes(style);
            if (themes.empty()) { std::printf("%-8s (not in this data)\n", style.c_str()); continue; }
            const std::string theme = std::find(themes.begin(), themes.end(), "Overworld") != themes.end() ? "Overworld" : themes.front();
            v.newLevel("Stand-in test");
            v.levelData()["GameTheme"] = style;
            v.levelData()["Theme"] = theme;
            v.applySettings();
            const int ground = v.level().heightTiles - 3;
            auto add = [&](const char* group, nlohmann::json o) { v.levelData()[group].push_back(std::move(o)); };
            for (int k = 0; k < 5; ++k)  // Crates: every kind (the damaged states of Ice / Crystal too)
                add("EventObject", {{"Type", 6065}, {"X", 40 + k * 24}, {"Y", (ground - 3) * 16}, {"SubType", k}, {"DamageState", k >= 3 ? 1 : 0}});
            add("EventObject", {{"Type", 6065}, {"X", 40 + 5 * 24}, {"Y", (ground - 3) * 16}, {"SubType", 4}, {"DamageState", 2}});
            add("Enemy", {{"Type", 3076}, {"X", 240}, {"Y", (ground - 2) * 16}});
            add("Enemy", {{"Type", 3068}, {"X", 300}, {"Y", (ground - 2) * 16}, {"Winged", true}, {"WingPosition", 2}, {"WalkSpeed", 0.0}, {"HitBoxWidth", 14}, {"HitBoxHeight", 16}});
            add("MapObject", {{"Type", 1027}, {"X", 20}, {"Y", ground - 4}, {"Width", 4}, {"Height", 3}, {"SubType", 1}});
            v.objectsChanged();
            v.setCamera(0, 1e9);
            v.startPlaytest();
            for (int t = 0; t < 40; ++t) { v.tick(); if (t % 4 == 0) { SDL_SetRenderTarget(r, target); v.render(1.0); SDL_SetRenderTarget(r, nullptr); } }
            for (const auto& g : v.batch3().gizmos)  // Crate (Demo 2.1): a 3 x 3 box resting on the ground row (Anthony: "half a tile off")
                if (g.type == 6065)
                    std::printf("  %-8s crate kind %d  box x %.0f..%.0f  y %.0f..%.0f  (ground row top y %d, camera y %.0f)\n", style.c_str(),
                                g.crateKind, g.left(), g.right(), g.top(), g.bottom(), ground * 16, v.cameraY());
            if (!outDir.empty()) {
                SDL_SetRenderTarget(r, target);
                v.render(1.0);
                std::vector<uint32_t> px(static_cast<size_t>(W) * H);
                SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, px.data(), W * 4);
                SDL_SetRenderTarget(r, nullptr);
                SDL_Surface* sf = SDL_CreateRGBSurfaceWithFormatFrom(px.data(), W, H, 32, W * 4, SDL_PIXELFORMAT_ARGB8888);
                IMG_SavePNG(sf, (fs::path(outDir) / (style + ".png")).string().c_str());
                SDL_FreeSurface(sf);
            }
            ++checked;
            bool bad = false;
            for (const auto& f : v.fallbacks()) {
                std::printf("  FAIL %-8s %s: %s\n", style.c_str(), f.kind.c_str(), f.what.c_str());
                bad = true;
            }
            if (bad) ++failed;
            else std::printf("PASS %-8s no stand-in path taken (Crate x6, Rugby Ball, winged custom enemy, Solid sub type 1)\n", style.c_str());
        }
    }
    std::printf("%d style(s) checked, %d failed\n", checked, failed);
    std::fflush(stdout);
    std::_Exit(failed || !checked ? 1 : 0);
}
