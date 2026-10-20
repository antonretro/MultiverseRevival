// Theme sweep: one small sample level per style x theme, rendered at 416x240, plus an index of what each theme found.
// Run: build/mvr_theme_sweep <out folder> <game data folder> [more folders]
//   e.g. build/mvr_theme_sweep build/theme_sweep "dist/Multiverse Revival/Data/Demo 2.1" ".../Classic 2019" ".../v7.8"
// Writes <out>/<folder>/<style>/<theme>.png, <out>/themes.json and <out>/themes.js (the same data for
// site/themes.html, which loads it with a <script> tag so it works from file://). The PNGs show the original art:
// keep them local (build/ is git-ignored). Options: --hd (load @2x partners and render at 832x480), --only <style>.
#include <SDL.h>
#include <SDL_image.h>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <nlohmann/json.hpp>
#include "engine/assets/GroundAutoTile.h"
#include "engine/render/TextureCache.h"
#include "game/states/LevelViewer.h"

namespace fs = std::filesystem;
using namespace mvr;
using nlohmann::json;

static std::string safe(std::string s) {
    for (char& c : s)
        if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_' || c == '.')) c = '_';
    return s;
}
static const char* stepName(int step) { return step >= 0 ? (step == 0 ? "own" : "inherited") : step == -1 ? "Overworld" : step == -2 ? "plain" : "missing"; }

// The sample: ground, a block row, a pipe, a semisolid, a few enemies and two items out of blocks. Tiles from
// docs/data/tile_names.txt (1 Brick, 2 Item, 6 Hard Brick, 14/15 pipe head, 30/31 pipe body, 58-60 Semi_solid top).
static void buildSample(LevelViewer& v, const std::string& style, const std::string& theme) {
    v.newLevel("Theme sweep");
    json& raw = v.levelData();
    raw["GameTheme"] = style;
    raw["Theme"] = theme;
    const int H = v.level().heightTiles, top = H - 3;  // top ground row
    const int feet = top * Level::kTileSize;
    raw["Enemy"] = json::array({
        {{"Type", 3001}, {"X", 3 * 16 + 8}, {"Y", feet}},   // Goomba
        {{"Type", 3002}, {"X", 21 * 16 + 8}, {"Y", feet}},  // green Koopa
        {{"Type", 3017}, {"X", 24 * 16 + 8}, {"Y", feet}},  // Buzzy Beetle
    });
    v.applySettings();
    std::vector<std::array<int, 3>> edits;
    const int blockRow = top - 4;
    const int blocks[] = {1, 2, 1, 2, 6};
    for (int i = 0; i < 5; ++i) edits.push_back({5 + i, blockRow, blocks[i]});
    edits.push_back({12, top - 2, 14}); edits.push_back({13, top - 2, 15});
    edits.push_back({12, top - 1, 30}); edits.push_back({13, top - 1, 31});
    edits.push_back({16, top - 3, 58}); edits.push_back({17, top - 3, 59}); edits.push_back({18, top - 3, 59}); edits.push_back({19, top - 3, 60});
    v.editTiles(edits);
    v.objectsChanged();
    v.addPreviewItem(Item::Kind::Mushroom, 6, blockRow, 40);
    v.addPreviewItem(Item::Kind::FireFlower, 8, blockRow, 40);
    v.setCamera(0, 1e9);
}

