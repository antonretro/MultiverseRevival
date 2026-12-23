// Palette round trip (GitHub #69): every object the editor offers is placed with the editor's own brush, saved, reopened and played.
// Per palette entry, on a fresh level: (1) placing it changes the level; (2) the saved file opens; (3) what was opened is what was
// saved, key for key; (4) it plays for five seconds with Mario walking into it, both ways, small and with a power-up; (5) playing
// did not change the design. A crash shows as the last "at" line, so nothing is skipped quietly.
//   build/mvr_palette_roundtrip_tests <data folder>... [--style SMB] [--every]      (--every: also print the entries that pass)
#include <SDL.h>
#include <SDL_image.h>
#include <cstdio>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>
#include "game/editor/Editor.h"
#include "game/editor/Palette.h"
#include "game/states/LevelViewer.h"

using namespace mvr;
namespace fs = std::filesystem;
using J = nlohmann::json;

namespace {
// The first place two documents differ, as "Key/3/Sub: a -> b" ("" = the same).
std::string firstDiff(const J& a, const J& b) {
    const J d = J::diff(a, b);
    if (d.empty()) return "";
    const J& f = d[0];
    std::string s = f.value("op", std::string()) + " " + f.value("path", std::string());
    if (f.contains("value")) s += " = " + f["value"].dump().substr(0, 80);
    return s + (d.size() > 1 ? " (+" + std::to_string(d.size() - 1) + " more)" : "");
}
}  // namespace

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    std::vector<std::string> dirs;
    std::string style = "SMB";
    bool every = false;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--style" && i + 1 < argc) style = argv[++i];
        else if (a == "--every") every = true;
        else dirs.push_back(a);
    }
    if (dirs.empty()) { std::printf("usage: mvr_palette_roundtrip_tests <data folder>... [--style SMB] [--every]\n"); return 2; }
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("palette round trip", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    SDL_RenderSetLogicalSize(r, 416, 240);
    const fs::path saveDir = fs::temp_directory_path() / ("mvr_palette_roundtrip_" + style);
    std::error_code ec;
    fs::create_directories(saveDir, ec);
    LevelViewer v(r, dirs, true);
    v.openStyleSample(style);
    TextureCache tex(r);
    const std::string sprites = (fs::path(dirs.size() > 1 ? dirs[1] : dirs[0]) / "Resources" / "Sprite").string();
    tex.setSearchPaths({sprites});
    UiSkin skin = UiSkin::load(tex, sprites);
    Editor ed(r, v, skin, saveDir.string());
    int placed = 0, passed = 0, failed = 0, notOffered = 0, notPlaced = 0;
    std::vector<std::string> skippedNames;
    auto fail = [&](const PaletteEntry& e, const std::string& why) { ++failed; std::printf("FAIL %s %d %s: %s\n", style.c_str(), e.type, e.name, why.c_str()); };
    for (const PaletteTab& tab : paletteTabs())
        for (const PalettePanel& panel : tab.panels)
            for (const PaletteButton& button : panel.buttons)
                for (const PaletteEntry& e : button.variants) {
                    if (e.type >= 60000 || (e.type == 3068 && !*e.tpl)) continue;  // editor tools, and the tile that opens the enemy maker
                    if (!v.styleRules().allows(e.type)) { ++notOffered; continue; }   // the style does not have it: not in its palette
                    std::printf("at %d %s\r", e.type, e.name);
                    v.newLevel("Palette check");
                    ed.open();
                    const J before = v.documentForSave();
                    ed.armTypeForTests(e.type);
                    const bool ok = ed.placeForTests(9 * 16 + 8, 11 * 16 + 8);
                    J doc = v.documentForSave();
                    if (!ok || doc == before) { ++notPlaced; skippedNames.push_back(std::to_string(e.type) + " " + e.name); continue; }
                    ++placed;
                    if (!ed.saveAsForTests("check")) { fail(e, "did not save"); continue; }
                    doc = v.documentForSave();  // the save adds the creator
                    const std::string file = v.currentFile();
                    if (!v.openLevel(v.addLevelFile(file))) { fail(e, "the saved file does not open: " + v.loadError()); continue; }
                    std::string d = firstDiff(doc, v.documentForSave());
                    if (!d.empty()) { fail(e, "changed by save + reopen: " + d); continue; }
                    const J opened = v.documentForSave();
                    for (int run = 0; run < 3; ++run) {
                        v.startPlaytest(run == 1 ? 14 * 16.0f : 5 * 16.0f, 12 * 16.0f);
                        v.setPowerState(run == 2, run == 2 ? 1 : 0);
                        for (int t = 0; t < 300; ++t) {
                            PlayerInput in;
                            in.right = run != 1;
                            in.left = run == 1;
                            in.run = run == 2;
                            in.jump = t % 70 > 45;
                            in.down = t % 100 > 92;
                            v.setTestInput(in);
                            v.tick();
                            v.takeEvent();
                            if (t % 60 == 0) v.render(1.0);
                        }
                        v.stopPlaytest();
                    }
                    d = firstDiff(opened, v.documentForSave());
                    if (!d.empty()) { fail(e, "changed by playing: " + d); continue; }
                    ++passed;
                    if (every) std::printf("ok   %d %s\n", e.type, e.name);
                }
    std::printf("%-40s\n%s: %d placed, %d saved + reopened + played unchanged, %d failed, %d the brush did not place, %d not in this style\n", "", style.c_str(),
                placed, passed, failed, notPlaced, notOffered);
    for (const std::string& s : skippedNames) std::printf("  not placed: %s\n", s.c_str());
    if (failed == 0) std::printf("all passed\n");
    std::fflush(stdout);
    std::_Exit(failed == 0 && placed > 0 ? 0 : 1);
}
