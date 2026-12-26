#include "game/levels/LevelCode.h"
#include "game/levels/LevelTags.h"
#include <miniz.h>
#include <algorithm>
#include <cctype>
#include <exception>
#include <filesystem>
#include <fstream>
#include "engine/assets/Codec.h"
#include "engine/assets/Level.h"
#include "engine/assets/LevelWriter.h"
#include "engine/assets/LevelFormat.h"
#include "engine/assets/OriginalCompat.h"
#include "engine/platform/Vfs.h"

namespace mvr {
namespace fs = std::filesystem;
using nlohmann::json;

namespace {

const char kAlphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

std::string base64urlEncode(const std::vector<uint8_t>& d) {
    std::string out;
    out.reserve((d.size() + 2) / 3 * 4);
    for (size_t i = 0; i < d.size(); i += 3) {
        const uint32_t v = (d[i] << 16) | (i + 1 < d.size() ? d[i + 1] << 8 : 0) | (i + 2 < d.size() ? d[i + 2] : 0);
        out += kAlphabet[(v >> 18) & 63];
        out += kAlphabet[(v >> 12) & 63];
        if (i + 1 < d.size()) out += kAlphabet[(v >> 6) & 63];
        if (i + 2 < d.size()) out += kAlphabet[v & 63];
    }
    return out;
}

// Strict: only the url-safe alphabet. On a bad character `bad` is its index, on a bad length `bad` = npos.
bool base64urlDecode(std::string_view s, std::vector<uint8_t>& out, size_t& bad) {
    int table[256];
    std::fill(table, table + 256, -1);
    for (int i = 0; i < 64; ++i) table[static_cast<uint8_t>(kAlphabet[i])] = i;
    bad = std::string::npos;
    if (s.size() % 4 == 1) return false;
    out.clear();
    uint32_t acc = 0;
    int bits = 0;
    for (size_t i = 0; i < s.size(); ++i) {
        const int v = table[static_cast<uint8_t>(s[i])];
        if (v < 0) { bad = i; return false; }
        acc = (acc << 6) | static_cast<uint32_t>(v);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out.push_back(static_cast<uint8_t>((acc >> bits) & 0xff));
        }
    }
    return true;
}

bool deflateBest(const std::vector<uint8_t>& in, std::vector<uint8_t>& out) {
    mz_ulong len = mz_compressBound(static_cast<mz_ulong>(in.size()));
    out.resize(len);
    if (mz_compress2(out.data(), &len, in.data(), static_cast<mz_ulong>(in.size()), MZ_BEST_COMPRESSION) != MZ_OK) return false;
    out.resize(len);
    return true;
}

// zlib stream -> bytes, never more than `cap`. False on a damaged / cut-short / oversized / over-long stream.
bool inflateCapped(const uint8_t* in, size_t n, size_t cap, std::vector<uint8_t>& out, bool& tooBig) {
    tooBig = false;
    out.clear();
    mz_stream s{};
    if (mz_inflateInit(&s) != MZ_OK) return false;
    s.next_in = in;
    s.avail_in = static_cast<unsigned>(n);
    uint8_t buf[16384];
    int rc = MZ_OK;
    bool ok = false;
    for (;;) {
        s.next_out = buf;
        s.avail_out = sizeof buf;
        rc = mz_inflate(&s, MZ_NO_FLUSH);
        const size_t got = sizeof buf - s.avail_out;
        if (out.size() + got > cap) { tooBig = true; break; }
        out.insert(out.end(), buf, buf + got);
        if (rc == MZ_STREAM_END) { ok = s.avail_in == 0; break; }  // bytes after the end = not our code
        if (rc != MZ_OK) break;                                    // includes MZ_BUF_ERROR: ran out of input
    }
    mz_inflateEnd(&s);
    return ok;
}

uint32_t crcOf(const std::vector<uint8_t>& d) { return static_cast<uint32_t>(mz_crc32(MZ_CRC32_INIT, d.data(), d.size())); }

const char* const kStandardNulls[] = {"Enemy", "EventObject", "Helmet", "Item", "MapObject", "SubStage", "Vehicle", "Texture", "CustomEnemyTemplate"};

// MVR2 packing: TileData base64(zlib(tiles)) -> the raw tile bytes (only when re-encoding gives the same string, so
// nothing is lost), here and in every sub-stage.
void packTiles(json& level, int depth = 0) {
    if (!level.is_object() || depth > 4) return;
    auto td = level.find("TileData");
    if (td != level.end() && td->is_string()) {
        try {
            const std::string text = td->get<std::string>();
            const std::vector<uint8_t> raw = codec::zlibInflate(codec::base64Decode(text));
            if (raw.size() % 2 == 0) {
                std::vector<uint16_t> tiles(raw.size() / 2);
                for (size_t i = 0; i < tiles.size(); ++i) tiles[i] = static_cast<uint16_t>(raw[2 * i] | (raw[2 * i + 1] << 8));
                if (encodeTileData16(tiles) == text) *td = json::binary(raw);
            }
        } catch (const std::exception&) {}
    }
    auto sub = level.find("SubStage");
    if (sub != level.end() && sub->is_array())
        for (json& s : *sub) packTiles(s, depth + 1);
}

bool unpackTiles(json& level, int depth = 0) {
    if (!level.is_object()) return true;
    if (depth > 4) return false;
    auto td = level.find("TileData");
    if (td != level.end() && td->is_binary()) {
        const auto& raw = td->get_binary();
        if (raw.size() % 2 != 0) return false;
        std::vector<uint16_t> tiles(raw.size() / 2);
        for (size_t i = 0; i < tiles.size(); ++i) tiles[i] = static_cast<uint16_t>(raw[2 * i] | (raw[2 * i + 1] << 8));
        *td = encodeTileData16(tiles);
    }
    auto sub = level.find("SubStage");
    if (sub != level.end() && sub->is_array())
        for (json& s : *sub)
            if (!unpackTiles(s, depth + 1)) return false;
    return true;
}

LevelCodeInfo infoOf(const Level& lv, const json& j) {
    LevelCodeInfo i;
    i.comment = leveltags::comment(j);
    i.title = lv.title;
    i.creator = j.value("Creator", std::string());
    if (!j.contains("Creator") || !j["Creator"].is_string()) i.creator = lv.creator;
    i.style = lv.gameTheme;
    i.theme = lv.theme;
    i.pagesW = lv.widthTiles / Level::kPageTiles;
    i.pagesH = lv.heightTiles / Level::kPageTiles;
    auto sub = j.find("SubStage");
    if (sub != j.end() && sub->is_array()) i.subStages = static_cast<int>(sub->size());
    return i;
}

DecodedLevelCode fail(std::string why) {
    DecodedLevelCode d;
    d.error = std::move(why);
    return d;
}

}  // namespace

