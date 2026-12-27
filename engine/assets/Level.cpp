#include "engine/assets/Level.h"
#include "engine/assets/AbilityFlag.h"
#include "engine/assets/Codec.h"
#include "engine/assets/LevelFormat.h"
#include "engine/platform/Vfs.h"
#include <cctype>
#include <filesystem>
#include <miniz.h>
#include <stdexcept>

namespace mvr {

using nlohmann::json;

static bool validUtf8(const std::string& s);
static std::string latin1ToUtf8(const std::string& s);

static json parseLevelFile(const std::vector<uint8_t>& bytes) {
    if (levelfile::isMmrBytes(bytes)) {
        // .mmr (#122, docs/MMR_FORMAT.md): header + MessagePack. The "MMR" block is the container's own; the level never
        // sees it (so it is not an unknown level field and never reaches a classic export). A newer Format still loads:
        // everything Revival writes is plain level JSON.
        const size_t n = sizeof levelfile::kMmrMagic - 1;
        json j = json::from_msgpack(std::vector<uint8_t>(bytes.begin() + static_cast<std::ptrdiff_t>(n), bytes.end()));
        if (j.is_object()) j.erase(levelfile::kMmrBlock);
        return j;
    }
    if (codec::isNeoarcBJson(bytes)) return json::from_msgpack(codec::bJsonPayload(bytes));
    std::string text = codec::isNeoarcEncrypted(bytes) ? codec::decryptNeoarcJson(bytes)
                                                       : std::string(bytes.begin(), bytes.end());
    if (text.size() >= 3 && static_cast<uint8_t>(text[0]) == 0xEF) text.erase(0, 3);  // UTF-8 BOM
    if (!validUtf8(text)) text = latin1ToUtf8(text);
    return json::parse(text);
}

// 2019 format: "2696x0,21x121,…" (count x tile id)
static std::vector<uint16_t> decodeRunLength(const std::string& s, size_t expected) {
    std::vector<uint16_t> out;
    size_t i = 0;
    while (i < s.size()) {
        size_t comma = s.find(',', i);
        if (comma == std::string::npos) comma = s.size();
        std::string part = s.substr(i, comma - i);
        size_t x = part.find('x');
        if (x != std::string::npos) {
            long count = std::stol(part.substr(0, x));
            auto id = static_cast<uint16_t>(std::stoi(part.substr(x + 1)));
            if (count < 0 || static_cast<size_t>(count) > expected - out.size()) throw std::runtime_error("Tile run exceeds stage size");
            out.insert(out.end(), static_cast<size_t>(count), id);
        }
        i = comma + 1;
    }
    return out;
}

// Oldest format (Map v1.2 and earlier): two hex digits per tile, "0606060000…"
static bool isHexTiles(const std::string& s, size_t expected) {
    if (s.size() != expected * 2) return false;
    for (char c : s)
        if (!std::isxdigit(static_cast<unsigned char>(c))) return false;
    return true;
}
static std::vector<uint16_t> decodeHex(const std::string& s) {
    std::vector<uint16_t> out(s.size() / 2);
    for (size_t i = 0; i < out.size(); ++i) out[i] = static_cast<uint16_t>(std::stoi(s.substr(i * 2, 2), nullptr, 16));
    return out;
}

// UTF-8 -> code points (the JSON layer always hands us UTF-8).
static std::vector<uint32_t> codePoints(const std::string& s) {
    std::vector<uint32_t> out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size();) {
        auto c = static_cast<unsigned char>(s[i]);
        int extra = c < 0x80 ? 0 : c < 0xE0 ? 1 : c < 0xF0 ? 2 : 3;
        uint32_t cp = extra == 0 ? c : extra == 1 ? (c & 0x1F) : extra == 2 ? (c & 0x0F) : (c & 0x07);
        for (int k = 1; k <= extra && i + k < s.size(); ++k) cp = (cp << 6) | (static_cast<unsigned char>(s[i + k]) & 0x3F);
        out.push_back(cp);
        i += 1 + extra;
    }
    return out;
}

// Very first format (Map v0.9): one character per tile, id = character - 'A' ("AAAA" = empty, 0xBA = 121 = ground).
// Status: confirmed on Showcase170308.map (2017-03-08) and the v0.9 Classic levels.
static std::vector<uint16_t> decodeCharPerTile(const std::vector<uint32_t>& cps) {
    std::vector<uint16_t> out(cps.size());
    for (size_t i = 0; i < cps.size(); ++i) out[i] = static_cast<uint16_t>(cps[i] >= 'A' ? cps[i] - 'A' : 0);
    return out;
}

