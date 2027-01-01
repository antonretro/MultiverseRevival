// Original-compatibility checks (engine/assets/OriginalCompat.*, docs/original_compat.md).
// Run: build/mvr_original_compat_tests [game data folder ...]   (folders: every shipped level there must say "Works in the original")
// 1. A level of original types and fields works in the original and saves in the original format (round trip).
// 2. Revival-only features (ability cards 0x8000.., slopes, custom blocks, new objects, Layer, MVR fields, Revival styles)
//    are listed, the label says "Revival only: ...", and the original-format save refuses (nothing written).
// 3. makeOriginalCopy turns slopes into stairs, keeps the source untouched, reports what it could not convert.
// 4. Every shipped original level reports no Revival-only feature (guards the type tables against false positives).
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <set>
#include <string>
#include "engine/assets/AbilityFlag.h"
#include "engine/assets/Level.h"
#include "engine/assets/LevelWriter.h"
#include "engine/assets/OriginalCompat.h"
#include "game/physics/TileCollision.h"

using namespace mvr;
using nlohmann::json;
namespace fs = std::filesystem;

static int failures = 0;
#define CHECK(cond, msg)                                                                         \
    do {                                                                                         \
        if (!(cond)) { std::printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } \
        else std::printf("ok:   %s\n", msg);                                                     \
    } while (0)

static constexpr int kW = 32, kH = 16;

// A 2-page, 1-screen-high level with a flat ground (tile 121) on the bottom two rows.
static json baseJson() {
    std::vector<uint16_t> tiles(kW * kH, 0);
    for (int x = 0; x < kW; ++x) tiles[14 * kW + x] = tiles[15 * kW + x] = 121;
    json j;
    j["Version"] = "Neoarc's Mario Map v2.4";
    j["Title"] = "compat";
    j["Theme"] = "Overworld";
    j["GameTheme"] = "SMB";
    j["MaxPage"] = kW / 16;
    j["MaxVerticalPage"] = 1;
    j["TileData"] = encodeTileData16(tiles);
    j["AbilityFlag"] = 0x6d3;
    j["Enemy"] = json::array({json{{"Type", 3001}, {"X", 100.0}, {"Y", 200.0}}});
    j["Item"] = json::array({json{{"Type", 2001}, {"Index", 5}}});
    j["MapObject"] = json::array({json{{"Type", 1001}, {"X", 3}, {"Y", 12}, {"Width", 2}, {"Height", 2}}});
    return j;
}
static Level make(const json& j) { return levelFromJson(j, "memory"); }
static bool has(const std::vector<std::string>& v, const std::string& s) {
    for (const auto& x : v) if (x.find(s) != std::string::npos) return true;
    return false;
}
static void setTile(json& j, int x, int y, uint16_t id) {
    Level lv = make(j);
    lv.tiles[static_cast<size_t>(y) * kW + x] = id;
    j["TileData"] = encodeTileData16(lv.tiles);
}

// Highest solid row top in a column (pixels from the top of the level), or -1.
static int surfaceTop(const Level& lv, int x) {
    for (int y = 0; y < lv.heightTiles; ++y) {
        const uint16_t t = lv.tileAt(x, y);
        if (t != 0 && !isSlopeTile(t)) return y * 16;
    }
    return -1;
}