std::string encodeLevelCode(const std::vector<uint8_t>& bytes, int version) {
    try {
        if (!codec::isNeoarcBJson(bytes) || version < 1 || version > kLatestLevelCodeVersion) return std::string();
        std::vector<uint8_t> body = bytes;
        if (version == 2) {
            json j = json::from_msgpack(codec::bJsonPayload(bytes));
            if (!j.is_object()) return std::string();
            packTiles(j);
            for (const char* k : kStandardNulls) {
                auto it = j.find(k);
                if (it != j.end() && it->is_null()) j.erase(it);
            }
            body = json::to_msgpack(j);
        }
        std::vector<uint8_t> packed;
        if (!deflateBest(body, packed)) return std::string();
        const uint32_t crc = crcOf(body);
        std::vector<uint8_t> payload = {static_cast<uint8_t>(crc), static_cast<uint8_t>(crc >> 8), static_cast<uint8_t>(crc >> 16),
                                        static_cast<uint8_t>(crc >> 24)};
        payload.insert(payload.end(), packed.begin(), packed.end());
        return "MVR" + std::to_string(version) + "-" + base64urlEncode(payload);
    } catch (const std::exception&) {
        return std::string();
    }
}

bool levelFileToCode(const std::string& path, std::string& code, std::string& error, int version, const std::string& creator) {
    try {
        Level lv = loadLevel(path);
        if (!creator.empty()) {
            lv.raw["Creator"] = creator;
            lv.creator = creator;
        }
        code = encodeLevelCode(encodeBJson(levelToJson(lv)), version);
        if (code.empty()) { error = "That level could not be turned into a code."; return false; }
        return true;
    } catch (const std::exception& ex) {
        error = std::string("Could not read the level: ") + ex.what();
        return false;
    }
}

