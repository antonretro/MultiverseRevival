// .mmr level format checks (#122, docs/MMR_FORMAT.md, engine/assets/LevelFormat.h).
// Run: build/mvr_levels_mmr_tests [game data folder ...]
// 1. Container: "Multiverse Revival Map|" header, MMR block written and hidden again on load, a round trip keeps every key.
// 2. Every level under each folder's Resources/Map loads the same after an .mmr round trip (and a second save is
//    byte-identical), so nothing in any existing level is lost by the new format.
// 3. Export for classic (2.1): a Revival level (wings on items, slopes, custom blocks, new objects, layers, MVR fields,
//    a Revival style, ability cards, sub-stage too) comes out with each one stripped and named in the note; the file is the
//    original's bJson, opens through the original loader path and reports "Works in the original".
// 4. Every shipped level that works in the original exports for classic with NOTHING changed (diff of the level JSON).
// 5. Files: lists drop a legacy file that has an .mmr twin; new names avoid any kind; level codes and imports land as .mmr;
//    the online store finds an upload made under the old .sfmb_map name.
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include "engine/assets/AbilityFlag.h"
#include "engine/assets/Codec.h"
#include "engine/assets/Level.h"
#include "engine/assets/LevelFormat.h"
#include "engine/assets/LevelWriter.h"
#include "engine/assets/OriginalCompat.h"
#include "game/levels/LevelCode.h"
#include "game/levels/LevelLibrary.h"
#include "game/levels/OnlineLevelStore.h"
#include "game/levels/PlayModes.h"
#include "game/levels/StageRecords.h"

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

static std::vector<uint8_t> readAll(const fs::path& p) { return codec::readFile(p.string()); }
static bool startsWith(const std::vector<uint8_t>& b, const char* s) {
    return b.size() >= std::strlen(s) && std::memcmp(b.data(), s, std::strlen(s)) == 0;
}
static bool has(const std::vector<std::string>& v, const std::string& s) {
    for (const auto& x : v)
        if (x.find(s) != std::string::npos) return true;
    return false;
}

// A Revival level using a bit of everything the original lacks, with a sub-stage that has some too.
static json revivalJson() {
    std::vector<uint16_t> tiles(kW * kH, 0);
    for (int x = 0; x < kW; ++x) tiles[14 * kW + x] = tiles[15 * kW + x] = 121;
    tiles[13 * kW + 4] = 0x300;   // slope
    tiles[13 * kW + 6] = 901;     // custom block
    tiles[13 * kW + 8] = 700;     // a tile id the original does not know
    json j;
    j["Version"] = "Neoarc's Mario Map v2.4";
    j["Title"] = "mmr";
    j["Theme"] = "Overworld";
    j["GameTheme"] = "SM64";
    j["MaxPage"] = kW / 16;
    j["MaxVerticalPage"] = 1;
    j["TileData"] = encodeTileData16(tiles);
    j["AbilityFlag"] = 0x6d3 | ability::DoubleJump;
    j["Enemy"] = json::array({json{{"Type", 3001}, {"X", 100.0}, {"Y", 200.0}, {"Layer", 1}},
                              json{{"Type", 99999}, {"X", 50.0}, {"Y", 200.0}}});
    j["Item"] = json::array({json{{"Type", 2001}, {"Index", 5}, {"Winged", true}}, json{{"Type", 2002}, {"Index", 6}}});
    j["MapObject"] = json::array({json{{"Type", 1001}, {"X", 3}, {"Y", 12}, {"Width", 2}, {"Height", 2}, {"MvrTint", 3}}});
    j["MvrSomething"] = 1;
    j["CostumePool"] = json::array({"Luigi"});
    std::vector<uint16_t> st(kW * kH, 0);
    st[10 * kW + 3] = 0x301;
    json sub = {{"Name", "SubStage1"}, {"Version", "Neoarc's Mario Map v2.4"}, {"MaxPage", kW / 16}, {"MaxVerticalPage", 1},
                {"TileData", encodeTileData16(st)}, {"Item", json::array({json{{"Type", 2001}, {"Index", 1}, {"Winged", true}}})}};
    j["SubStage"] = json::array({sub});
    return j;
}

