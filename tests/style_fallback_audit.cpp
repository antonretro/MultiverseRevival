// Style fallback audit: which palette objects draw with ANOTHER style's art in each style.
// For every style (its first theme) and every placeable palette object, the object is placed alone on a sample stage,
// drawn in the editor view and after a short play, and every picture it added to the frame is traced to its file
// (engine/render TextureCache: textureSource + the draw log). A picture is the style's own when it comes from
// StyleCatalog::familyDirs (the style's folders, E add-ons merged into it, its BaseTheme's, SMB's shared folder for SMB
// and BaseTheme-SMB styles) or from our own Ours folder. Anything else is a fallback (e.g. SMB's shared enemies in SM64).
// Run: build/mvr_style_fallback_audit <report.md> <game data folder>... [--only <style>] [--table <out.cpp>]
//   Exit 1 when a style still draws a fallback for an object it allows (StyleRules::allows): hidden objects are fine.
//   --table writes game/states/StyleUnsupported.cpp: per style and object, the borrowed pictures (StyleRules::addNoArt
//   hides the object while one of them is missing from the style, so adding the art brings it back).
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
#include "game/states/StyleRules.h"

namespace fs = std::filesystem;
using namespace mvr;

namespace {
// Never hidden, even without art: a level needs them to start, be finished or be traversed (pipes, goals, doors,
// checkpoints, keys, warps). They keep their borrowed art and are listed as "kept".
const std::set<int> kEssential = {1001, 1006, 1009, 1010, 2024, 2025, 6001, 6002, 6006, 6016, 6018, 6021, 6023, 6028, 6029, 6056};
std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    std::replace(s.begin(), s.end(), '\\', '/');
    return s;
}
bool under(const std::string& path, const std::vector<std::string>& dirs) {
    const std::string p = lower(path);
    for (const auto& d : dirs) {
        std::string l = lower(d);
        if (!l.empty() && l.back() != '/') l += '/';
        if (p.rfind(l, 0) == 0) return true;
    }
    return false;
}
std::set<SDL_Texture*> frame(SDL_Renderer* r, SDL_Texture* target, LevelViewer& v) {
    std::set<SDL_Texture*> log;
    setDrawLog(&log);
    SDL_SetRenderTarget(r, target);
    v.render(1.0);
    SDL_SetRenderTarget(r, nullptr);
    setDrawLog(nullptr);
    return log;
}
// ".../GameThemes/SMB3/Sprite/E_Bobomb.png" -> "SMB3: E_Bobomb.png"; shared Resources/Sprite -> "shared: Enemy.png".
std::string shortSource(const std::string& path) {
    const fs::path p(path);
    const std::string folder = p.parent_path().filename().string();
    const std::string up = p.parent_path().parent_path().filename().string();
    return (folder == "Sprite" && up != "Resources" ? up : std::string("shared")) + ": " + p.filename().string();
}
}  // namespace