DecodedLevelCode decodeLevelCode(std::string_view text) {
    try {
        if (text.size() > kMaxLevelCodeChars * 2) return fail("That text is far too long to be a level code.");
        std::string code;
        code.reserve(text.size());
        for (char c : text)
            if (static_cast<unsigned char>(c) > ' ') code += c;  // chats wrap long lines: blanks and breaks do not count
        if (code.empty()) return fail("There is no code to read. Copy a level code first.");
        if (code.size() > kMaxLevelCodeChars) return fail("That code is too long to be a level.");
        if (code.size() < 6 || (code[0] != 'M' && code[0] != 'm') || (code[1] != 'V' && code[1] != 'v') ||
            (code[2] != 'R' && code[2] != 'r'))
            return fail("This is not a Multiverse Revival level code. It should start with MVR1- or MVR2-.");
        size_t at = 3;
        int version = 0;
        while (at < code.size() && std::isdigit(static_cast<unsigned char>(code[at])) && at < 8) version = version * 10 + (code[at++] - '0');
        if (at == 3 || at >= code.size() || code[at] != '-')
            return fail("This is not a Multiverse Revival level code. It should start with MVR1- or MVR2-.");
        if (version < 1) return fail("This is not a Multiverse Revival level code. It should start with MVR1- or MVR2-.");
        if (version > kLatestLevelCodeVersion)
            return fail("This code is from a newer game version (MVR" + std::to_string(version) + "). Update the game to open it.");

        std::vector<uint8_t> payload;
        size_t bad = 0;
        if (!base64urlDecode(std::string_view(code).substr(at + 1), payload, bad)) {
            if (bad == std::string::npos) return fail("The code is cut short. Copy the whole code again.");
            return fail("The code has a character that does not belong (position " + std::to_string(at + 1 + bad + 1) +
                        "). Copy the whole code again.");
        }
        if (payload.size() < 6) return fail("The code is cut short. Copy the whole code again.");
        const uint32_t want = payload[0] | (payload[1] << 8) | (payload[2] << 16) | (static_cast<uint32_t>(payload[3]) << 24);

        std::vector<uint8_t> body;
        bool tooBig = false;
        if (!inflateCapped(payload.data() + 4, payload.size() - 4, kMaxLevelFileBytes, body, tooBig))
            return fail(tooBig ? "The level inside this code is too big." : "The code is damaged or cut short. Copy it again.");
        if (crcOf(body) != static_cast<uint32_t>(want)) return fail("The code is damaged (its checksum does not match). Copy it again.");

        std::vector<uint8_t> file;
        json j;
        if (version == 1) {
            if (!codec::isNeoarcBJson(body)) return fail("The code does not hold a level.");
            j = json::from_msgpack(codec::bJsonPayload(body));
            file = std::move(body);
        } else {
            j = json::from_msgpack(body);
            if (!j.is_object()) return fail("The code does not hold a level.");
            if (!unpackTiles(j)) return fail("The code does not hold a valid level.");
            for (const char* k : kStandardNulls)
                if (!j.contains(k)) j[k] = nullptr;
            file = encodeBJson(j);
        }
        if (!j.is_object()) return fail("The code does not hold a level.");
        DecodedLevelCode d;
        const Level lv = levelFromJson(j, "level code");
        if (lv.widthTiles <= 0 || lv.heightTiles <= 0 || lv.tiles.size() != static_cast<size_t>(lv.widthTiles) * lv.heightTiles)
            return fail("The level inside this code is damaged.");
        d.info = infoOf(lv, j);
        d.ok = true;
        d.version = version;
        d.file = std::move(file);
        return d;
    } catch (const std::exception& ex) {
        return fail(std::string("The level inside this code is damaged (") + ex.what() + ").");
    } catch (...) {
        return fail("The level inside this code is damaged.");
    }
}

