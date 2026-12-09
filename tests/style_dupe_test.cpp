// One picker entry per real style, the best copy drawing it (b6-styledupe; Anthony: "fix all the themes so there are no
// duplicates and we use the best version of everything"). StyleCatalog::winnerOf / twinOf / canonical / themes / real on
// small fake folders in the temp directory; no game data needed. Exit code 0 = all passed.
//  - a "<Style> DEMO2" pack that is a subset of the official style loses: only its themes the style lacks (with a tile of
//    its own, not SMB's copied in) join the entry;
//  - a twin pack that is a superset of the official copies wins: its themes come first and draw from it, the official
//    themes it lacks stay in the entry;
//  - a copy in the main data folder (Demo 2.1) always wins;
//  - levels saving any old name (pack style, pack folder, DEMO2 name) open in the entry and keep their theme.
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include "engine/assets/StyleCatalog.h"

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
static bool has(const std::vector<std::string>& v, const char* n) { return std::find(v.begin(), v.end(), n) != v.end(); }
static std::string defs(std::initializer_list<const char*> names) {
    std::string s = R"({"ThemeVersion":2,"DefaultTheme":"Overworld","GameThemeDefinitions":{"ThemeDefinition":[)";
    bool first = true;
    for (const char* n : names) { s += std::string(first ? "" : ",") + R"({"Name":")" + n + R"("})"; first = false; }
    return s + "]}}";
}