int main(int argc, char** argv) {
    std::vector<std::string> dirs;
    std::string report, only, table;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--only" && i + 1 < argc) only = argv[++i];
        else if (a == "--table" && i + 1 < argc) table = argv[++i];
        else if (report.empty()) report = a;
        else dirs.push_back(a);
    }
    if (report.empty() || dirs.empty()) { std::printf("usage: mvr_style_fallback_audit <report.md> <data folder>... [--only <style>] [--table <out.cpp>]\n"); return 2; }
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("style fallback audit", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 416, 240);

    std::vector<int> types;
    for (const auto& tab : paletteTabs())
        for (const auto& panel : tab.panels)
            for (const auto& button : panel.buttons)
                for (const auto& var : button.variants)
                    if (var.type >= 1000 && var.type < 60000 && var.type != 1003 && std::find(types.begin(), types.end(), var.type) == types.end())
                        types.push_back(var.type);

    LevelViewer v(r, dirs);
    v.setHideNoArt(false);  // measure what every object would draw; "still shown" comes from StyleRules::allows
    const StyleCatalog& cat = v.catalog();

    struct Hit { int type; std::string source; bool allowed; std::vector<std::string> pictures; bool essential = false; };
    std::map<std::string, std::vector<Hit>> hits;  // style -> fallbacks
    std::map<std::string, int> allowedCount;
    int stillDrawn = 0;
    for (const std::string& style : cat.styles()) {
        if (!only.empty() && style != only) continue;
        const std::vector<std::string> own = cat.familyDirs(style);
        const std::vector<std::string> themes = cat.themes(style);
        const std::string theme = themes.empty() ? std::string() : themes.front();
        int n = 0;
        for (const int t : types) {
            v.newLevel("Style fallback audit");
            v.levelData()["GameTheme"] = style;
            v.levelData()["Theme"] = theme;
            v.applySettings();
            v.setCamera(0, 1e9);
            std::set<SDL_Texture*> base0 = frame(r, target, v);
            v.startPlaytest();  // the baseline includes the play view (Mario)
            for (int k = 0; k < 30; ++k) v.tick();
            v.setCamera(0, 1e9);
            for (SDL_Texture* tex : frame(r, target, v)) base0.insert(tex);
            v.stopPlaytest();
            const int feet = (v.level().heightTiles - 3) * Level::kTileSize;
            v.addObject(groupName(groupOfType(t)), t, 200, groupOfType(t) == ObjectGroup::MapObject ? feet - 16 : feet);
            v.objectsChanged();
            v.setCamera(0, 1e9);
            std::set<SDL_Texture*> seen = frame(r, target, v);
            v.startPlaytest();
            for (int k = 0; k < 30; ++k) v.tick();
            v.setCamera(0, 1e9);
            for (SDL_Texture* tex : frame(r, target, v)) seen.insert(tex);
            v.stopPlaytest();
            std::string foreign;
            std::vector<std::string> pictures;
            for (SDL_Texture* tex : seen) {
                if (base0.count(tex)) continue;
                const std::string src = textureSource(tex);
                if (src.empty() || under(src, own) || lower(src).find("/ours/") != std::string::npos) continue;
                // Shared non-style pictures: editor markers (Design*), the player and costumes.
                const std::string stemL = lower(fs::path(src).stem().string());
                if (stemL.rfind("design", 0) == 0 || stemL.rfind("mario", 0) == 0 || stemL.rfind("luigi", 0) == 0 ||
                    stemL.rfind("costume", 0) == 0)
                    continue;
                if (foreign.empty()) foreign = shortSource(src);
                // The picture's name without its theme suffix (EnemyOverworld -> Enemy): any theme's copy counts.
                std::string stem = fs::path(src).stem().string();
                for (const std::string& th : {theme, std::string("Overworld")})
                    if (!th.empty() && stem.size() > th.size() && lower(stem).compare(stem.size() - th.size(), th.size(), lower(th)) == 0) {
                        stem.resize(stem.size() - th.size());
                        break;
                    }
                if (std::find(pictures.begin(), pictures.end(), stem) == pictures.end()) pictures.push_back(stem);
            }
            const bool essential = kEssential.count(t) > 0;
            const bool allowed = v.styleRules().allows(t);
            if (!foreign.empty()) {
                hits[style].push_back({t, foreign, allowed, pictures, essential});
                if (allowed && !essential) { ++stillDrawn; ++n; }
            }
        }
        allowedCount[style] = n;
        std::printf("%-12s %3zu fallbacks (%d still allowed)\n", style.c_str(), hits[style].size(), n);
        std::fflush(stdout);
    }

    std::ofstream out(report);
    out << "# Style fallbacks\n\nObjects that draw with another style's art. Super Mario Maker rule: an object a style has "
           "no art for is not in that style - hidden from the palette and left out in play, but kept in the level file, "
           "so it comes back in a style that has it, and as soon as the style gets the missing picture. Tool: "
           "`tests/style_fallback_audit.cpp` (`build\\mvr_style_fallback_audit docs\\style_fallbacks.md <data folders> "
           "--table game/states/StyleUnsupported.cpp`).\n\n";
    out << "| style | objects with another style's art | still shown |\n|---|---|---|\n";
    size_t total = 0;
    for (const auto& [style, list] : hits) { out << "| " << style << " | " << list.size() << " | " << allowedCount[style] << " |\n"; total += list.size(); }
    out << "\nTotal: " << total << " (style, object) pairs; still shown with another style's art: " << stillDrawn << ".\n";
    for (const auto& [style, list] : hits) {
        if (list.empty()) continue;
        out << "\n## " << style << "\n\n| type | object | art it would borrow | choice |\n|---|---|---|---|\n";
        for (const Hit& h : list) {
            const auto* e = paletteEntry(h.type);
            out << "| " << h.type << " | " << (e ? e->name : "?") << " | " << h.source << " | "
                << (h.essential ? "kept (a level needs it to be finished)" : h.allowed ? "still shown" : "hidden (no art in this style)") << " |\n";
        }
    }
    if (!table.empty()) {
        std::ofstream cpp(table);
        cpp << "// Generated by tests/style_fallback_audit.cpp --table: per style, per object type, the pictures it would borrow\n"
               "// from another style. See StyleRules::addNoArt.\n"
               "#include \"game/states/StyleRules.h\"\n\nnamespace mvr {\n\n"
               "const std::map<std::string, std::map<int, std::vector<std::string>>>& StyleRules::noArtPictures() {\n"
               "    static const std::map<std::string, std::map<int, std::vector<std::string>>> m = {\n";
        for (const auto& [style, list] : hits) {
            if (list.empty()) continue;
            cpp << "        {\"" << style << "\", {";
            bool first = true;
            for (size_t i = 0; i < list.size(); ++i) {
                if (list[i].essential) continue;
                cpp << (first ? "\n            " : ",\n            ") << "{" << list[i].type << ", {";
                first = false;
                for (size_t k = 0; k < list[i].pictures.size(); ++k) cpp << (k ? ", " : "") << "\"" << list[i].pictures[k] << "\"";
                cpp << "}}";
            }
            cpp << "}},\n";
        }
        cpp << "    };\n    return m;\n}\n\n}  // namespace mvr\n";
    }
    // _Exit skips stream destructors, which used to leave short reports empty.
    out.close();
    if (!out) {
        std::fprintf(stderr, "Could not write the style fallback report.\n");
        std::fflush(stderr);
        std::_Exit(2);
    }
    std::printf("total %zu fallbacks, %d still shown\n", total, stillDrawn);
    std::fflush(stdout);
    std::_Exit(stillDrawn ? 1 : 0);
}