int main(int argc, char** argv) {
    std::vector<std::string> dirs;
    std::string outDir, only;
    bool hd = false;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--hd") hd = true;
        else if (a == "--only" && i + 1 < argc) only = argv[++i];
        else if (outDir.empty()) outDir = a;
        else dirs.push_back(a);
    }
    if (outDir.empty() || dirs.empty()) { std::printf("usage: mvr_theme_sweep <out folder> <data folder>... [--hd] [--only <style>]\n"); return 2; }
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("theme sweep", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    const int scale = hd ? 2 : 1, W = 416 * scale, Hh = 240 * scale;
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, W, Hh);
    fs::create_directories(outDir);

    json index = json::array();
    std::map<std::string, int> counts;
    for (size_t fi = 0; fi < dirs.size(); ++fi) {
        // The folder under test first: levels made here look up styles there first, like its own levels do.
        std::vector<std::string> order{dirs[fi]};
        for (size_t j = 0; j < dirs.size(); ++j) if (j != fi) order.push_back(dirs[j]);
        const fs::path gt = fs::path(dirs[fi]) / "Resources" / "GameThemes";
        if (!fs::exists(gt)) continue;
        const std::string folder = fs::path(dirs[fi]).filename().string();
        LevelViewer v(r, order);
        v.setHdTextures(hd);
        v.setPlaying(false);
        std::vector<std::string> styles;
        for (const auto& e : fs::directory_iterator(gt)) if (e.is_directory()) styles.push_back(e.path().filename().string());
        std::sort(styles.begin(), styles.end());
        for (const std::string& style : styles) {
            if (!only.empty() && style != only) continue;
            buildSample(v, style, "");
            const std::vector<std::string> themes = v.themeNames();
            for (const std::string& theme : themes) {
                buildSample(v, style, theme);
                LevelViewer::ThemeReport rep = v.themeReport();

                SDL_SetRenderTarget(r, target);
                SDL_RenderSetScale(r, static_cast<float>(scale), static_cast<float>(scale));
                setWorldHdScale(scale);
                v.render(1.0);
                SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, W, Hh, 32, SDL_PIXELFORMAT_ARGB8888);
                SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
                setWorldHdScale(1);
                SDL_RenderSetScale(r, 1, 1);
                SDL_SetRenderTarget(r, nullptr);
                const fs::path rel = fs::path(safe(folder)) / safe(style) / (safe(theme) + ".png");
                fs::create_directories((fs::path(outDir) / rel).parent_path());
                IMG_SavePNG(s, (fs::path(outDir) / rel).string().c_str());
                SDL_FreeSurface(s);

                // Status flags. bad: nothing to draw tiles with. warn: a fallback the original would also take, or a
                // missing optional picture. The flags say which.
                std::vector<std::string> flags;
                if (!rep.known) flags.push_back("unknown theme");
                if (rep.tile.image.empty()) flags.push_back("missing tile sheet");
                else if (rep.tile.step < 0) flags.push_back(std::string("tile fallback ") + stepName(rep.tile.step));
                if (!rep.layersMissing.empty()) flags.push_back("missing layer images");
                if (rep.layersFound.empty() && rep.decorations == 0) flags.push_back("no background (colour only)");
                if (!rep.bgColorKnown) flags.push_back("bg colour default");
                json sheets = json::object();
                for (const auto& sh : rep.sheets) {
                    sheets[sh.prefix] = {{"image", sh.found.image}, {"how", stepName(sh.found.step)}, {"tier", sh.found.tier}};
                    // Hud / Helmet are informational (the HUD draws from the main folder; few styles have helmets).
                    if ((!sh.sheetLoaded || sh.found.image.empty()) && sh.prefix != "Hud" && sh.prefix != "Helmet")
                        flags.push_back("missing " + sh.prefix + " sheet");
                }
                const bool bad = rep.tile.image.empty() || !rep.known;
                const std::string status = bad ? "bad" : flags.empty() ? "ok" : "warn";
                ++counts[status];
                char hex[8];
                std::snprintf(hex, sizeof hex, "#%06X", rep.bgColor & 0xFFFFFF);
                index.push_back({{"folder", folder}, {"style", style}, {"theme", theme}, {"legacy", rep.legacy},
                                 {"png", rel.generic_string()}, {"status", status}, {"flags", flags},
                                 {"tile", {{"image", rep.tile.image}, {"how", stepName(rep.tile.step)}, {"tier", rep.tile.tier}}},
                                 {"layers", rep.layersFound}, {"layersMissing", rep.layersMissing}, {"decorations", rep.decorations},
                                 {"bgColor", hex}, {"bgColorName", rep.bgColorName}, {"environment", rep.environment},
                                 {"sheets", sheets}, {"hd", rep.hdTextures}});
                std::printf("%-4s %s/%s/%s%s\n", status.c_str(), folder.c_str(), style.c_str(), theme.c_str(),
                            flags.empty() ? "" : ("  [" + [&] { std::string j; for (auto& f : flags) j += (j.empty() ? "" : ", ") + f; return j; }() + "]").c_str());
            }
        }
    }
    std::ofstream(fs::path(outDir) / "themes.json") << index.dump(1);
    std::ofstream(fs::path(outDir) / "themes.js") << "window.THEME_SWEEP = " << index.dump() << ";\n";
    std::printf("\n%zu pairs: %d ok, %d warn, %d bad\n", index.size(), counts["ok"], counts["warn"], counts["bad"]);
    SDL_DestroyTexture(target);
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    IMG_Quit();
    SDL_Quit();
    return counts["bad"] > 0 ? 1 : 0;
}