static void containerChecks(const fs::path& tmp) {
    const Level lv = levelFromJson(revivalJson(), "memory");
    const fs::path mmr = tmp / "rev.mmr";
    saveLevel(lv, mmr.string());
    const auto bytes = readAll(mmr);
    CHECK(startsWith(bytes, "Multiverse Revival Map|"), ".mmr starts with its own header");
    CHECK(levelfile::isMmrBytes(bytes), "isMmrBytes knows it");
    const json raw = json::from_msgpack(std::vector<uint8_t>(bytes.begin() + 23, bytes.end()));
    CHECK(raw.contains("MMR") && raw["MMR"].value("Format", 0) == levelfile::kMmrFormat, "the MMR block carries Format 1");
    const Level back = loadLevel(mmr.string());
    CHECK(!back.raw.contains("MMR"), "the MMR block is hidden from the level on load");
    CHECK(back.tiles == lv.tiles, ".mmr round trip keeps the tiles");
    CHECK(levelToJson(back) == levelToJson(lv), ".mmr round trip keeps every key (wings, MVR fields, sub-stages...)");
    CHECK(compat::revivalOnlyFeatures(back) == compat::revivalOnlyFeatures(lv), "Revival-only features survive the .mmr");
    CHECK(has(compat::revivalOnlyFeatures(lv), "wings on items"), "wings on items count as Revival only");
    saveLevel(back, (tmp / "rev2.mmr").string());
    CHECK(readAll(tmp / "rev2.mmr") == bytes, "saving it again gives the same bytes");
    CHECK(levelBytesReadable(bytes.data(), bytes.size()), "the save check (levelBytesReadable) accepts .mmr");
    // The same level JSON saved as .sfmb_map is plain bJson with no MMR block.
    saveLevel(lv, (tmp / "rev.sfmb_map").string());
    CHECK(startsWith(readAll(tmp / "rev.sfmb_map"), "Neoarc's bJson v0.1|"), "saveLevel to .sfmb_map still writes bJson");
    // A future Format still loads (forward compatible: the data is plain level JSON).
    json fut = levelToJson(lv);
    std::vector<uint8_t> f = encodeMmr(fut);
    json inner = json::from_msgpack(std::vector<uint8_t>(f.begin() + 23, f.end()));
    inner["MMR"]["Format"] = 99;
    std::vector<uint8_t> f2(levelfile::kMmrMagic, levelfile::kMmrMagic + 23);
    const auto mp = json::to_msgpack(inner);
    f2.insert(f2.end(), mp.begin(), mp.end());
    std::ofstream(tmp / "future.mmr", std::ios::binary).write(reinterpret_cast<const char*>(f2.data()), static_cast<std::streamsize>(f2.size()));
    bool ok = false;
    try { ok = loadLevel((tmp / "future.mmr").string()).tiles == lv.tiles; } catch (...) {}
    CHECK(ok, "an .mmr of a newer Format still loads");
}

