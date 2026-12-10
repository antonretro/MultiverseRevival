// Fill styles (ANTHONY_BUGS #147, Anthony: "Construct SMW should basically fill in for anything that Super Mario World
// doesn't have"): StyleCatalog::fillChain / borrowedFiles and the vfs redirects they make, on small fake folders in the temp
// directory; no game data needed. Exit code 0 = all passed.
//  - SMW's own files always win; a file SMW has in none of its folders comes from Construct SMW, before the default;
//  - whole sheets only: no .sprite for a picture SMW owns, no themed picture over a sheet whose layout differs;
//  - a byte copy of SMB's shared picture is left to the default;
//  - pack.json "fillsFor" extends the chain (cycle-safe); a fill style that is not installed is skipped.
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include "engine/assets/StyleCatalog.h"
#include "engine/platform/Vfs.h"

using namespace mvr;
namespace fs = std::filesystem;

static int fails = 0;
static void check(bool ok, const char* what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++fails;
}
static void put(const fs::path& p, const std::string& text) {
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary) << text;
}
static std::string text(const fs::path& p) {
    std::string s;
    return vfs::readText(p, s) ? s : std::string("<missing>");
}
static bool borrowed(const std::string& style, const std::string& file, const std::string& from) {
    const auto& v = StyleCatalog::borrowedFiles(style);
    return std::any_of(v.begin(), v.end(), [&](const StyleCatalog::Borrowed& b) { return b.file == file && b.from == from; });
}
static bool listed(const fs::path& dir, const std::string& name) {
    for (const vfs::Entry& e : vfs::list(dir)) if (e.path().filename().string() == name) return true;
    return false;
}