// Some 2017 files contain raw bytes that are not valid UTF-8 (v0.9 tile characters >= 0x80).
// Those files are read as Latin-1 so every byte survives as one code point.
static bool validUtf8(const std::string& s) {
    for (size_t i = 0; i < s.size();) {
        auto c = static_cast<unsigned char>(s[i]);
        int extra = c < 0x80 ? 0 : (c >> 5) == 6 ? 1 : (c >> 4) == 14 ? 2 : (c >> 3) == 30 ? 3 : -1;
        if (extra < 0 || i + extra >= s.size() + (extra == 0 ? 1 : 0)) return false;
        for (int k = 1; k <= extra; ++k)
            if ((static_cast<unsigned char>(s[i + k]) >> 6) != 2) return false;
        i += 1 + extra;
    }
    return true;
}
static std::string latin1ToUtf8(const std::string& s) {
    std::string out;
    out.reserve(s.size() * 2);
    for (unsigned char c : s) {
        if (c < 0x80) out += static_cast<char>(c);
        else { out += static_cast<char>(0xC0 | (c >> 6)); out += static_cast<char>(0x80 | (c & 0x3F)); }
    }
    return out;
}

// base64(zlib(ids)). Map v1.x stores one byte per tile, v2.x (Demo 2.1) two bytes little-endian.
// The width is taken from the inflated size, so either version loads without trusting the version string.
static std::vector<uint16_t> decodeCompressed(const std::string& s, size_t expected) {
    // A small received file can still describe a very large tile stream. Bound expansion before allocating it.
    const auto data = codec::base64Decode(s);
    std::vector<uint8_t> raw(expected * 2);
    const size_t n = tinfl_decompress_mem_to_mem(raw.data(), raw.size(), data.data(), data.size(), TINFL_FLAG_PARSE_ZLIB_HEADER);
    if (n != expected && n != raw.size()) throw std::runtime_error("Invalid compressed tile count");
    raw.resize(n);
    if (raw.size() == expected) return {raw.begin(), raw.end()};
    std::vector<uint16_t> out(raw.size() / 2);
    for (size_t i = 0; i < out.size(); ++i) out[i] = static_cast<uint16_t>(raw[2 * i] | (raw[2 * i + 1] << 8));
    return out;
}

static std::string str(const json& j, const char* key) {
    auto it = j.find(key);
    return (it != j.end() && it->is_string()) ? it->get<std::string>() : std::string();
}
static int integer(const json& j, const char* key, int fallback) {
    auto it = j.find(key);
    return (it != j.end() && it->is_number()) ? it->get<int>() : fallback;
}

void resolveLegacyTheme(Level& lv) {
    static const char* const kNames[] = {"Overworld", "Underground", "Castle", "Underwater", "CastleUnderwater", "ClassicSnow",
                                         "Mushroom", "Gray", "GhostHouse", "AirShip", "Snow", "Athletic"};
    static const int kSetTheme[] = {-1, 0, 1, 2, 3, 8, 9, 10, 11};
    const json& j = lv.raw;
    lv.themeSet = 0;
    lv.theme = str(j, "Theme");
    if (!lv.theme.empty()) return;
    // Demo 2.1's own reader of old files (_global.c l.282312) and v7.8 [C]: ThemeSet 0 = the custom name, 1-8 = a preset, and a
    // preset never looks at a custom name left in the file. Ours always took the name, so 14 areas had the wrong theme
    // (MarioArcade 3-3 played as "Night", 4-4's overworld room as "ForestCastle").
    const int set = integer(j, "ThemeSet", 0);
    if (set <= 0)
        if (std::string custom = str(j, "CustomThemeName"); !custom.empty()) { lv.theme = custom; return; }
    if (!j.contains("Theme") && set <= 0) return;
    int theme = integer(j, "Theme", 0);
    if (set >= 1 && set <= 8) { theme = kSetTheme[set]; lv.themeSet = set; }
    if (theme >= 0 && theme < 12) lv.theme = kNames[theme];
}

void refreshObjects(Level& lv) {
    const json& j = lv.raw;
    lv.objects.clear();
    for (const char* group : {"MapObject", "Item", "Enemy", "EventObject", "Vehicle", "Helmet"}) {
        auto it = j.find(group);
        if (it == j.end() || !it->is_array()) continue;
        for (const json& o : *it) {
            if (!o.is_object()) continue;
            PlacedObject p;
            p.group = group;
            p.type = integer(o, "Type", 0);
            p.x = o.value("X", 0.0);
            p.y = o.value("Y", 0.0);
            p.layer = integer(o, "Layer", 0);
            lv.objects.push_back(p);
        }
    }
}

namespace {
// A file without "AbilityFlag" gets the value it plays with written into raw (AbilityFlag.h: 0 for an original level,
// the pre-Beta 6 default for ours, the wall jump bit by the style name), so every later save, copy, import, level code
// or upload keeps that meaning. [ours]
void stampAbilityFlag(Level& lv, const std::string& path) {
    if (lv.abilityFlag >= 0 || !lv.raw.is_object()) return;
    const bool ours = ability::ourLevelFile(path);
    const bool wall = ability::styleWallJumpByName(lv.raw.value("GameTheme", std::string("SMB")));
    lv.abilityFlag = ours ? ability::legacyDefaultFlags(wall) : ability::defaultFlags(wall);
    lv.raw["AbilityFlag"] = lv.abilityFlag;
    lv.legacyAbilityDefault = ours;
}
}  // namespace

