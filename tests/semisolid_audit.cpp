// Semisolid audit: every style x theme, every one-way / tile-placing platform object, drawn and checked by pixels.
// For each theme the sample stage is drawn without the object, then with it; the object's top row (its standing
// surface) must change pixels. An object you can stand on but that changes nothing there is "invisible".
// Second part: every level of every data folder, its one-way cells (semisolid tiles + platform tops) whose tile has no
// picture in its theme's tile sheet (LevelViewer::invisibleOneWayCells).
// Run: build/mvr_semisolid_audit <report.md> <game data folder> [more folders] [--only <style>] [--shots <folder>]
//      [--no-levels] [--no-themes]
//   Writes the report (docs/semisolid_audit.md holds the last one); --shots saves before/after PNGs of every invisible
//   case (original art: keep them in build/). Exit 1 when any object is invisible in any theme.
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include "engine/assets/StyleCatalog.h"
#include "engine/render/TextureCache.h"
#include "game/states/LevelViewer.h"

namespace fs = std::filesystem;
using namespace mvr;
using nlohmann::json;

namespace {
constexpr int W = 416, H = 240, T = 16;

// One platform object: where it goes (tiles) and the cells of its top row on screen (the camera sits at the stage
// bottom, so row r is at y = r * 16 - camY).
struct Probe {
    const char* name;
    const char* group;
    json object;      // as stored in a level
    int tx, ty, w;    // top row: tiles tx .. tx + w - 1 in row ty
};

std::vector<Probe> probes(int top) {
    const int row = top - 4;  // four tiles above the ground
    std::vector<Probe> p;
    for (int sub = 0; sub < 3; ++sub)
        p.push_back({sub == 0 ? "Semi Solid 1021" : sub == 1 ? "Semi Solid 1021 SubType 1" : "Semi Solid 1021 SubType 2",
                     "MapObject", {{"Type", 1021}, {"X", 6}, {"Y", row}, {"Width", 4}, {"SubType", sub}}, 6, row, 4});
    p.push_back({"Island 1013", "MapObject", {{"Type", 1013}, {"X", 6}, {"Y", row}, {"Width", 4}}, 6, row, 4});
    for (int sub = 0; sub < 2; ++sub)
        p.push_back({sub == 0 ? "Mushroom Island 1019" : "Mushroom Island 1019 SubType 1", "MapObject",
                     {{"Type", 1019}, {"X", 6}, {"Y", row}, {"Width", 4}, {"SubType", sub}}, 6, row, 4});
    p.push_back({"River Bridge 1016", "MapObject", {{"Type", 1016}, {"X", 6}, {"Y", row}, {"Width", 4}}, 6, row, 4});
    p.push_back({"Solid 1027", "MapObject", {{"Type", 1027}, {"X", 6}, {"Y", row}, {"Width", 4}, {"Height", 2}}, 6, row, 4});
    p.push_back({"Lift 6003", "EventObject", {{"Type", 6003}, {"X", 6 * T}, {"Y", row * T}, {"Length", 4}}, 6, row, 4});
    p.push_back({"Sky Lift 6010", "EventObject", {{"Type", 6010}, {"X", 6 * T}, {"Y", row * T}, {"Length", 4}}, 6, row, 4});
    return p;
}

std::vector<uint32_t> grab(SDL_Renderer* r, SDL_Texture* target, LevelViewer& v) {
    std::vector<uint32_t> px(static_cast<size_t>(W) * H);
    SDL_SetRenderTarget(r, target);
    SDL_RenderSetScale(r, 1, 1);
    v.render(1.0);
    SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, px.data(), W * 4);
    SDL_SetRenderTarget(r, nullptr);
    return px;
}

void savePng(const std::vector<uint32_t>& px, const fs::path& p) {
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormatFrom(const_cast<uint32_t*>(px.data()), W, H, 32, W * 4, SDL_PIXELFORMAT_ARGB8888);
    fs::create_directories(p.parent_path());
    IMG_SavePNG(s, p.string().c_str());
    SDL_FreeSurface(s);
}

std::string safe(std::string s) {
    for (char& c : s)
        if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_')) c = '_';
    return s;
}
}  // namespace