FileResult saveDecodedLevel(const DecodedLevelCode& d, const std::string& myDir) {
    FileResult r;
    if (!d.ok || d.file.empty()) { r.error = "There is no level to save."; return r; }
    try {
        std::string stem = sanitizeLevelName(d.info.title);
        if (stem.empty()) stem = "Shared level";
        fs::create_directories(myDir);
        // A code carries the original's bJson (what the server and older Revival builds read); in MyLevels it is a new
        // save, so it lands as .mmr with the very same level JSON (#122).
        const std::string path = uniqueLevelPath(myDir, stem, levelfile::kMmrExt);
        if (!codec::isNeoarcBJson(d.file)) { r.error = "The code does not hold a level."; return r; }
        const std::vector<uint8_t> bytes = encodeMmr(json::from_msgpack(codec::bJsonPayload(d.file)));
        // The same safe write as every level save (atomic, backup kept): a crash mid-write never leaves half a file.
        if (!vfs::writeFileSafe(path, bytes.data(), bytes.size())) { r.error = "Could not write " + path; return r; }
        r.ok = true;
        r.path = path;
    } catch (const std::exception& ex) {
        r.error = std::string("Could not save: ") + ex.what();
    }
    return r;
}

bool exportLevelFile(const std::string& src, const std::string& dst, std::string& error) {
    try {
        saveLevel(loadLevel(src), dst);
        return true;
    } catch (const std::exception& ex) {
        error = ex.what();
        return false;
    }
}

bool exportClassicFile(const std::string& src, const std::string& dst, std::string& note, std::string& error) {
    try {
        note = compat::classicNote(compat::exportClassic(loadLevel(src), dst));
        return true;
    } catch (const std::exception& ex) {
        error = ex.what();
        return false;
    }
}

bool exportOldMapFile(const std::string& src, const std::string& dst, std::string& note, std::string& error) {
    try {
        note = compat::classicNote(compat::exportOldMap(loadLevel(src), dst).report, "older versions");
        return true;
    } catch (const std::exception& ex) {
        error = ex.what();
        return false;
    }
}

FileResult importLevelFile(const std::string& src, const std::string& myDir) {
    FileResult r;
    try {
        const Level lv = loadLevel(src);
        std::string stem = sanitizeLevelName(fs::path(src).stem().string());
        if (stem.empty()) stem = "Imported level";
        fs::create_directories(myDir);
        const std::string path = uniqueLevelPath(myDir, stem, levelfile::kMmrExt);  // a new save: .mmr (#122)
        saveLevel(lv, path);
        r.ok = true;
        r.path = path;
    } catch (const std::exception& ex) {
        r.error = std::string("That file is not a level: ") + ex.what();
    }
    return r;
}

std::string compatibleStyle(const std::string& source) {
    if (source == "SMA4Atlantis") return "SMA4";
    if (source == "SMB3Reborn") return "SMB3";
    if (source == "SMB2Restored") return "SMB2";
    if (source == "NSMBReloaded") return "NSMBR";
    return {};
}

FileResult saveStyleCopy(const std::string& src, const std::string& myDir, const std::string& source) {
    FileResult r;
    try {
        const auto target = compatibleStyle(source);
        Level lv = loadLevel(src);
        bool changed = false;
        auto replace = [&](auto& area) {
            if (target.empty() || !area.is_object() || !area.contains("GameTheme") || area.at("GameTheme") != source) return;
            area["GameTheme"] = target;
            area.erase("GameThemeUUID");
            if (area.contains("Theme")) {
                if (target == "SMA4" && area.at("Theme") == "AirShipInside") area["Theme"] = "InsideAirship";
                if (target == "NSMBR" && area.at("Theme") == "Mountain") area["Theme"] = "Overworld";
            }
            changed = true;
        };
        replace(lv.raw);
        if (auto subs = lv.raw.find("SubStage"); subs != lv.raw.end() && subs->is_array())
            for (auto& area : *subs) replace(area);
        if (!changed) {
            r.error = "This level has no matching style to replace.";
            return r;
        }
        const auto stem = sanitizeLevelName(fs::path(src).stem().string() + " (" + target + ")");
        fs::create_directories(myDir);
        r.path = uniqueLevelPath(myDir, stem, levelfile::kMmrExt);
        saveLevel(lv, r.path);
        r.ok = true;
    } catch (const std::exception& e) {
        r.error = std::string("Could not save a copy: ") + e.what();
    }
    return r;
}

}  // namespace mvr