Level loadLevelBytes(const std::vector<uint8_t>& bytes, const std::string& path) {
    Level lv = levelFromJson(parseLevelFile(bytes), path);
    stampAbilityFlag(lv, path);
    return lv;
}

Level loadLevel(const std::string& path) {
    try {
        return loadLevelBytes(codec::readFile(path), path);
    } catch (const std::exception&) {
        // Save safety (ours): a level damaged by a crash or power loss opens from "<path>.bak", the copy before its last
        // save. Only for a file that is there but damaged: a missing (deleted) level never comes back. No backup: the
        // first error stands.
        const std::string bak = path + ".bak";
        std::error_code ec;
        if (!std::filesystem::exists(path, ec) || !std::filesystem::exists(bak, ec)) throw;
        Level lv = loadLevelBytes(codec::readFile(bak), path);
        vfs::noteRecovered(path);  // the game says so once (a toast)
        return lv;
    }
}

bool levelBytesReadable(const void* data, size_t size) {
    try {
        const auto* p = static_cast<const uint8_t*>(data);
        return size > 0 && parseLevelFile(std::vector<uint8_t>(p, p + size)).is_object();
    } catch (...) {
        return false;
    }
}

std::string readLevelVersion(const std::string& path) {
    try {
        const json j = parseLevelFile(codec::readFile(path));
        return j.is_object() ? str(j, "Version") : std::string();
    } catch (...) {
        return {};
    }
}

namespace {
// v7.8 and the 2019 build call a Loop Handler's count "ImmunityFlagCount"; Demo 2.1 renamed it "RequiredCorrectWayCount". Without
// this Classic 7-4 of those versions could not be finished: its two gates that want 3 flags read as 0, which means "loop every
// time". The new name wins when a file has both, an explicit 0 stays 0. Done on the level data itself, so the game, the editor, saves and every
// copy see one name (exportOldMap writes the old one back).
void renameLoopCounts(json& stage) {
    if (!stage.is_object()) return;
    if (auto ev = stage.find("EventObject"); ev != stage.end() && ev->is_array())
        for (json& o : *ev) {
            if (!o.is_object() || !o.contains("ImmunityFlagCount")) continue;
            if (!o.contains("RequiredCorrectWayCount")) o["RequiredCorrectWayCount"] = o["ImmunityFlagCount"];
            o.erase("ImmunityFlagCount");
        }
    if (auto sub = stage.find("SubStage"); sub != stage.end() && sub->is_array())
        for (json& s : *sub) renameLoopCounts(s);
}
}  // namespace

Level levelFromJson(nlohmann::json data, const std::string& path) {
    Level lv;
    lv.path = path;
    lv.raw = std::move(data);
    renameLoopCounts(lv.raw);
    // Ability cards: "AbilityFlag" is an int bit set (engine/assets/AbilityFlag.h); a float or numeric string from an
    // older file is stored back as that int, and an unreadable value is dropped (the stage then uses the default).
    if (lv.raw.is_object() && lv.raw.contains("AbilityFlag")) {
        if (auto f = ability::read(lv.raw)) lv.raw["AbilityFlag"] = *f;
        else lv.raw.erase("AbilityFlag");
    }
    lv.abilityFlag = ability::read(lv.raw).value_or(-1);
    const json& j = lv.raw;

    lv.version = str(j, "Version");
    lv.title = str(j, "Title");
    lv.creator = str(j, "Creator");
    lv.gameTheme = str(j, "GameTheme");
    resolveLegacyTheme(lv);
    lv.backgroundColor = integer(j, "BackgroundColor", -1);

    const int pagesX = integer(j, "MaxPage", 16);
    const int pagesY = integer(j, "MaxVerticalPage", 1);
    // Check before converting pages to pixels or allocating tiles, including embedded sub-stages.
    if (pagesX < 1 || pagesY < 1 || int64_t(pagesX) * pagesY > 65536) throw std::runtime_error("Invalid stage dimensions");
    lv.widthTiles = pagesX * Level::kPageTiles;
    lv.heightTiles = pagesY * Level::kPageTiles;

    std::string td = str(j, "TileData");
    const size_t expected = static_cast<size_t>(lv.widthTiles) * lv.heightTiles;
    if (td.find('x') != std::string::npos && td.find(',') != std::string::npos) lv.tiles = decodeRunLength(td, expected);
    else if (isHexTiles(td, expected)) lv.tiles = decodeHex(td);
    else if (td.rfind("eJ", 0) == 0) lv.tiles = decodeCompressed(td, expected);  // zlib streams start "eJ" in base64
    else if (auto cps = codePoints(td); cps.size() == expected) lv.tiles = decodeCharPerTile(cps);
    else lv.tiles = decodeCompressed(td, expected);
    if (lv.tiles.size() != expected)
        throw std::runtime_error("TileData has " + std::to_string(lv.tiles.size()) + " tiles, expected " +
                                 std::to_string(expected) + " (" + path + ")");

    refreshObjects(lv);
    return lv;
}

}  // namespace mvr