int main(int argc, char** argv) {
    std::vector<std::string> dirs;
    std::string report, only, shots;
    bool doLevels = true, doThemes = true;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--only" && i + 1 < argc) only = argv[++i];
        else if (a == "--no-levels") doLevels = false;
        else if (a == "--no-themes") doThemes = false;
        else if (a == "--shots" && i + 1 < argc) shots = argv[++i];
        else if (report.empty()) report = a;
        else dirs.push_back(a);
    }
    if (report.empty() || dirs.empty()) { std::printf("usage: mvr_semisolid_audit <report.md> <data folder>... [--only <style>] [--shots <dir>]\n"); return 2; }
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("semisolid audit", 0, 0, W, H, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, W, H);

    LevelViewer v(r, dirs);
    v.setPlaying(false);
    const StyleCatalog& cat = v.catalog();
    struct Miss { std::string style, theme, object; int changed, area; };
    std::vector<Miss> misses;
    std::map<std::string, int> perObject;
    int themes = 0, checks = 0;
    for (const std::string& style : cat.styles()) {
        if (!doThemes || (!only.empty() && style != only)) continue;
        for (const std::string& theme : cat.themes(style)) {
            ++themes;
            v.newLevel("Semisolid audit");
            json& raw = v.levelData();
            raw["GameTheme"] = style;
            raw["Theme"] = theme;
            raw["MapObject"] = json::array({{{"Type", 1003}, {"X", 2}, {"Y", v.level().heightTiles - 4}}});  // start, far left
            raw.erase("Enemy");
            v.applySettings();
            const int top = v.level().heightTiles - 3;
            v.setCamera(0, 1e9);
            const double camY = v.cameraY();
            const std::vector<uint32_t> before = grab(r, target, v);
            for (const Probe& p : probes(top)) {
                ++checks;
                json& data = v.levelData();
                json saved = data;
                data[p.group].push_back(p.object);
                v.applySettings();  // full set-up: lifts are spawned there, not by objectsChanged()
                v.setCamera(0, 1e9);
                const std::vector<uint32_t> after = grab(r, target, v);
                // The top row's cells on screen.
                const int y0 = std::max(0, static_cast<int>(p.ty * T - camY)), y1 = std::min(H, y0 + T);
                const int x0 = p.tx * T, x1 = std::min(W, x0 + p.w * T);
                int changed = 0;
                for (int y = y0; y < y1; ++y)
                    for (int x = x0; x < x1; ++x) changed += before[static_cast<size_t>(y) * W + x] != after[static_cast<size_t>(y) * W + x];
                const int area = (x1 - x0) * (y1 - y0);
                // Invisible = under 16 pixels changed (outline-only themes such as MarioArcade Dark draw a lift as a
                // thin white outline, about 44 pixels: that is drawn).
                if (changed < 16) {
                    misses.push_back({style, theme, p.name, changed, area});
                    ++perObject[p.name];
                    if (!shots.empty()) {
                        const fs::path base = fs::path(shots) / safe(style) / (safe(theme) + "__" + safe(p.name));
                        savePng(before, base.string() + "_before.png");
                        savePng(after, base.string() + "_after.png");
                    }
                }
                data = saved;
                v.applySettings();
            }
        }
        std::printf("%s done (%zu invisible so far)\n", style.c_str(), misses.size());
    }

    // Real levels: one-way cells with no picture.
    struct LevelMiss { std::string level, style, theme; size_t cells; int tile; };
    std::vector<LevelMiss> levelMisses;
    std::map<std::string, int> perTheme;
    size_t levelsRun = 0;
    if (doLevels)
        for (size_t i = 0; i < v.levelCount(); ++i) {
            v.openLevel(i);
            ++levelsRun;
            const auto cells = v.invisibleOneWayCells();
            if (cells.empty()) continue;
            const LevelViewer::ThemeReport rep = v.themeReport();
            if (!only.empty() && rep.style != only) continue;
            levelMisses.push_back({v.levelLabel(i), rep.style, rep.theme, cells.size(), cells.front()[2]});
            ++perTheme[rep.style + " / " + rep.theme];
        }

    std::ofstream out(report);
    out << "# Semisolid audit\n\nEvery one-way / tile-placing platform object (Semi Solid 1021 with SubType 0-2, Island 1013, "
           "Mushroom Island 1019, River Bridge 1016, Solid 1027, Lift 6003, Sky Lift 6010) in every style x theme: the "
           "sample stage is drawn without and with the object and its top row must change pixels. Tool: "
           "`tests/semisolid_audit.cpp` (`build\\mvr_semisolid_audit docs\\semisolid_audit.md <data folders>`).\n\n";
    out << themes << " themes x " << checks / std::max(1, themes) << " objects = " << checks << " checks; invisible: "
        << misses.size() << ".\n\n";
    if (!misses.empty()) {
        out << "| object | themes where it is invisible |\n|---|---|\n";
        for (const auto& [name, n] : perObject) out << "| " << name << " | " << n << " |\n";
        out << "\n| style | theme | object | top-row pixels changed |\n|---|---|---|---|\n";
        for (const Miss& m : misses) out << "| " << m.style << " | " << m.theme << " | " << m.object << " | " << m.changed << " / " << m.area << " |\n";
    }
    if (doLevels) {
        out << "\n## Real levels\n\n" << levelsRun << " levels; " << levelMisses.size()
            << " have one-way cells (semisolid tiles or platform tops) whose tile has no picture in the theme's tile sheet.\n";
        if (!levelMisses.empty()) {
            out << "\n| style / theme | levels |\n|---|---|\n";
            for (const auto& [k, n] : perTheme) out << "| " << k << " | " << n << " |\n";
            out << "\n| level | style / theme | cells | first tile |\n|---|---|---|---|\n";
            for (const LevelMiss& m : levelMisses)
                out << "| " << m.level << " | " << m.style << " / " << m.theme << " | " << m.cells << " | " << m.tile << " |\n";
        }
    }
    std::printf("%d themes, %d checks, %zu invisible; %zu levels, %zu with invisible one-way cells\n", themes, checks,
                misses.size(), levelsRun, levelMisses.size());
    SDL_DestroyTexture(target);
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    IMG_Quit();
    SDL_Quit();
    return misses.empty() && levelMisses.empty() ? 0 : 1;
}
