// SML2Color is retired: the SML2DX pack is THE Super Mario Land 2 DX style (Anthony, 2026-11-30).
//  - a level whose GameTheme is "SML2Color" loads as SML2DX when SML2Color is not installed;
//  - the style list shows no SML2Color; SML2DX is in it; SML2DX has its SML2 HUD look (its editor name is in EditorTheme.cpp);
//  - where SML2Color IS installed it stays itself (no surprise redirect).
// Uses small fake folders in the temp directory; no game data needed. Exit code 0 = all passed.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <thread>
#include "engine/assets/StyleCatalog.h"
#include "game/editor/PreviewHashes.h"
#include "game/states/LevelViewer.h"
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
    // Hero lists (pack.json "Characters"; Anthony: SMB1 Reimagined is Mario only): its pack.json lives off git, so the default is coded.
    put(root / "Packs" / "SMB1 Reimagined" / "ThemeSettings.json", R"({"DefaultTheme":"Overworld"})");
    put(root / "Packs" / "SMB1 Reimagined" / "pack.json", R"({"style":"SMB1 Reimagined","name":"Super Mario Bros. 1 Reimagined"})");
    put(root / "Packs" / "DuoPack" / "ThemeSettings.json", R"({"DefaultTheme":"Overworld"})");
    put(root / "Packs" / "DuoPack" / "pack.json", R"({"style":"DuoPack","Characters":["Mario","Luigi"]})");
    StyleCatalog::addPackDir((root / "Packs").string());
    StyleCatalog cat;
    cat.setDataDirs({(root / "Data").string()});
    {
        const StyleCatalog::PackInfo* r1 = StyleCatalog::packFor("SMB1 Reimagined");
        check(r1 && r1->characters == std::vector<std::string>{"Mario"}, "SMB1 Reimagined (no Characters key): Mario only");
        const StyleCatalog::PackInfo* duo = StyleCatalog::packFor("DuoPack");
        check(duo && duo->characters == std::vector<std::string>{"Mario", "Luigi"}, "a pack.json Characters list is read");
        const StyleCatalog::PackInfo* dx = StyleCatalog::packFor("SML2DX");
        check(dx && dx->characters.empty(), "a pack without the key keeps the usual roster");
    }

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

    // b6-themespeed review: a new catalog (every LevelViewer makes one) with the same folders does not rebuild the pack
    // list, so a PackInfo pointer taken before stays valid.
    const StyleCatalog::PackInfo* pack = StyleCatalog::packFor("SML2DX");
    check(pack != nullptr, "the SML2DX pack is found");
    StyleCatalog again;
    again.setDataDirs({(root / "Data").string()});
    again.setDataDirs({(root / "Data").string()});
    check(StyleCatalog::packFor("SML2DX") == pack, "setDataDirs with the same folders keeps the pack list (same PackInfo)");
    check(again.dataDirs() == cat.dataDirs(), "...and the new catalog still gets the game folders");

    // N-33 (TV box): a pack that arrives while the game runs is listed after rescan() (the same folders, read again).
    put(root / "Packs" / "LatePack" / "ThemeSettings.json", R"({"DefaultTheme":"Overworld"})");
    put(root / "Packs" / "LatePack" / "pack.json", R"({"style":"LatePack","name":"Late Pack"})");
    const bool notYet = !has(again.styles(), "LatePack");
    again.rescan();
    check(notYet && has(again.styles(), "LatePack") && StyleCatalog::packFor("LatePack") != nullptr,
          "a pack mounted while running is listed after rescan() (N-33)");
    check(again.dataDirs() == cat.dataDirs() && has(again.styles(), "SML2DX"), "...and the rest stays (game folders, other packs)");
    pack = StyleCatalog::packFor("SML2DX");  // rescan() rebuilt the pack list: PackInfo pointers from before it are stale

    // The theme picker's fingerprint worker gets plain copies of each style's folders, worked out on this thread.
    {
        const std::vector<std::string> roots{(root / "Data").string()};
        PreviewHashes ph;
        ph.start(roots, {"SML2DX", "SMB"});
        const std::vector<std::string> packDirs = ph.queuedFolders("SML2DX");
        check(packDirs.size() == 1 && pack && packDirs[0] == pack->folder, "the worker gets the pack's folder as a string");
        check(ph.queuedFolders("SMB") == PreviewHashes::folders(roots, "SMB"), "...and the official style's folders");
        ph.want("SML2DX");
        std::string h;
        for (int i = 0; i < 500 && !ph.ready("SML2DX", h); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(10));
        check(!h.empty() && h == PreviewHashes::compute(roots, "SML2DX"), "the worker's fingerprint matches the main-thread one");
    }
    check(LevelViewer::parkedTextureLimit(true) == 0, "a preview-only viewer keeps no other style's textures");
#if !defined(__3DS__) && !defined(__WII__) && !defined(__WIIU__) && !defined(__ANDROID__)
    check(LevelViewer::parkedTextureLimit(false) == 2, "desktop keeps two");
#endif
    fs::remove_all(root);
    std::printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