int main(int argc, char** argv) {
    // --list <data folder>...: print what each style borrows on a real install (for the commit message / report).
    if (argc > 2 && std::string(argv[1]) == "--list") {
        StyleCatalog cat;
        cat.setDataDirs(std::vector<std::string>(argv + 2, argv + argc));
        for (const std::string& style : cat.styles()) {
            const auto& v = StyleCatalog::borrowedFiles(style);
            if (v.empty()) continue;
            std::printf("%s borrows %zu files:\n", style.c_str(), v.size());
            for (const auto& b : v) std::printf("  %s  (from %s)\n", b.file.c_str(), b.from.c_str());
        }
        return 0;
    }
    const fs::path root = fs::temp_directory_path() / "mvr_style_fill_test";
    fs::remove_all(root);
    const fs::path main = root / "Data" / "Demo 2.1", old = root / "Data" / "v7.8", packs = root / "Data" / "Styles";
    const std::string settings = R"({"ThemeVersion":2,"DefaultTheme":"Overworld","GameThemeDefinitions":{"ThemeDefinition":[{"Name":"Overworld"}]}})";
    put(main / "Resources" / "GameThemes" / "SMB" / "ThemeSettings.json", settings);
    put(main / "Resources" / "Sprite" / "Liquid.png", "smb water");  // the Demo 2.1 default
    const fs::path smw = old / "Resources" / "GameThemes" / "SMW", smwSprite = smw / "Sprite";
    put(smw / "ThemeSettings.json", settings);
    put(smwSprite / "Enemy.png", "smw enemy");
    put(smwSprite / "Enemy.sprite", "smw enemy layout");
    put(smwSprite / "Font.png", "smw font");
    put(smwSprite / "MapObject.png", "smw mapobject");
    put(smwSprite / "MapObject.sprite", "shared layout");
    const fs::path cs = packs / "Construct SMW" / "Sprite";
    put(packs / "Construct SMW" / "ThemeSettings.json", settings);
    put(cs / "Enemy.png", "construct enemy");               // SMW has it: never replaced
    put(cs / "Crate.png", "construct crate");               // SMW lacks it: borrowed
    put(cs / "Font.sprite", "construct font layout");       // SMW's Font.png has another layout: not borrowed
    put(cs / "EnemyCastle.png", "construct enemy castle");  // themed picture of SMW's Enemy sheet, layouts differ: no
    put(cs / "Enemy.sprite", "construct enemy layout");
    put(cs / "MapObjectCastle.png", "construct mo castle"); // themed picture, same MapObject layout: borrowed
    put(cs / "MapObject.sprite", "shared layout");
    put(cs / "LayerSnow.png", "construct snow");            // a whole new sheet: both files borrowed
    put(cs / "LayerSnow.sprite", "construct snow layout");
    put(cs / "Liquid.png", "smb water");                    // a byte copy of SMB's shared picture: left to the default
    // Two more fill packs through pack.json "fillsFor", naming each other (a cycle).
    put(packs / "Fill B" / "ThemeSettings.json", settings);
    put(packs / "Fill B" / "pack.json", R"({"style":"Fill B","fillsFor":["Construct SMW","Fill C"]})");
    put(packs / "Fill B" / "Sprite" / "Crate.png", "fill b crate");  // Construct SMW comes first
    put(packs / "Fill B" / "Sprite" / "Cloud.png", "fill b cloud");
    put(packs / "Fill C" / "ThemeSettings.json", settings);
    put(packs / "Fill C" / "pack.json", R"({"style":"Fill C","fillsFor":["Fill B"]})");
    put(packs / "Fill C" / "Sprite" / "Bush.png", "fill c bush");

    StyleCatalog cat;
    cat.setDataDirs({main.string(), old.string()});
    const std::vector<std::string> chain = StyleCatalog::fillChain("SMW");
    check(chain == std::vector<std::string>({"Construct SMW", "Fill B", "Fill C"}), "SMW's chain: Construct SMW, then the fillsFor packs (cycle-safe)");
    check(StyleCatalog::fillChain("SMB").empty(), "a style without fills has an empty chain");
    check(text(smwSprite / "Enemy.png") == "smw enemy", "SMW's own Enemy.png wins over Construct's");
    check(!borrowed("SMW", "Sprite/Enemy.png", "Construct SMW"), "  and is not listed as borrowed");
    check(text(smwSprite / "Crate.png") == "construct crate", "Crate.png (SMW lacks it) comes from Construct SMW, before Fill B");
    check(borrowed("SMW", "Sprite/Crate.png", "Construct SMW"), "  listed as borrowed from Construct SMW");
    check(listed(smwSprite, "Crate.png"), "  and listed in SMW's Sprite folder (hasPicture / texture lookups see it)");
    check(!vfs::exists(smwSprite / "Font.sprite"), "Font.sprite not borrowed: SMW's own Font.png has another layout");
    check(!vfs::exists(smwSprite / "EnemyCastle.png"), "EnemyCastle.png not borrowed: Construct's Enemy layout differs from SMW's");
    check(text(smwSprite / "MapObjectCastle.png") == "construct mo castle", "MapObjectCastle.png borrowed: same MapObject layout");
    check(text(smwSprite / "LayerSnow.png") == "construct snow" && text(smwSprite / "LayerSnow.sprite") == "construct snow layout",
          "LayerSnow.png + .sprite borrowed as a whole sheet");
    check(!vfs::exists(smwSprite / "Liquid.png"), "Liquid.png (SMB's shared picture copied in) is left to the default");
    check(text(smwSprite / "Cloud.png") == "fill b cloud" && borrowed("SMW", "Sprite/Cloud.png", "Fill B"), "Cloud.png from Fill B");
    check(text(smwSprite / "Bush.png") == "fill c bush" && borrowed("SMW", "Sprite/Bush.png", "Fill C"), "Bush.png from Fill C");
    check(StyleCatalog::borrowedFiles("SMW").size() == 6, "6 SMW files borrowed (Crate, MapObjectCastle, LayerSnow x2, Cloud, Bush)");
    check(cat.hasPicture("SMW", "Crate"), "hasPicture sees a borrowed picture");

    // Without the fill packs (not installed): nothing is borrowed, the redirects are gone.
    fs::remove_all(packs / "Construct SMW");
    fs::remove_all(packs / "Fill B");
    fs::remove_all(packs / "Fill C");
    StyleCatalog cat2;
    cat2.setDataDirs({old.string(), main.string()});
    check(StyleCatalog::fillChain("SMW").empty(), "fill style not installed: empty chain");
    check(StyleCatalog::borrowedFiles("SMW").empty() && !vfs::exists(smwSprite / "Crate.png"), "  nothing borrowed, old redirects dropped");
    check(text(smwSprite / "Enemy.png") == "smw enemy", "  SMW's own files unchanged");

    fs::remove_all(root);
    std::printf("%s (%d failed)\n", fails ? "FAILED" : "all passed", fails);
    return fails ? 1 : 0;
}