int main() {
    const fs::path root = fs::temp_directory_path() / "mvr_style_dupe_test";
    fs::remove_all(root);
    const fs::path main = root / "Data" / "Demo 2.1", old = root / "Data" / "v7.8", packs = root / "Data" / "Styles";
    auto official = [&](const fs::path& r, const char* style) { return r / "Resources" / "GameThemes" / style; };
    // Main folder: SMB only (with SMB's shared art: TileSky.png is what packs copy in).
    put(official(main, "SMB") / "ThemeSettings.json", defs({"Overworld", "Sky"}));
    put(main / "Resources" / "Sprite" / "TileSky.png", "smb sky picture");
    // v7.8: SMB3 (Overworld, Castle) and SML2 (Overworld, Beehive).
    // SMB3 and its DEMO2 pack play differently (physics, power-ups, run speed) and use different enemy sheet formats.
    std::string smb3Defs = defs({"Overworld", "Castle"});
    smb3Defs.insert(1, R"("PhysicsMode":"SMB3","SupportedPowerUps":"Raccoon","MarioMinimumSpeedForRun":3.11,"EnemySpriteVersion":1,)");
    put(official(old, "SMB3") / "ThemeSettings.json", smb3Defs);
    for (const char* f : {"TileOverworld.png", "TileCastle.png", "Enemy.png", "LuigiMask.png"}) put(official(old, "SMB3") / "Sprite" / f, f);
    // SML2's official gameplay keys differ from the pack's: the pack must play like the official style.
    std::string sml2Defs = defs({"Overworld", "Beehive"});
    sml2Defs.insert(1, R"("PhysicsMode":"","EnemySpriteVersion":1,"UnsupportedTypes":"2042,3064","FullName":"Official SML2",)");
    put(official(old, "SML2") / "ThemeSettings.json", sml2Defs);
    for (const char* f : {"TileOverworld.png", "TileBeehive.png"}) put(official(old, "SML2") / "Sprite" / f, f);
    // "SMB3 DEMO2": a subset (no LuigiMask) with one theme of its own art (Desert) and one slot that is SMB's picture (Sky).
    std::string demoDefs = defs({"Overworld", "Castle", "Desert", "Sky"});
    demoDefs.insert(1, R"("PhysicsMode":"SMW","WallJump":true,"MarioMinimumSpeedForRun":3.5,"EnemySpriteVersion":2,)");
    put(packs / "SMB3 DEMO2" / "ThemeSettings.json", demoDefs);
    for (const char* f : {"TileOverworld.png", "TileCastle.png", "TileDesert.png", "Enemy.png"}) put(packs / "SMB3 DEMO2" / "Sprite" / f, f);
    put(packs / "SMB3 DEMO2" / "Sprite" / "TileSky.png", "smb sky picture");
    // "SML2 Up-To-Date" (style "Super Mario Land 2", listed as a copy of SML2): every SML2 file and theme, and more.
    // It also has "TreeZone4", the old name of Beehive (the Demo's SML2 rename): the same theme, never listed twice.
    std::string utdDefs = defs({"Overworld", "Beehive", "Forest", "TreeZone4"});
    utdDefs.insert(1, R"("PhysicsMode":"SMW","EnemySpriteVersion":2,"UnsupportedTypes":"3049","FullName":"Reconstructed",)");
    put(packs / "SML2 Up-To-Date" / "ThemeSettings.json", utdDefs);
    put(packs / "SML2 Up-To-Date" / "pack.json", R"j({"style":"Super Mario Land 2","name":"SML2 (Up-To-Date)"})j");
    for (const char* f : {"TileOverworld.png", "TileBeehive.png", "TileForest.png", "TileTreeZone4.png", "Hud.png"})
        put(packs / "SML2 Up-To-Date" / "Sprite" / f, f);
    // MegaSMM (official, own Yoshi and Bullet art) and "SMM" (a kPackCopies copy): SMM has every MegaSMM name, but its Yoshi
    // is SMB's shared picture copied in, and its many extra themes are SMB's tiles. It must not win, and add no themes.
    put(main / "Resources" / "Sprite" / "V_Yoshi.png", "smb yoshi");
    for (const char* t : {"Desert", "Forest", "Beach"}) put(main / "Resources" / "Sprite" / (std::string("Tile") + t + ".png"), std::string("smb ") + t);
    put(official(old, "MegaSMM") / "ThemeSettings.json", defs({"Overworld"}));
    put(official(old, "MegaSMM") / "Sprite" / "V_Yoshi.png", "mega yoshi");
    put(official(old, "MegaSMM") / "Sprite" / "Bullet.png", "mega bullet");
    put(packs / "SMM" / "ThemeSettings.json", defs({"Overworld", "Desert", "Forest", "Beach"}));
    put(packs / "SMM" / "Sprite" / "V_Yoshi.png", "smb yoshi");
    put(packs / "SMM" / "Sprite" / "Bullet.png", "mega bullet");
    for (const char* t : {"Desert", "Forest", "Beach"}) put(packs / "SMM" / "Sprite" / (std::string("Tile") + t + ".png"), std::string("smb ") + t);
    put(packs / "SMM" / "Sprite" / "Extra.png", "smm extra");
    // An "SMB DEMO2" pack: SMB is in the main folder, so SMB wins whatever the pack has.
    put(packs / "SMB DEMO2" / "ThemeSettings.json", defs({"Overworld", "Sky", "Snow"}));
    for (const char* f : {"TileOverworld.png", "TileSnow.png", "Extra1.png", "Extra2.png"}) put(packs / "SMB DEMO2" / "Sprite" / f, f);
    // A different pack (own name, own art): listed by itself.
    put(packs / "Candy" / "ThemeSettings.json", defs({"Overworld"}));
    put(packs / "Candy" / "Sprite" / "TileOverworld.png", "candy");

    StyleCatalog cat;
    cat.setDataDirs({main.string(), old.string()});
    const std::vector<std::string> styles = cat.styles();
    check(has(styles, "SMB") && has(styles, "SMB3") && has(styles, "SML2") && has(styles, "Candy") && has(styles, "MegaSMM"),
          "official styles and a custom pack are listed");
    check(!has(styles, "SMB3 DEMO2") && !has(styles, "Super Mario Land 2") && !has(styles, "SMB DEMO2") && !has(styles, "SMM"),
          "copies are not listed beside their style");
    check(styles.size() == 5, "one entry per real style");

    // Review 3: SMB's art copied into a pack does not count. SMM has MegaSMM's names, but its Yoshi is SMB's: MegaSMM wins and
    // keeps its own Yoshi; SMM's themes are SMB tiles, so none join.
    check(cat.winnerOf("MegaSMM") == "MegaSMM", "MegaSMM: a pack whose copy of an official picture is SMB's art does not win");
    check(cat.themes("MegaSMM") == std::vector<std::string>{"Overworld"}, "...and SMM's SMB-tile themes are not added");
    check(cat.familyDirs("MegaSMM").front().find("MegaSMM") != std::string::npos, "...MegaSMM's own Yoshi folder comes first");

    // DEMO2 subset: official wins; its own-art theme joins; SMB's copied picture does not.
    check(cat.winnerOf("SMB3") == "SMB3", "SMB3: the official copy (a superset of the DEMO2 pack) wins");
    const auto smb3 = cat.themes("SMB3");
    check(has(smb3, "Overworld") && has(smb3, "Castle") && has(smb3, "Desert"), "SMB3 lists its themes plus the pack's Desert");
    check(!has(smb3, "Sky"), "...not the pack's Sky slot, which is SMB's picture copied in");
    check(cat.real("SMB3", "Desert").style == "SMB3 DEMO2", "Desert still draws from the pack");
    check(cat.real("SMB3", "Overworld").style == "SMB3", "Overworld draws from the official copy");
    const auto c1 = cat.canonical("SMB3 DEMO2", "Castle");
    check(c1.style == "SMB3" && c1.theme == "Castle", "a level saved as \"SMB3 DEMO2\" opens as SMB3, same theme");
    check(cat.real("SMB3 DEMO2", "Castle").style == "SMB3", "...and draws with the winner");
    check(cat.real("SMB3 DEMO2", "Desert").style == "SMB3 DEMO2", "...except a theme only the pack has");
    check(!cat.pickReason("SMB3").empty(), "the pick has a reason");
    // Review 1: gameplay follows the SAVED name. The same SMB3 DEMO2 level opened under both names, as LevelViewer does it:
    // the drawing folder's settings take playStyle's gameplay keys.
    auto played = [&](const std::string& saved, const std::string& theme) {
        const StyleCatalog::Pair c = cat.canonical(saved, theme);
        const std::string drawn = cat.real(c.style, c.theme).style;
        ThemeSettings s = cat.settings(drawn);
        const std::string play = cat.playStyle(saved, c.style, c.theme);
        if (play != drawn) s.takeGameplay(cat.settings(play));
        return std::make_pair(play, s.raw());
    };
    {
        const auto [play, j] = played("SMB3 DEMO2", "Castle");
        check(play == "SMB3 DEMO2", "a level saved as \"SMB3 DEMO2\" plays with the pack's settings");
        check(j.value("PhysicsMode", std::string()) == "SMW" && j.value("WallJump", false) && j.value("MarioMinimumSpeedForRun", 0.0) == 3.5 &&
                  !j.contains("SupportedPowerUps"),
              "...its physics, wall jump and run speed, and no power-up list it never had (drawn by SMB3's folder)");
        check(j.value("EnemySpriteVersion", 0) == 1, "...while the enemy sheet format follows the art that draws it (SMB3's)");
    }
    {
        const auto [play, j] = played("SMB3", "Castle");
        check(play == "SMB3" && j.value("PhysicsMode", std::string()) == "SMB3" && j.value("SupportedPowerUps", std::string()) == "Raccoon" &&
                  !j.contains("WallJump"),
              "the same level saved as \"SMB3\" plays with SMB3's settings");
    }
    {
        const auto [play, j] = played("SMB3 DEMO2", "Desert");
        check(play == "SMB3 DEMO2" && j.value("PhysicsMode", std::string()) == "SMW", "a pack-named level on the pack's own theme: the pack's settings");
    }

    // Superset pack: it wins; the entry keeps the official name; official-only themes stay.
    check(cat.winnerOf("SML2") == "Super Mario Land 2", "SML2: the superset pack wins");
    const auto sml2 = cat.themes("SML2");
    check(sml2.size() == 3 && sml2[0] == "Overworld" && has(sml2, "Beehive") && has(sml2, "Forest"), "SML2 lists the winner's themes once");
    check(cat.real("SML2", "Overworld").style == "Super Mario Land 2", "SML2's Overworld draws from the winning pack");
    check(cat.canonical("Super Mario Land 2", "Forest").style == "SML2", "a level saved with the pack's style opens as SML2");
    check(cat.canonical("SML2 Up-To-Date", "Forest").style == "SML2", "...and one saved with the pack's folder name");
    check(cat.canonical("SML2 Up-To-Date", "Forest").theme == "Forest", "...keeping its theme");
    check(!has(sml2, "TreeZone4") && cat.real("SML2", "Beehive").theme == "Beehive", "the pack's old-name TreeZone4 is not a second Beehive");
    // Review 1: a winning pack lends art only. An "SML2" level drawn by it plays with the official SML2; a level saved with
    // the pack's name plays with the pack's own settings.
    {
        const auto [play, j] = played("SML2", "Overworld");
        check(play == "SML2" && j.value("PhysicsMode", std::string("?")).empty() && j.value("UnsupportedTypes", std::string()) == "2042,3064",
              "an SML2 level drawn by the winning pack plays with the official SML2's physics and unsupported types");
        check(j.value("FullName", std::string()) == "Reconstructed" && j.value("EnemySpriteVersion", 0) == 2,
              "...with the pack's art keys (its enemy sheet format)");
        const auto [play2, j2] = played("Super Mario Land 2", "Overworld");
        check(play2 == "Super Mario Land 2" && j2.value("PhysicsMode", std::string()) == "SMW" && j2.value("UnsupportedTypes", std::string()) == "3049",
              "a level saved as the pack plays with the pack's own settings");
        check(cat.settings("Candy").raw().is_object() && cat.playStyle("Candy", "Candy", "Overworld") == "Candy",
              "a pack that is the only copy keeps its own settings");
    }

    // Main data folder: SMB wins over any pack; the pack's own-art Snow joins.
    check(cat.winnerOf("SMB") == "SMB", "SMB: the main data folder's copy wins");
    check(cat.pickReason("SMB").find("main data folder") != std::string::npos, "...for that reason");
    check(has(cat.themes("SMB"), "Snow") && cat.real("SMB", "Snow").style == "SMB DEMO2", "SMB gets the pack's Snow, drawn from it");
    check(cat.canonical("SMB DEMO2", "Overworld").style == "SMB", "an \"SMB DEMO2\" level opens as SMB");

    // A custom pack is its own style.
    check(cat.twinOf("Candy").empty() && cat.canonical("Candy", "Overworld").style == "Candy", "a custom pack stays its own style");

    // Losing the superset: the official SML2 gains a file the pack lacks -> the official copy wins, the pack's Forest joins.
    put(official(old, "SML2") / "Sprite" / "E_Bowser.png", "bowser");
    StyleCatalog again;
    again.setDataDirs({main.string(), old.string(), root.string()});  // different folders: caches rebuilt
    check(again.winnerOf("SML2") == "SML2", "SML2: a pack missing an official file loses");
    check(has(again.themes("SML2"), "Forest") && again.real("SML2", "Forest").style == "Super Mario Land 2",
          "...and only its theme SML2 lacks joins, drawn from it");
    check(again.real("SML2", "Overworld").style == "SML2", "...the rest draw from the official copy");
    check(!has(again.themes("SML2"), "TreeZone4"), "...but not its TreeZone4 (Beehive's old name, SML2 has Beehive)");

    // Review 6: the main data folder is recognised however its path is written.
    StyleCatalog slash;
    slash.setDataDirs({(main.generic_string() + "/"), old.string()});
    check(slash.pickReason("SMB").find("main data folder") != std::string::npos, "a main folder given with a trailing slash still wins");

    fs::remove_all(root);
    std::printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
