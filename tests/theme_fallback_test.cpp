// Theme fallbacks (StyleCatalog::fallbackTheme, data/ours/theme_fallbacks.json) and the no-art hide rule.
// Run: build/mvr_theme_fallback_tests <game data folder>... (run from the repo root: reads data/ours/theme_fallbacks.json)
//   1. A level's theme survives style switches: Autumn in SMW, then a style without Autumn (shows a theme it has), then
//      back: Autumn again; the level's own Theme value never changes.
//   2. A style with ONE theme (made on the fly in a temp folder) opens every level of the data folders.
//   3. Objects a style has no art for are left out while it is open, and come back in the saved level.
#include <SDL.h>
#include <SDL_image.h>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include "engine/assets/StyleCatalog.h"
#include "game/states/LevelViewer.h"

namespace fs = std::filesystem;
using namespace mvr;

static int failures = 0;
#define CHECK(cond, what)                                                                    \
    do {                                                                                     \
        if (cond) std::printf("ok:   %s\n", std::string(what).c_str());                      \
        else { std::printf("FAIL: %s (%s:%d)\n", std::string(what).c_str(), __FILE__, __LINE__); ++failures; } \
    } while (0)

int main(int argc, char** argv) {
    if (argc < 2) { std::printf("usage: mvr_theme_fallback_tests <data folder>...\n"); return 2; }
    std::vector<std::string> dirs(argv + 1, argv + argc);
    // A one-theme style in a temp data folder, listed last.
    const fs::path solo = fs::temp_directory_path() / "mvr_theme_fallback_solo";
    fs::remove_all(solo);
    fs::create_directories(solo / "Resources" / "GameThemes" / "SoloTest" / "Sprite");
    std::ofstream(solo / "Resources" / "GameThemes" / "SoloTest" / "ThemeSettings.json")
        << R"({"ThemeVersion": 2, "BaseTheme": "SMB", "UnsupportedTypes": "2025,2040,2047", "GameThemeDefinitions": {"ThemeDefinition": [{"Name": "Castle"}]}})";
    dirs.push_back(solo.string());

    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("theme fallback test", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    {
        LevelViewer v(r, dirs);
        const StyleCatalog& cat = v.catalog();
        auto has = [&](const std::string& style, const std::string& theme) {
            for (const auto& t : cat.themes(style)) if (t == theme) return true;
            return false;
        };

        // 0. N-31: the missing-pack prompt asks about a sub-area's missing style (5-3 [300]: SMB1E main, SMBLL sub-area).
        CHECK(cat.promptStyle({"SMB"}, dirs) == "SMB", "prompt style: an SMB level asks about SMB");
        CHECK(cat.promptStyle({"SMB", "NoSuchStyleN31"}, dirs) == "NoSuchStyleN31", "prompt style: a missing sub-area style is asked about");
        CHECK(cat.promptStyle({}, dirs) == "SMB", "prompt style: no styles -> SMB");
        if (StyleCatalog::styleFolders(dirs, "SMBLL").empty())
            CHECK(cat.promptStyle({"SMB1E", "SMBLL"}, dirs) == "SMBLL", "prompt style: SMB1E main (rides on SMB), SMBLL sub-area missing -> SMBLL");
        else
            CHECK(cat.promptStyle({"SMB1E", "SMBLL"}, dirs) == "SMB1E", "prompt style: both installed -> the main style");

        // 1. Autumn across styles.
        CHECK(has("SMW", "Autumn"), "SMW has Autumn");
        CHECK(cat.real("SMW", "Autumn").theme == "Autumn", "SMW draws Autumn");
        std::string without;
        for (const auto& s : cat.styles()) if (!has(s, "Autumn") && s != "SoloTest") { without = s; break; }
        CHECK(!without.empty(), "a style without Autumn: " + without);
        const std::string fb = cat.real(without, "Autumn").theme;
        CHECK(has(without, fb) || has(cat.real(without, "Autumn").style, fb), without + " shows a theme it has for Autumn: " + fb);
        v.newLevel("fallback");
        v.levelData()["GameTheme"] = "SMW";
        v.levelData()["Theme"] = "Autumn";
        v.applySettings();
        CHECK(v.themeReport().theme == "Autumn", "level in SMW: Autumn");
        v.levelData()["GameTheme"] = without;
        v.applySettings();
        CHECK(v.levelData().value("Theme", std::string()) == "Autumn", "switching to " + without + " keeps the level's Theme = Autumn");
        CHECK(v.themeReport().theme == fb, "and draws " + fb);
        const std::string back = has("SMB3", "Autumn") ? "SMB3" : "SMW";
        v.levelData()["GameTheme"] = back;
        v.applySettings();
        CHECK(v.themeReport().theme == "Autumn", "back to " + back + ": Autumn again");
        // A custom (style-only) theme: NSMB's ToadHouse1 elsewhere is the other style's default theme, and comes back.
        if (has("NSMB", "ToadHouse1") && !has("SMB3", "ToadHouse1")) {
            v.levelData()["GameTheme"] = "NSMB";
            v.levelData()["Theme"] = "ToadHouse1";
            v.applySettings();
            CHECK(v.themeReport().theme == "ToadHouse1", "NSMB: ToadHouse1");
            v.levelData()["GameTheme"] = "SMB3";
            v.applySettings();
            const std::string def = cat.settings("SMB3").defaultTheme();
            CHECK(v.themeReport().theme == def, "SMB3 shows its default theme " + def + " for the custom ToadHouse1");
            CHECK(v.levelData().value("Theme", std::string()) == "ToadHouse1", "the level still says ToadHouse1");
            v.levelData()["GameTheme"] = "NSMB";
            v.applySettings();
            CHECK(v.themeReport().theme == "ToadHouse1", "back to NSMB: ToadHouse1 again");
        }

        // 2. The one-theme style.
        CHECK(cat.themes("SoloTest").size() == 1, "SoloTest lists one theme");
        CHECK(cat.real("SoloTest", "Autumn").theme == "Castle", "SoloTest draws its only theme for Autumn");
        size_t opened = 0, errors = 0;
        for (size_t i = 0; i < v.levelCount(); ++i) {
            v.openLevel(i);
            // CandyNights/PlaceError is a valid level whose title is literally ERROR.
            if (v.loadFailed()) {
                ++errors;
                std::printf("  failed in original style: %s\n", v.levelLabel(i).c_str());
                continue;
            }
            v.levelData()["GameTheme"] = "SoloTest";
            v.applySettings();
            ++opened;
            if (v.loadFailed()) {
                ++errors;
                std::printf("  error: %s: %s\n", v.levelLabel(i).c_str(), v.status().c_str());
            }
        }
        CHECK(opened > 0 && errors == 0, "every level (" + std::to_string(opened) + ") opens in the one-theme style");

        // 2b. Placed items follow the style's UnsupportedTypes too (Anthony 2026-12-24): the heart and the poison mushroom are gone in
        // SoloTest, the mushroom and the door key (needed to finish) stay, and SMB shows all four again. The file keeps every one.
        v.newLevel("items");
        v.levelData()["GameTheme"] = "SMB";
        v.applySettings();
        const int none = v.freeItemsInPlay();
        nlohmann::json placed = nlohmann::json::array();
        for (int t : {2040, 2047, 2002, 2025}) placed.push_back({{"Index", 40 + static_cast<int>(placed.size()) * 3}, {"Type", t}});
        for (const auto& [style, shown] : std::vector<std::pair<std::string, int>>{{"SMB", 4}, {"SoloTest", 2}, {"SMB", 4}}) {
            v.levelData()["Item"] = v.levelData().value("Item", nlohmann::json::array()).size() == 4 ? v.levelData()["Item"] : placed;
            v.levelData()["GameTheme"] = style;
            v.applySettings();
            v.startPlaytest();
            CHECK(v.freeItemsInPlay() - none == shown, style + " shows " + std::to_string(shown) + " of the 4 placed items (" + std::to_string(v.freeItemsInPlay() - none) + ")");
            v.stopPlaytest();
            CHECK(v.levelData()["Item"].size() == 4, "...and the level still holds all four");
        }

        // 3. Hidden objects are kept: an object a style has no art for (if any) placed, hidden, saved back.
        if (const auto table = StyleRules::noArtPictures(); !table.empty()) {
            // The first style that still has no art for an object (entries whose art was added since are in the style again;
            // SM64, the first choice, has them all now, which had quietly skipped this part).
            std::string bare;
            int type = 0;
            std::vector<std::string> names = {"SM64"};
            for (const auto& [name, entries] : table) names.push_back(name);
            for (const std::string& name : names) {
                if (type != 0 || !table.count(name) || cat.missing(name)) continue;
                v.newLevel("probe");
                v.levelData()["GameTheme"] = name;
                v.applySettings();
                const std::set<int> hiddenNow = v.noArtTypes();
                for (const auto& [t, pictures] : table.at(name)) if (hiddenNow.count(t)) { type = t; bare = name; break; }
            }
            std::printf(type == 0 ? "skip: every installed style has art for every object now (nothing to hide)\n" : "hidden: object %d in %s\n", type, bare.c_str());
            v.newLevel("hide");
            v.levelData()["GameTheme"] = "SMB";
            v.levelData()["Enemy"] = nlohmann::json::array({{{"Type", type}, {"X", 200}, {"Y", 192}}});
            v.levelData()["MapObject"] = nlohmann::json::array({{{"Type", type}, {"X", 12}, {"Y", 11}}});
            v.applySettings();
            v.levelData()["GameTheme"] = bare;
            v.applySettings();
            if (type != 0 && v.noArtTypes().count(type)) {
                CHECK(v.hiddenObjectCount() == 2, "the style leaves out the objects it has no art for");
                v.startPlaytest();
                for (int k = 0; k < 10; ++k) v.tick();
                bool spawned = false;
                for (const auto& e : v.enemies()) spawned |= e.type() == type;
                v.stopPlaytest();
                CHECK(!spawned, "and does not spawn them in play");
                const fs::path out = fs::temp_directory_path() / "mvr_theme_fallback_hidden.sfmb_map";
                v.saveLevelAs(out.string());
                v.levelData()["GameTheme"] = "SMB";
                v.applySettings();
                CHECK(v.hiddenObjectCount() == 0, "back in SMB they are in the level again");
                const auto snap = v.snapshot();
                size_t n = 0;
                for (const char* g : {"Enemy", "MapObject"})
                    if (snap.raw.contains(g)) for (const auto& o : snap.raw[g]) n += o.value("Type", 0) == type;
                CHECK(n == 2, "and the level holds both");
                // The hidden list belongs to the open stage: it never moves into a sub-stage or the next level.
                auto count = [&](const nlohmann::json& raw) {
                    size_t c = 0;
                    for (const char* g : {"Enemy", "MapObject"})
                        if (raw.contains(g) && raw[g].is_array()) for (const auto& o : raw[g]) c += o.value("Type", 0) == type;
                    return c;
                };
                v.levelData()["GameTheme"] = bare;
                v.applySettings();
                v.switchStage(1);
                CHECK(count(v.snapshot().raw) == 0, "hidden objects of the main stage do not move into a sub-stage");
                v.switchStage(0);
                CHECK(count(v.snapshot().raw) == 2, "and the main stage still holds both");
                v.beginPreview();
                v.openStyleSample("SMB", "Overworld");
                CHECK(count(v.snapshot().raw) == 0, "nor into a theme preview");
                v.endPreview();
                CHECK(count(v.snapshot().raw) == 2, "and they are back after the preview");
                v.newLevel("next");
                CHECK(count(v.snapshot().raw) == 0, "nor into the next level");
            }
        }
    }
    fs::remove_all(solo);
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    IMG_Quit();
    SDL_Quit();
    std::printf(failures ? "%d check(s) FAILED\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