static void classicChecks(const fs::path& tmp) {
    const Level lv = levelFromJson(revivalJson(), "memory");
    const fs::path out = tmp / "classic.sfmb_map";
    const compat::ClassicExport e = compat::exportClassic(lv, out.string());
    const std::string note = compat::classicNote(e);
    std::printf("      note: %s\n", note.c_str());
    CHECK(startsWith(readAll(out), "Neoarc's bJson v0.1|"), "classic export is the original's bJson");
    const Level c = loadLevel(out.string());
    CHECK(compat::revivalOnlyFeatures(c).empty(), "the classic file works in the original (no Revival-only feature left)");
    CHECK(has(e.removed, "wings on items (2)"), "note: wings on items, main + sub-stage counted");
    CHECK(has(e.removed, "Double jump card"), "note: the Double jump card");
    CHECK(has(e.removed, "custom blocks"), "note: custom blocks");
    CHECK(has(e.removed, "new tiles"), "note: new tiles");
    CHECK(has(e.removed, "new objects"), "note: new objects");
    CHECK(has(e.removed, "object layers"), "note: object layers");
    CHECK(has(e.removed, "Revival data"), "note: MVR fields / costume pools");
    CHECK(has(e.removed, "SM64 style (now SMB)"), "note: the Revival style falls back to SMB");
    CHECK(has(e.converted, "slopes -> stairs (1 tiles)"), "note: main-stage slopes became stairs");
    CHECK(has(e.converted, "in sub-stages (1 tiles)"), "note: sub-stage slopes became stairs");
    CHECK(note.rfind("Removed for 2.1: ", 0) == 0, "the note starts 'Removed for 2.1:'");
    CHECK(c.raw.value("GameTheme", std::string()) == "SMB", "style is SMB in the classic file");
    CHECK(c.raw["Enemy"].size() == 1 && !c.raw["Enemy"][0].contains("Layer"), "unknown enemy removed, Layer dropped");
    CHECK(c.raw["Item"].size() == 2 && !c.raw["Item"][0].contains("Winged"), "items kept, wings dropped");
    CHECK(!c.raw["MapObject"][0].contains("MvrTint") && !c.raw.contains("MvrSomething") && !c.raw.contains("CostumePool"),
          "MVR fields dropped");
    CHECK((ability::read(c.raw).value_or(-1) & ability::DoubleJump) == 0 && (ability::read(c.raw).value_or(0) & 0x6d3) == 0x6d3,
          "the Double jump bit is cleared, the original's bits stay");
    const json& sub = c.raw["SubStage"][0];
    CHECK(sub.value("Name", std::string()) == "SubStage1" && !sub["Item"][0].contains("Winged"), "the sub-stage keeps its Name, loses its wings");
    const Level subLv = levelFromJson(sub, "sub");
    bool noSlope = true;
    for (uint16_t t : subLv.tiles) noSlope = noSlope && !(t >= 0x300 && t <= 0x305);
    CHECK(noSlope, "no slope tile left in the sub-stage");
    CHECK(lv.raw.value("GameTheme", std::string()) == "SM64" && lv.raw["Item"][0].contains("Winged"), "the source level is untouched");
    // Sub-stages get the same level-field strip as the main stage (#122 review): Design.Bot and unknown keys go, Name stays.
    {
        json j = revivalJson();
        j["SubStage"][0]["Design"] = json{{"Bot", json{{"Runs", 3}}}};
        j["SubStage"][0]["SomeFutureKey"] = 7;
        const compat::ClassicExport se = compat::makeClassicExport(levelFromJson(j, "memory"));
        const json& s0 = se.level.raw["SubStage"][0];
        CHECK(!s0.contains("Design") && !s0.contains("SomeFutureKey") && s0.value("Name", std::string()) == "SubStage1",
              "classic sub-stage: Design.Bot and unknown keys dropped, Name kept");
        CHECK(has(se.removed, "level bot settings") && has(se.removed, "level field SomeFutureKey"), "...and the note names them");
    }
    // A level that already works in the original exports with nothing removed.
    json plain = revivalJson();
    plain["GameTheme"] = "SMB";
    plain["AbilityFlag"] = 0x6d3;
    plain.erase("MvrSomething");
    plain.erase("CostumePool");
    plain["Enemy"] = json::array({json{{"Type", 3001}, {"X", 100.0}, {"Y", 200.0}}});
    plain["Item"] = json::array({json{{"Type", 2001}, {"Index", 5}}});
    plain["MapObject"] = nullptr;
    plain["SubStage"] = nullptr;
    std::vector<uint16_t> t(kW * kH, 0);
    for (int x = 0; x < kW; ++x) t[15 * kW + x] = 121;
    plain["TileData"] = encodeTileData16(t);
    const Level p = levelFromJson(plain, "memory");
    const compat::ClassicExport pe = compat::makeClassicExport(p);
    CHECK(pe.removed.empty() && pe.converted.empty(), "an original-only level: nothing removed");
    CHECK(compat::classicNote(pe) == "Nothing removed: it plays the same in 2.1", "...and the note says so");
    CHECK(levelToJson(pe.level) == levelToJson(p), "...and its JSON is unchanged");
}