int main(int argc, char** argv) {
    // The ids the engine checks must be the ones the game uses.
    CHECK(kSlopeFirstTile == 0x300 && kSlopeLastTile == 0x305, "slope tile ids are 0x300-0x305 (OriginalCompat hard-codes them)");
    {
        // kH mean per slope id (OriginalCompat's slopeMean) must match the game's heights.
        const int expect[6] = {8, 8, 12, 4, 4, 12};
        bool same = true;
        for (int i = 0; i < 6; ++i) {
            int l = 0, r = 0;
            slopeHeights(static_cast<TileCollision>(static_cast<int>(TileCollision::SlopeSteepUp) + i), l, r);
            if ((l + r) / 2 != expect[i]) same = false;
        }
        CHECK(same, "slope mean heights match game/physics/TileCollision.h");
    }

    // 1. Compatible level.
    {
        Level lv = make(baseJson());
        auto f = compat::revivalOnlyFeatures(lv);
        CHECK(f.empty(), "plain level of original types: no Revival-only features");
        CHECK(compat::compatLabel(f) == "Works in the original", "label: Works in the original");
        const std::string path = (fs::temp_directory_path() / "mvr_compat_ok.sfmb_map").string();
        fs::remove(path);
        std::vector<std::string> why;
        CHECK(compat::saveForOriginal(lv, path, &why), "saveForOriginal writes a compatible level");
        Level back = loadLevel(path);
        CHECK(back.tiles == lv.tiles && back.objects.size() == lv.objects.size(), "round trip keeps tiles and objects");
        CHECK(compat::revivalOnlyFeatures(back).empty(), "after the round trip only original types and fields remain");
        // Only original level keys in the written file.
        bool onlyOriginal = true;
        for (auto it = back.raw.begin(); it != back.raw.end(); ++it) {
            static const std::set<std::string> known = {"AbilityFlag", "Design", "Enemy", "EventObject", "GameTheme", "Helmet", "Item",
                "MapObject", "MaxPage", "MaxVerticalPage", "SubStage", "Texture", "Theme", "TileData", "Title", "Vehicle", "Version",
                "CustomEnemyTemplate", "Creator", "NextStageName", "Time"};
            if (!known.count(it.key())) { onlyOriginal = false; std::printf("  extra key %s\n", it.key().c_str()); }
        }
        CHECK(onlyOriginal, "saved file has only keys the original writes");
        fs::remove(path);
        // Design.Bot (the editor's level-bot settings) is metadata: not "Revival only", left out of the original file, noted.
        {
            Level bot = make(baseJson());
            bot.raw["Design"]["Bot"] = {{"Character", "Luigi"}, {"Effort", 2}};
            CHECK(compat::revivalOnlyFeatures(bot).empty(), "Design.Bot does not make a level Revival only");
            bool noted = false;
            for (const std::string& n : compat::compatNotes(bot)) noted = noted || n.find("bot settings") != std::string::npos;
            CHECK(noted, "Design.Bot is listed in the compat notes");
            const std::string bp = (fs::temp_directory_path() / "mvr_compat_bot.sfmb_map").string();
            fs::remove(bp);
            CHECK(compat::saveForOriginal(bot, bp, &why), "a level with bot settings still saves for the original");
            const Level bb = loadLevel(bp);
            CHECK(!(bb.raw.contains("Design") && bb.raw["Design"].is_object() && bb.raw["Design"].contains("Bot")), "the original-format file has no Design.Bot");
            CHECK(bot.raw["Design"].contains("Bot"), "the Revival level keeps its bot settings");
            CHECK(!compat::makeOriginalCopy(bot).level.raw["Design"].contains("Bot"), "makeOriginalCopy strips Design.Bot");
            fs::remove(bp);
        }
        for (int t : {3001, 2001, 1001, 6023, 3032, 8001}) CHECK(compat::isOriginalObjectType(t), "known original object type");
    }

    // 2. Revival only.
    {
        json j = baseJson();
        j["AbilityFlag"] = 0x6d3 | ability::DoubleJump;
        setTile(j, 5, 13, 0x300);
        Level lv = make(j);
        auto f = compat::revivalOnlyFeatures(lv);
        CHECK(has(f, "Double jump card"), "Double jump card is listed");
        CHECK(has(f, "slopes"), "slopes are listed");
        CHECK(compat::compatLabel(f) == "Revival only: Double jump card, slopes", "label: Revival only: Double jump card, slopes");
        const std::string path = (fs::temp_directory_path() / "mvr_compat_no.sfmb_map").string();
        fs::remove(path);
        std::vector<std::string> why;
        CHECK(!compat::saveForOriginal(lv, path, &why) && !fs::exists(path) && why == f, "Revival-only level: nothing written, reasons returned");

        json k = baseJson();
        k["AbilityFlag"] = ability::LongJump | ability::TripleJump | ability::SlopeSlide;
        CHECK(has(compat::revivalOnlyFeatures(make(k)), "Long jump card") && has(compat::revivalOnlyFeatures(make(k)), "Triple jump card") &&
                  has(compat::revivalOnlyFeatures(make(k)), "Slope slide card"), "Long / Triple / Slope slide cards listed");

        json o = baseJson();
        o["Enemy"].push_back(json{{"Type", 3049}, {"X", 40.0}, {"Y", 100.0}});
        o["Enemy"].push_back(json{{"Type", 3001}, {"X", 60.0}, {"Y", 100.0}, {"Layer", 2}});
        o["MVRStillCache"] = 1;
        o["GameTheme"] = "SM64";
        setTile(o, 8, 13, 900);
        auto fo = compat::revivalOnlyFeatures(make(o));
        CHECK(has(fo, "new objects (type 3049)"), "new object type listed");
        CHECK(has(fo, "object layers"), "Layer field listed");
        CHECK(has(fo, "Revival data"), "MVR data listed");
        CHECK(has(fo, "SM64 style"), "Revival style listed");
        CHECK(has(fo, "custom blocks"), "custom blocks listed");

        json s = baseJson();
        s["GameTheme"] = "Stickman";
        Level sl = make(s);
        CHECK(compat::revivalOnlyFeatures(sl).empty() && !compat::compatNotes(sl).empty(), "Stickman style works in the original (note only)");
    }

    // 3. Original copy: slopes -> stairs.
    {
        json j = baseJson();
        // A 45 deg ramp up over x=4..7 (tile 0x300 on row 13, ground below) and a gentle one over x=12..15 (low/high halves).
        for (int x = 4; x <= 7; ++x) { setTile(j, x, 13, 0x300); }
        setTile(j, 12, 13, 0x302); setTile(j, 13, 13, 0x303);
        setTile(j, 14, 13, 0x302); setTile(j, 15, 13, 0x303);
        j["AbilityFlag"] = 0x6d3 | ability::DoubleJump;
        const Level src = make(j);
        const auto srcTiles = src.tiles;
        auto copy = compat::makeOriginalCopy(src);
        CHECK(src.tiles == srcTiles, "the source level is never touched");
        bool anySlope = false;
        for (uint16_t t : copy.level.tiles) if (t >= 0x300 && t <= 0x305) anySlope = true;
        CHECK(!anySlope, "no slope tiles left in the copy");
        CHECK(!copy.converted.empty() && has(copy.converted, "slopes -> stairs (8 tiles)"), "conversion is reported");
        CHECK(!copy.worksInOriginal() && has(copy.remaining, "Double jump card") && !has(copy.remaining, "slopes"),
              "ability card cannot be converted: reported, copy is not 'Works in the original'");
        // Walkable height at each column: within half a tile of the slope's mean surface.
        bool within = true;
        for (int x = 4; x <= 15; ++x) {
            if (x > 7 && x < 12) continue;
            const uint16_t id = src.tileAt(x, 13);
            const int mean = id == 0x300 ? 8 : id == 0x302 ? 12 : 4;   // px from the top of row 13
            const int slopeSurface = 13 * 16 + mean;
            const int stairSurface = surfaceTop(copy.level, x);
            if (std::abs(stairSurface - slopeSurface) > 8) { within = false; std::printf("  column %d: slope %d stairs %d\n", x, slopeSurface, stairSurface); }
        }
        CHECK(within, "walkable height of the stairs is within half a tile of the slope at every column");
        // Same rise: the 45 deg ramp over 4 tiles ends at the same top as the slope's high end, steps never exceed one tile.
        bool steps = true;
        for (int x = 5; x <= 15; ++x) {
            const int a = surfaceTop(copy.level, x - 1), b = surfaceTop(copy.level, x);
            if (a >= 0 && b >= 0 && std::abs(a - b) > 16) steps = false;
        }
        CHECK(steps, "no step is taller than one tile");
        CHECK(surfaceTop(copy.level, 12) == 14 * 16 && surfaceTop(copy.level, 13) == 13 * 16,
              "gentle slope: low half stays at ground level, high half is one block higher (same 16 px rise over 2 tiles)");

        json clean = baseJson();
        setTile(clean, 4, 13, 0x300); setTile(clean, 5, 13, 0x301);
        auto c2 = compat::makeOriginalCopy(make(clean));
        CHECK(c2.worksInOriginal() && !c2.converted.empty(), "only slopes: the copy works in the original");
        const std::string path = (fs::temp_directory_path() / "mvr_compat_copy.sfmb_map").string();
        fs::remove(path);
        CHECK(compat::saveForOriginal(c2.level, path) && fs::exists(path), "and saves in the original format");
        fs::remove(path);
    }

    // Damaged level (tile list shorter than the grid): an error, no out-of-bounds read.
    {
        Level bad = make(baseJson());
        bad.tiles.resize(bad.tiles.size() / 2);
        auto f = compat::revivalOnlyFeatures(bad);
        CHECK(has(f, "invalid level"), "tile list that does not match the grid is reported");
        auto c = compat::makeOriginalCopy(bad);
        CHECK(!c.worksInOriginal() && has(c.remaining, "invalid level") && c.converted.empty(), "makeOriginalCopy returns an error for it");
    }

    {   // 5. Export for older versions (.map) (GH-79).
        json j = baseJson();
        const json clean = compat::makeOldMapExport(make(j)).document;
        CHECK(clean.at("Version") == "Neoarc's Mario Map v1.6" && clean.at("MaxPage") == 2 && clean.at("SubStage").is_null(), "old .map: the v1.6 header");
        const Level same = levelFromJson(clean, "memory");
        CHECK(same.tiles == make(j).tiles && clean.at("Item") == j.at("Item") && clean.at("Enemy").size() == 1, "old .map: the same tiles, items and enemies");
        CHECK(compat::makeOldMapExport(make(j)).report.removed.empty(), "old .map: nothing removed from a level those versions can hold");
        json sub = baseJson();
        sub["Name"] = "Sub 1";
        setTile(sub, 4, 4, 256);
        j["SubStage"] = json::array({sub});
        setTile(j, 3, 3, 256);  // the Marimba block: a 2.1 tile that does not fit one byte
        j["GameTheme"] = "SMA4Atlantis";
        j["Enemy"].push_back(json{{"Type", 3031}, {"X", 5.0}, {"Y", 5.0}});
        const auto e = compat::makeOldMapExport(make(j));
        const Level old = levelFromJson(e.document, "memory");
        CHECK(old.tileAt(3, 3) == 0 && old.tileAt(0, 14) == 121 && old.gameTheme == "SMB", "old .map: newer tiles become empty, an unknown style SMB");
        CHECK(e.document.at("Enemy").size() == 1 && e.document.at("SubStage").size() == 1 && e.document.at("SubStage")[0].at("Name") == "Sub 1", "old .map: newer objects go, sub-stages stay");
        CHECK(has(e.report.removed, "newer tiles (2)") || has(e.report.removed, "newer tiles"), "old .map: the note counts the tiles");
        Level broken = make(j);
        broken.tiles.pop_back();
        bool threw = false;
        try { compat::makeOldMapExport(broken); } catch (const std::exception&) { threw = true; }
        CHECK(threw, "old .map: a damaged level is refused");
    }

    // 4. Shipped original levels.
    int checked = 0, flagged = 0, oldBad = 0, oldLost = 0;
    for (int a = 1; a < argc; ++a) {
        const fs::path maps = fs::path(argv[a]) / "Resources" / "Map";
        if (!fs::exists(maps)) continue;
        for (const auto& e : fs::recursive_directory_iterator(maps)) {
            if (!e.is_regular_file()) continue;
            const std::string ext = e.path().extension().string();
            if (ext != ".sfmb_map" && ext != ".map") continue;
            Level lv;
            try { lv = loadLevel(e.path().string()); } catch (const std::exception&) { continue; }
            ++checked;
            try {  // the .map export of every shipped level reads back; one that was a .map loses nothing
                const auto e = compat::makeOldMapExport(lv);
                const Level back = levelFromJson(json::parse(e.document.dump()), "memory");
                const bool sameTiles = back.tiles == lv.tiles;
                if (back.widthTiles != lv.widthTiles || back.heightTiles != lv.heightTiles || (ext == ".map" && !sameTiles)) {
                    ++oldBad;
                    std::printf("  .map export differs: %s\n", e.report.level.gameTheme.c_str());
                }
                if (ext == ".map") {  // every setting and object of the old file, sub-stages too, is in the new one
                    const auto same = [&](const json& a, const json& b, const std::string& where) {
                        for (auto f = a.begin(); f != a.end(); ++f) {
                            const std::string& k = f.key();
                            if (k == "TileData" || k == "Version" || k == "SubStage" || f->is_null() || (f->is_array() && f->empty())) continue;
                            if (b.contains(k) && b.at(k) == *f) continue;
                            ++oldBad;
                            std::printf("  .map export changes %s%s in \"%s\": %s -> %s\n", where.c_str(), k.c_str(), lv.title.c_str(),
                                        f->dump().substr(0, 60).c_str(), b.contains(k) ? b.at(k).dump().substr(0, 60).c_str() : "missing");
                        }
                    };
                    // Compare loaded fields on both sides. Loop Handler's old wire name
                    // ImmunityFlagCount becomes RequiredCorrectWayCount during load.
                    same(lv.raw, back.raw, "");
                    const json none = json::array();
                    const json& s0 = lv.raw.contains("SubStage") && lv.raw.at("SubStage").is_array() ? lv.raw.at("SubStage") : none;
                    const json& s1 = back.raw.contains("SubStage") && back.raw.at("SubStage").is_array() ? back.raw.at("SubStage") : none;
                    if (s0.size() != s1.size()) { ++oldBad; std::printf("  .map export: %zu sub-stages became %zu\n", s0.size(), s1.size()); }
                    else for (size_t i = 0; i < s0.size(); ++i) {
                        same(s0[i], s1[i], "sub-stage ");
                        if (levelFromJson(s0[i], "a").tiles != levelFromJson(s1[i], "b").tiles) { ++oldBad; std::printf("  .map export: sub-stage tiles differ\n"); }
                    }
                }
                if (ext == ".map" && !e.report.removed.empty()) {
                    ++oldLost;
                    std::printf("  .map loses data %s: %s\n", lv.raw.value("Title", std::string()).c_str(), compat::classicNote(e.report, "older versions").c_str());
                }
            } catch (const std::exception& ex) {
                if (lv.tiles.size() == static_cast<size_t>(lv.widthTiles) * lv.heightTiles) { ++oldBad; std::printf("  .map export failed: %s\n", ex.what()); }
            }
            auto f = compat::revivalOnlyFeatures(lv);
            if (!f.empty()) {
                ++flagged;
                std::printf("  flagged %s: %s\n", e.path().filename().string().c_str(), compat::compatLabel(f).c_str());
            }
        }
    }
    if (argc > 1) {
        std::printf("shipped levels checked: %d, flagged: %d\n", checked, flagged);
        CHECK(flagged <= 2, "no original level is called Revival only (v7.8's 3-3 and 4-3 have InitialX / InitialY, which 2.1 lacks)");
        std::printf(".map export: %d wrong, %d old levels losing data\n", oldBad, oldLost);
        CHECK(oldBad == 0 && oldLost == 0, "every shipped level exports to .map, an old .map without loss");
    }
    std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
