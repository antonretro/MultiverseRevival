// SML2Color is retired: the SML2DX pack is THE Super Mario Land 2 DX style (Anthony, 2026-11-30).
//  - a level whose GameTheme is "SML2Color" loads as SML2DX when SML2Color is not installed;
//  - the style list shows no SML2Color; SML2DX is in it; SML2DX has its SML2 HUD look (its editor name is in EditorTheme.cpp);
//  - where SML2Color IS installed it stays itself (no surprise redirect).
// Uses small fake folders in the temp directory; no game data needed. Exit code 0 = all passed.
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include "engine/assets/StyleCatalog.h"
#include "game/ui/StyleHud.h"

using namespace mvr;
namespace fs = std::filesystem;

static int fails = 0;
static void check(bool ok, const char* what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++fails;
}
static void put(const fs::path& p, const char* text) {
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary) << text;
}
static bool has(const std::vector<std::string>& v, const char* n) { return std::find(v.begin(), v.end(), n) != v.end(); }

int main() {
    const fs::path root = fs::temp_directory_path() / "mvr_sml2dx_alias_test";
    fs::remove_all(root);
    // A data folder with only SMB, and a Styles folder holding the SML2DX pack.
    put(root / "Data" / "Resources" / "GameThemes" / "SMB" / "ThemeSettings.json", R"({"DefaultTheme":"Overworld"})");
    put(root / "Packs" / "SML2DX" / "ThemeSettings.json", R"({"DefaultTheme":"Overworld"})");
    put(root / "Packs" / "SML2DX" / "pack.json", R"({"style":"SML2DX","name":"Super Mario Land 2 DX","author":"test"})");
    StyleCatalog::addPackDir((root / "Packs").string());
    StyleCatalog cat;
    cat.setDataDirs({(root / "Data").string()});

    check(cat.canonical("SML2Color", "Overworld").style == "SML2DX", "a level saved with SML2Color opens as SML2DX");
    check(cat.canonical("sml2color", "").style == "SML2DX", "...whatever the letter case");
    check(cat.canonical("SML2DX", "Overworld").style == "SML2DX", "SML2DX stays SML2DX");
    const std::vector<std::string> styles = cat.styles();
    check(!has(styles, "SML2Color"), "the style list shows no SML2Color");
    check(has(styles, "SML2DX"), "the style list shows SML2DX");
    check(StyleHud::lookFor("SML2DX") == HudLook::SML2, "SML2DX draws the SML2 HUD");

    // SML2Color installed (an old play copy): nothing is redirected.
    put(root / "Data" / "Resources" / "GameThemes" / "SML2Color" / "ThemeSettings.json", R"({"DefaultTheme":"Overworld"})");
    StyleCatalog withOld;
    withOld.setDataDirs({(root / "Data").string()});
    check(withOld.canonical("SML2Color", "Overworld").style == "SML2Color", "an installed SML2Color is left alone");
    fs::remove_all(root);
    std::printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