// Every level in the data folders: .mmr round trip identical; classic export identical when it works in the original.
static void dataChecks(const std::vector<std::string>& dirs, const fs::path& tmp) {
    int n = 0, roundOk = 0, classicSame = 0, classicClean = 0, worksOrig = 0, broken = 0;
    std::vector<std::string> bad;
    for (const std::string& d : dirs) {
        const fs::path maps = fs::path(d) / "Resources" / "Map";
        std::error_code ec;
        if (!fs::is_directory(maps, ec)) continue;
        for (const auto& e : fs::recursive_directory_iterator(maps, ec)) {
            if (!e.is_regular_file() || !levelfile::isLevelPath(e.path())) continue;
            Level lv;
            try { lv = loadLevel(e.path().string()); } catch (...) { ++broken; continue; }
            ++n;
            const fs::path mmr = tmp / "rt.mmr";
            try {
                saveLevel(lv, mmr.string());
                const Level back = loadLevel(mmr.string());
                const auto first = readAll(mmr);
                saveLevel(back, mmr.string());
                if (levelToJson(back) == levelToJson(lv) && back.tiles == lv.tiles && readAll(mmr) == first) ++roundOk;
                else bad.push_back("round trip: " + e.path().string());
            } catch (const std::exception& ex) {
                bad.push_back("round trip threw: " + e.path().string() + ": " + ex.what());
            }
            try {
                // "Works in the original", sub-stages included (revivalOnlyFeatures reads the main stage only; a sub-stage's
                // own keys such as Name are not level fields).
                bool works = compat::revivalOnlyFeatures(lv).empty();
                if (auto subs = lv.raw.find("SubStage"); works && subs != lv.raw.end() && subs->is_array())
                    for (const json& s : *subs) {
                        if (!s.is_object()) continue;
                        for (const auto& f : compat::revivalOnlyFeatures(levelFromJson(s, "sub")))
                            if (f.rfind("unknown level fields", 0) != 0) works = false;
                    }
                const compat::ClassicExport c = compat::exportClassic(lv, (tmp / "cl.sfmb_map").string());
                const Level reread = loadLevel((tmp / "cl.sfmb_map").string());
                const auto left = compat::revivalOnlyFeatures(reread);
                bool onlyGrid = true;
                for (const auto& f : left) onlyGrid = onlyGrid && f.rfind("invalid level", 0) == 0;
                if (onlyGrid) ++classicClean;
                else bad.push_back("classic still Revival only: " + e.path().string() + ": " + compat::compatLabel(left));
                if (works) {
                    ++worksOrig;
                    // The diff: the classic file of an original level is that level, key for key (sub-stages included).
                    if (levelToJson(reread) == levelToJson(lv) && c.removed.empty() && c.converted.empty()) ++classicSame;
                    else {
                        std::string keys;
                        const json a = levelToJson(reread), b = levelToJson(lv);
                        for (auto it = b.begin(); it != b.end(); ++it)
                            if (!a.contains(it.key()) || a[it.key()] != it.value()) {
                                keys += " " + it.key();
                                // Sub-stage lists: which entry and key differ.
                                if (it.value().is_array() && a.contains(it.key()) && a[it.key()].is_array())
                                    for (size_t i = 0; i < it.value().size() && i < a[it.key()].size(); ++i)
                                        if (a[it.key()][i].is_object() && it.value()[i].is_object())
                                            for (auto k = it.value()[i].begin(); k != it.value()[i].end(); ++k)
                                                if (!a[it.key()][i].contains(k.key()) || a[it.key()][i][k.key()] != k.value())
                                                    keys += " [" + std::to_string(i) + "]." + k.key() + "=" +
                                                            k.value().dump().substr(0, 40) + " vs " +
                                                            a[it.key()][i].value(k.key(), json()).dump().substr(0, 40);
                            }
                        std::string why;
                        for (const auto& r : c.removed) why += " -" + r;
                        for (const auto& r : c.converted) why += " ~" + r;
                        bad.push_back("classic changed an original level: " + e.path().string() + ":" + keys + why);
                    }
                }
            } catch (const std::exception& ex) {
                bad.push_back("classic threw: " + e.path().string() + ": " + ex.what());
            }
        }
    }
    for (size_t i = 0; i < bad.size() && i < 12; ++i) std::printf("      %s\n", bad[i].c_str());
    std::printf("      %d levels (%d unreadable skipped), %d round-trip, %d work in the original, %d classic unchanged, %d classic clean\n",
                n, broken, roundOk, worksOrig, classicSame, classicClean);
    if (dirs.empty()) { std::printf("      (no data folders given: skipped)\n"); return; }
    CHECK(n > 0, "data folders hold levels");
    CHECK(roundOk == n, "every level loads the same after an .mmr round trip (and saves byte-identical again)");
    CHECK(classicSame == worksOrig, "every level that works in the original exports for classic unchanged");
    CHECK(classicClean == n, "every level's classic export works in the original");
}

