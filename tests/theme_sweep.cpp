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
#include <functional>
#include <algorithm>
#include <map>
#include <string>
#include <nlohmann/json.hpp>
#include "engine/assets/GroundAutoTile.h"
#include "engine/assets/StyleCatalog.h"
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
static void buildSample(LevelViewer& v, const std::function<void(json&)>& settings) {
    v.newLevel("Theme sweep");
    json& raw = v.levelData();
    settings(raw);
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
    auto save = [&] {
        std::ofstream(fs::path(outDir) / "themes.json") << index.dump(1);
        std::ofstream(fs::path(outDir) / "themes.js") << "window.THEME_SWEEP = " << index.dump() << ";\n";
    };
    // One viewer over all folders, newest first (the order given): one entry per style, as the game shows them.
    LevelViewer v(r, dirs);
    v.setHdTextures(hd);
    const StyleCatalog& cat = v.catalog();
    auto folderOf = [&](const std::string& style) {
        for (const auto& d : dirs)
            if (fs::exists(fs::path(d) / "Resources" / "GameThemes" / style / "ThemeSettings.json") ||
                fs::exists(fs::path(d) / "Resources" / "GameThemes" / style / "ThemeSettings.sfmb_theme"))
                return fs::path(d).filename().string();
        return std::string();
    };
    // kind "theme": every theme of every shown style. kind "old": what old levels name (each GameThemes folder,
    // including the hidden v3 copies and the E add-ons, with 2019 int Theme 0..11 and ThemeSet 1..8).
    struct Job { std::string kind, label; json gameTheme, theme, themeSet; };
    std::vector<std::string> allFolders;
    for (const auto& d : dirs) {
        std::error_code ec;
        for (const auto& e : fs::directory_iterator(fs::path(d) / "Resources" / "GameThemes", ec))
            if (e.is_directory() && std::find(allFolders.begin(), allFolders.end(), e.path().filename().string()) == allFolders.end())
                allFolders.push_back(e.path().filename().string());
    }
    // Retired style names that levels may still carry and that now load as another style (SML2Color -> the SML2DX pack):
    // listed so their "old level" pictures are drawn under the style that shows them.
    for (const char* retired : {"SML2Color"})
        if (std::find(allFolders.begin(), allFolders.end(), retired) == allFolders.end()) allFolders.push_back(retired);
    std::sort(allFolders.begin(), allFolders.end());
    for (const std::string& style : cat.styles()) {
        if (!only.empty() && style != only) continue;
        std::vector<Job> jobs;
        for (const std::string& t : cat.themes(style)) jobs.push_back({"theme", t, style, t, nullptr});
        for (const std::string& old : allFolders) {
            if (cat.canonical(old, "").style != style) continue;
            for (int n = 0; n < 12; ++n) jobs.push_back({"old", old + " Theme " + std::to_string(n), old, n, nullptr});
            for (int n = 1; n <= 8; ++n) jobs.push_back({"old", old + " ThemeSet " + std::to_string(n), old, 0, n});
        }
        int styleBad = 0;
        for (const Job& job : jobs) {
            buildSample(v, [&](json& raw) {
                raw["GameTheme"] = job.gameTheme;
                raw["Theme"] = job.theme;
                if (!job.themeSet.is_null()) raw["ThemeSet"] = job.themeSet;
                if (job.kind == "old") raw["Version"] = "Neoarc's Mario Map v1.4";
            });
            LevelViewer::ThemeReport rep = v.themeReport();
            // Pickable: the merged (style, theme) the level shows as is in the editor's lists.
            const StyleCatalog::Pair shown = cat.canonical(job.gameTheme.get<std::string>(), v.level().theme);
            const std::vector<std::string> pick = cat.themes(shown.style);
            const std::vector<std::string> styles = cat.styles();
            const bool pickable = std::find(pick.begin(), pick.end(), shown.theme) != pick.end() &&
                                  std::find(styles.begin(), styles.end(), shown.style) != styles.end();

            v.setPlaying(false);
            SDL_SetRenderTarget(r, target);
            SDL_RenderSetScale(r, static_cast<float>(scale), static_cast<float>(scale));
            setWorldHdScale(scale);
            v.render(1.0);
            SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, W, Hh, 32, SDL_PIXELFORMAT_ARGB8888);
            SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
            setWorldHdScale(1);
            SDL_RenderSetScale(r, 1, 1);
            SDL_SetRenderTarget(r, nullptr);
            const fs::path rel = fs::path(safe(style)) / (job.kind == "old" ? fs::path("old") / (safe(job.label) + ".png")
                                                                             : fs::path(safe(job.label) + ".png"));
            fs::create_directories((fs::path(outDir) / rel).parent_path());
            IMG_SavePNG(s, (fs::path(outDir) / rel).string().c_str());
            SDL_FreeSurface(s);
            // Playable: two seconds of play from the start point without a load error.
            v.setPlaying(true);
            for (int i = 0; i < 120; ++i) v.tick();
            const bool playable = v.status().find("ERROR") == std::string::npos;
            v.setPlaying(false);

            std::vector<std::string> flags;
            if (!rep.known) flags.push_back("not one of the style's themes");
            if (rep.tile.image.empty()) flags.push_back("missing tile sheet");
            else if (rep.tile.step < 0) flags.push_back(std::string("tile fallback ") + stepName(rep.tile.step));
            if (!rep.layersMissing.empty()) flags.push_back("missing layer images");
            if (rep.layersFound.empty() && rep.decorations == 0) flags.push_back("no background (colour only)");
            if (!rep.bgColorKnown) flags.push_back("bg colour default");
            if (!pickable) flags.push_back("not in the editor list");
            if (!playable) flags.push_back("play error");
            json sheets = json::object();
            for (const auto& sh : rep.sheets) {
                sheets[sh.prefix] = {{"image", sh.found.image}, {"how", stepName(sh.found.step)}, {"tier", sh.found.tier}};
                if (sh.anyFolder.image != sh.found.image) sheets[sh.prefix]["before"] = sh.anyFolder.image;  // N-30: changed
                if (!sh.pairedDir.empty()) sheets[sh.prefix]["paired"] = sh.pairedDir;  // drawn with its own folder's frames
                if ((!sh.sheetLoaded || sh.found.image.empty()) && sh.prefix != "Hud" && sh.prefix != "Helmet")
                    flags.push_back("missing " + sh.prefix + " sheet");
            }
            // bad: cannot be drawn or played, or (for a style's own theme) not reachable from the editor.
            const bool bad = rep.tile.image.empty() || !playable || (job.kind == "theme" && (!rep.known || !pickable));
            const std::string status = bad ? "bad" : flags.empty() ? "ok" : "warn";
            ++counts[job.kind + ":" + status];
            styleBad += bad;
            char hex[8];
            std::snprintf(hex, sizeof hex, "#%06X", rep.bgColor & 0xFFFFFF);
            index.push_back({{"kind", job.kind}, {"folder", folderOf(rep.style)}, {"style", style}, {"theme", job.label},
                             {"drawnAs", rep.style + "/" + rep.theme}, {"shownAs", shown.style + "/" + shown.theme},
                             {"legacy", rep.legacy}, {"png", rel.generic_string()}, {"status", status}, {"flags", flags},
                             {"tile", {{"image", rep.tile.image}, {"how", stepName(rep.tile.step)}, {"tier", rep.tile.tier}}},
                             {"layers", rep.layersFound}, {"layersMissing", rep.layersMissing}, {"decorations", rep.decorations},
                             {"bgColor", hex}, {"bgColorName", rep.bgColorName}, {"environment", rep.environment},
                             {"sheets", sheets}, {"hd", rep.hdTextures}});
            std::string fl;
            for (const auto& f : flags) fl += (fl.empty() ? "" : ", ") + f;
            std::printf("%-4s %-5s %s/%s -> %s/%s%s\n", status.c_str(), job.kind.c_str(), style.c_str(), job.label.c_str(),
                        rep.style.c_str(), rep.theme.c_str(), fl.empty() ? "" : ("  [" + fl + "]").c_str());
        }
        save();  // the gallery shows each style as soon as it is done
        std::printf("== %s: %zu entries, %d bad\n", style.c_str(), jobs.size(), styleBad);
    }
    save();
    std::printf("\nthemes: %d ok, %d warn, %d bad | old-level names: %d ok, %d warn, %d bad\n", counts["theme:ok"],
                counts["theme:warn"], counts["theme:bad"], counts["old:ok"], counts["old:warn"], counts["old:bad"]);
    SDL_DestroyTexture(target);
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    IMG_Quit();
    SDL_Quit();
    return counts["theme:bad"] + counts["old:bad"] > 0 ? 1 : 0;
}
