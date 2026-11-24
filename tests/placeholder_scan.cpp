// Release gate: every palette object in every style x theme, played and drawn; lists every fallback the viewer drew
// (LevelViewer::noteFallback: PLACEHOLDER box / outline, MISSING_ART nothing drawn, STANDIN art drawn or borrowed by us).
// Run: build/mvr_placeholder_scan <out folder> <game data folder> [more folders] [--only <style>]
// Writes <out>/fallbacks.tsv (kind, what, style, theme), <out>/summary.md and <out>/shots/*.png (the first frame that
// showed each PLACEHOLDER / MISSING_ART). Exit 1 when any PLACEHOLDER was drawn. build/ is git-ignored (original art).
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include "engine/assets/StyleCatalog.h"
#include "engine/render/TextureCache.h"
#include "game/editor/Palette.h"
#include "game/states/LevelViewer.h"

namespace fs = std::filesystem;
using namespace mvr;

static std::string safe(std::string s) {
    for (char& c : s)
        if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_' || c == '.')) c = '_';
    return s.substr(0, 80);
}

int main(int argc, char** argv) {
    std::vector<std::string> dirs;
    std::string outDir, only;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--only" && i + 1 < argc) only = argv[++i];
        else if (outDir.empty()) outDir = a;
        else dirs.push_back(a);
    }
    if (outDir.empty() || dirs.empty()) { std::printf("usage: mvr_placeholder_scan <out folder> <data folder>... [--only <style>]\n"); return 2; }
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("placeholder scan", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 416, 240);
    fs::create_directories(fs::path(outDir) / "shots");

    // Every placeable object type on the palette (tiles excluded), in palette order.
    std::vector<int> types;
    for (const auto& tab : paletteTabs())
        for (const auto& panel : tab.panels)
            for (const auto& button : panel.buttons)
                for (const auto& v : button.variants)
                    if (v.type >= 1000 && v.type != 1003 && std::find(types.begin(), types.end(), v.type) == types.end())
                        types.push_back(v.type);

    LevelViewer v(r, dirs);
    const StyleCatalog& cat = v.catalog();
    std::ofstream tsv((fs::path(outDir) / "fallbacks.tsv").string());
    tsv << "kind\twhat\tstyle\ttheme\n";
    std::map<std::string, std::set<std::string>> where;  // "KIND\twhat" -> "style/theme"
    std::set<std::string> shot;
    int themesRun = 0;
    for (const std::string& style : cat.styles()) {
        if (!only.empty() && style != only) continue;
        for (const std::string& theme : cat.themes(style)) {
            v.newLevel("Placeholder scan");
            v.levelData()["GameTheme"] = style;
            v.levelData()["Theme"] = theme;
            v.applySettings();
            const int feet = (v.level().heightTiles - 3) * Level::kTileSize;
            for (size_t i = 0; i < types.size(); ++i) {
                const int t = types[i];
                const double x = 96 + static_cast<double>(i) * 19.5;  // one row over the 16 pages
                v.addObject(groupName(groupOfType(t)), t, x, groupOfType(t) == ObjectGroup::MapObject ? feet - 16 : feet);
            }
            v.objectsChanged();
            v.startPlaytest();
            for (int k = 0; k < 20; ++k) v.tick();
            const int worldW = v.level().widthTiles * Level::kTileSize;
            for (int camX = 0; camX < worldW; camX += 400) {
                const size_t before = v.fallbacks().size();
                v.setCamera(camX, 1e9);
                SDL_SetRenderTarget(r, target);
                v.render(1.0);
                bool want = false;
                std::string first;
                for (size_t f = before; f < v.fallbacks().size(); ++f) {
                    const auto& fb = v.fallbacks()[f];
                    if (fb.kind != "STANDIN" && shot.insert(fb.kind + fb.what).second) { want = true; if (first.empty()) first = fb.kind + "_" + fb.what; }
                }
                if (want) {
                    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, 416, 240, 32, SDL_PIXELFORMAT_ARGB8888);
                    SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
                    IMG_SavePNG(s, (fs::path(outDir) / "shots" / (safe(first) + "__" + safe(style + "_" + theme) + ".png")).string().c_str());
                    SDL_FreeSurface(s);
                }
                SDL_SetRenderTarget(r, nullptr);
            }
            v.stopPlaytest();
            for (const auto& fb : v.fallbacks()) {
                tsv << fb.kind << '\t' << fb.what << '\t' << style << '\t' << theme << '\n';
                where[fb.kind + "\t" + fb.what].insert(style + "/" + theme);
            }
            ++themesRun;
        }
        std::printf("%s done\n", style.c_str());
        std::fflush(stdout);
    }
    int placeholders = 0;
    std::ofstream md((fs::path(outDir) / "summary.md").string());
    md << "# Placeholder scan\n\n" << types.size() << " palette objects x " << themesRun << " style/themes.\n\n| kind | what | style/themes |\n|---|---|---|\n";
    for (const auto& [key, set] : where) {
        const std::string kind = key.substr(0, key.find('\t')), what = key.substr(key.find('\t') + 1);
        if (kind == "PLACEHOLDER") ++placeholders;
        std::string ex;
        int n = 0;
        for (const auto& s : set) { if (n++ < 3) ex += (ex.empty() ? "" : ", ") + s; }
        md << "| " << kind << " | " << what << " | " << set.size() << " (" << ex << (set.size() > 3 ? ", ..." : "") << ") |\n";
        std::printf("%-11s %4zu  %s\n", kind.c_str(), set.size(), what.c_str());
    }
    std::printf("\n%zu objects x %d style/themes: %d distinct PLACEHOLDER kinds, %zu fallback kinds total\n", types.size(), themesRun, placeholders, where.size());
    md.close();
    tsv.close();
    std::fflush(stdout);
    std::_Exit(placeholders ? 1 : 0);  // skip SDL / texture teardown
}