static void fileChecks(const fs::path& tmp) {
    const fs::path my = tmp / "MyLevels";
    fs::remove_all(my);
    fs::create_directories(my);
    const Level lv = levelFromJson(revivalJson(), "memory");
    saveLevel(lv, (my / "A.sfmb_map").string());   // a legacy level...
    saveLevel(lv, (my / "A.mmr").string());        // ...saved once in Revival
    saveLevel(lv, (my / "B.sfmb_map").string());   // a legacy level never saved again
    saveLevel(lv, (my / "C.mmr").string());
    const auto mine = scanMyLevels(my.string());
    std::vector<std::string> names;
    for (const auto& l : mine) names.push_back(fs::path(l.path).filename().string());
    auto in = [&](const std::string& s) { for (const auto& x : names) if (x == s) return true; return false; };
    CHECK(mine.size() == 3 && in("A.mmr") && in("B.sfmb_map") && in("C.mmr") && !in("A.sfmb_map"),
          "My levels: the .mmr hides its legacy twin, other legacy files stay listed");
    CHECK(fs::exists(my / "A.sfmb_map"), "the legacy twin is still on disk");
    CHECK(levelfile::stemTaken(my, "B") && !levelfile::stemTaken(my, "D"), "stemTaken sees any kind");
    CHECK(fs::path(uniqueLevelPath(my.string(), "B", ".mmr")).filename() == "B (2).mmr", "a new .mmr never takes a legacy level's name");
    CHECK(fs::path(copyLevelPath(my.string(), "B", ".mmr")).filename() == "B (copy).mmr", "copy names are .mmr");
    // Rename onto a legacy name is refused (it would hide that level).
    CHECK(!renameLevel((my / "C.mmr").string(), "B").ok, "rename onto another kind's name is refused");
    // Duplicate of a legacy level is a new save: .mmr.
    const FileResult dup = duplicateLevel((my / "B.sfmb_map").string());
    CHECK(dup.ok && levelfile::isMmrPath(dup.path), "Duplicate of a legacy level writes an .mmr");
    // Import and Edit a copy land as .mmr.
    const FileResult imp = importLevelFile((my / "B.sfmb_map").string(), (tmp / "Imp").string());
    CHECK(imp.ok && levelfile::isMmrPath(imp.path) && levelToJson(loadLevel(imp.path)) == levelToJson(loadLevel((my / "B.sfmb_map").string())),
          "Import writes .mmr with the same level");
    const FileResult cp = copyToMyLevels((my / "B.sfmb_map").string(), (tmp / "Cp").string());
    CHECK(cp.ok && levelfile::isMmrPath(cp.path), "copyToMyLevels writes .mmr");
    // Level codes: made from an .mmr, decoded into MyLevels as .mmr, same level.
    std::string code, err;
    CHECK(levelFileToCode((my / "C.mmr").string(), code, err), "a level code is made from an .mmr");
    const DecodedLevelCode dc = decodeLevelCode(code);
    CHECK(dc.ok && startsWith(dc.file, "Neoarc's bJson v0.1|"), "the code carries bJson (what the server parses)");
    const FileResult saved = saveDecodedLevel(dc, (tmp / "Codes").string());
    CHECK(saved.ok && levelfile::isMmrPath(saved.path), "a decoded code is saved as .mmr");
    if (saved.ok) {
        Level a = loadLevel(saved.path), b = loadLevel((my / "C.mmr").string());
        a.raw.erase("Creator"); b.raw.erase("Creator");
        CHECK(a.tiles == b.tiles && a.raw.value("Item", json()).dump() == b.raw.value("Item", json()).dump(),
              "...with the same tiles and items (wings kept)");
    }
    // Export (Revival) and Export for classic through LevelCode.
    std::string note;
    CHECK(exportLevelFile((my / "C.mmr").string(), (tmp / "exp.mmr").string(), err) && levelfile::isMmrBytes(readAll(tmp / "exp.mmr")),
          "Export level file writes .mmr");
    CHECK(exportClassicFile((my / "C.mmr").string(), (tmp / "exp.sfmb_map").string(), note, err) &&
              startsWith(readAll(tmp / "exp.sfmb_map"), "Neoarc's bJson v0.1|") && note.find("wings on items") != std::string::npos,
          "Export for classic writes stripped bJson with a note");
    CHECK(exportOldMapFile((my / "C.mmr").string(), (tmp / "exp.map").string(), note, err) && startsWith(readAll(tmp / "exp.map"), "{") &&
              note.find("Removed for older versions") != std::string::npos && loadLevel((tmp / "exp.map").string()).widthTiles == loadLevel((my / "C.mmr").string()).widthTiles,
          "Export for older versions writes a plain JSON .map with a note (GH-79)");
    // Stage packs: "1-1.mmr" beside "1-1.sfmb_map" is one stage.
    const fs::path pack = tmp / "Pack";
    fs::remove_all(pack);
    fs::create_directories(pack);
    saveLevel(lv, (pack / "1-1.sfmb_map").string());
    saveLevel(lv, (pack / "1-1.mmr").string());
    saveLevel(lv, (pack / "1-2.sfmb_map").string());
    const StagePackInfo sp = loadStagePack(pack.string(), "test", LevelSource::Mine);
    CHECK(sp.stages.size() == 2 && levelfile::isMmrPath(sp.stages[0]), "stage pack: 1-1.mmr replaces 1-1.sfmb_map, 1-2 stays");
    // dropLegacyTwins keeps order; case is ignored only where the file system ignores it (#122 review).
    std::vector<std::string> v = {"x/A.SFMB_MAP", "x/b.map", "x/a.mmr", "y/a.sfmb_map"};
    levelfile::dropLegacyTwins(v, [](const std::string& s) { return fs::path(s); }, true);
    CHECK(v.size() == 3 && v[0] == "x/b.map" && v[1] == "x/a.mmr" && v[2] == "y/a.sfmb_map", "dropLegacyTwins (case-blind FS): same folder only, any case");
    std::vector<std::string> v2 = {"x/A.sfmb_map", "x/a.SFMB_MAP", "x/a.mmr"};
    levelfile::dropLegacyTwins(v2, [](const std::string& s) { return fs::path(s); }, false);
    CHECK(v2.size() == 2 && v2[0] == "x/A.sfmb_map" && v2[1] == "x/a.mmr",
          "dropLegacyTwins (case-sensitive FS): 'A' is another level, the extension's case still does not matter");
#if defined(_WIN32)
    CHECK(levelfile::kNamesIgnoreCase, "Windows: names ignore case");
#endif
    CHECK(levelfile::legacyKeyOf("X.MMR") == "X.sfmb_map" && levelfile::legacyKeyOf("X.mmr") == "X.sfmb_map" &&
              levelfile::legacyKeyOf("X.sfmb_map").empty() && levelfile::legacyKeyOf(".mmr").empty(),
          "legacyKeyOf: any case of .mmr, nothing for other names");
    // Best times: "x.mmr" keeps the records of "x.sfmb_map".
    {
        StageRecords rs;
        rs.add("x.sfmb_map", 30000, 100);
        CHECK(rs.get("x.mmr").timeMs == 30000, "stage records: the .mmr shows the legacy file's best time");
        const auto r = rs.add("x.mmr", 40000, 50);
        CHECK(!r.newTime && r.best.timeMs == 30000 && r.best.score == 100, "...and a slower clear is not a new record");
        rs.add("y.sfmb_map", 20000, 10);
        CHECK(rs.get("y.MMR").timeMs == 20000, "stage records: an upper-case Y.MMR finds them too");
    }
    // Rename / delete of an .mmr carry its hidden legacy twin along, so the old file never reappears (#122 review).
    {
        const fs::path d = tmp / "Twins";
        fs::remove_all(d);
        fs::create_directories(d);
        saveLevel(lv, (d / "T.sfmb_map").string());
        saveLevel(lv, (d / "T.mmr").string());
        const FileResult rn = renameLevel((d / "T.mmr").string(), "U");
        CHECK(rn.ok && fs::exists(d / "U.mmr") && fs::exists(d / "U.sfmb_map") && !fs::exists(d / "T.sfmb_map"),
              "rename of X.mmr renames its legacy twin too");
        std::vector<std::string> left;
        for (const auto& l : scanMyLevels(d.string())) left.push_back(fs::path(l.path).filename().string());
        CHECK(left.size() == 1 && left[0] == "U.mmr", "...so the list still shows one level, under the new name");
        const fs::path trash = tmp / "Trash";
        fs::remove_all(trash);
        const FileResult del = deleteLevel((d / "U.mmr").string(), trash.string());
        CHECK(del.ok && !fs::exists(d / "U.mmr") && !fs::exists(d / "U.sfmb_map") && scanMyLevels(d.string()).empty(),
              "delete of X.mmr takes its legacy twin too (nothing reappears)");
        CHECK(fs::exists(fs::path(del.path)) &&
                  fs::exists(fs::path(del.path).parent_path() / (fs::path(del.path).stem().string() + ".sfmb_map")),
              "...both are in the trash under the same name");
        // A legacy file alone is renamed / deleted as before, nothing else moves.
        saveLevel(lv, (d / "L.sfmb_map").string());
        saveLevel(lv, (d / "M.mmr").string());
        CHECK(renameLevel((d / "L.sfmb_map").string(), "L2").ok && fs::exists(d / "L2.sfmb_map") && fs::exists(d / "M.mmr"),
              "rename of a legacy level moves only that file");
    }
    // Online store: an upload made as "X.sfmb_map" is found (and moved) as "X.mmr".
    const fs::path store = tmp / "online.json";
    fs::remove(store);
    {
        OnlineLevelStore s(store.string());
        UploadRecord r;
        r.id = 42; r.shareCode = "ABC"; r.editKey = "key"; r.version = 1;
        s.saveUpload("Mine.sfmb_map", r);
        const auto got = s.upload("Mine.mmr");
        CHECK(got && got->id == 42 && got->editKey == "key", "the online store finds the old .sfmb_map upload under .mmr");
        s.saveUpload("Mine.mmr", *got);
        CHECK(!s.upload("Mine.sfmb_map").has_value() || s.uploads().size() == 1, "...and the record moves to the .mmr name");
    }
}

int main(int argc, char** argv) {
    const fs::path tmp = fs::temp_directory_path() / "mvr_mmr_test";
    std::error_code ec;
    fs::remove_all(tmp, ec);
    fs::create_directories(tmp);
    try {
        containerChecks(tmp);
        classicChecks(tmp);
        fileChecks(tmp);
        std::vector<std::string> dirs;
        for (int a = 1; a < argc; ++a) dirs.push_back(argv[a]);
        dataChecks(dirs, tmp);
    } catch (const std::exception& ex) {
        std::printf("FAIL: threw %s\n", ex.what());
        ++failures;
    }
    fs::remove_all(tmp, ec);
    std::printf("%s (%d failure%s)\n", failures ? "FAILED" : "all passed", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
