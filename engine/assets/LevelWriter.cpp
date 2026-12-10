#include "engine/assets/LevelWriter.h"
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include "engine/assets/AbilityFlag.h"
#include "engine/assets/Codec.h"
#include "engine/assets/Level.h"
#include "engine/assets/LevelFormat.h"
#include "engine/platform/Vfs.h"

namespace mvr {

using nlohmann::json;

namespace {

void put8(std::vector<uint8_t>& o, uint8_t b) { o.push_back(b); }
void putBE(std::vector<uint8_t>& o, uint64_t v, int bytes) {
    for (int i = bytes - 1; i >= 0; --i) o.push_back(static_cast<uint8_t>(v >> (8 * i)));
}

void writeUnsigned(std::vector<uint8_t>& o, uint64_t v) {
    if (v < 0x80) put8(o, static_cast<uint8_t>(v));
    else if (v <= 0xff) { put8(o, 0xcc); putBE(o, v, 1); }
    else if (v <= 0xffff) { put8(o, 0xcd); putBE(o, v, 2); }
    else if (v <= 0xffffffffull) { put8(o, 0xce); putBE(o, v, 4); }
    else { put8(o, 0xcf); putBE(o, v, 8); }
}

void writeSigned(std::vector<uint8_t>& o, int64_t v) {
    if (v >= 0) { writeUnsigned(o, static_cast<uint64_t>(v)); return; }
    if (v >= -32) put8(o, static_cast<uint8_t>(v));
    else if (v >= INT8_MIN) { put8(o, 0xd0); putBE(o, static_cast<uint8_t>(v), 1); }
    else if (v >= INT16_MIN) { put8(o, 0xd1); putBE(o, static_cast<uint16_t>(v), 2); }
    else if (v >= INT32_MIN) { put8(o, 0xd2); putBE(o, static_cast<uint32_t>(v), 4); }
    else { put8(o, 0xd3); putBE(o, static_cast<uint64_t>(v), 8); }
}

void writeString(std::vector<uint8_t>& o, const std::string& s) {
    const size_t n = s.size();
    if (n < 32) put8(o, static_cast<uint8_t>(0xa0 | n));
    else if (n <= 0xff) { put8(o, 0xd9); putBE(o, n, 1); }
    else if (n <= 0xffff) { put8(o, 0xda); putBE(o, n, 2); }
    else { put8(o, 0xdb); putBE(o, n, 4); }
    o.insert(o.end(), s.begin(), s.end());
}

void writeLength(std::vector<uint8_t>& o, size_t n, uint8_t fix, uint8_t m16, uint8_t m32) {
    if (n < 16) put8(o, static_cast<uint8_t>(fix | n));
    else if (n <= 0xffff) { put8(o, m16); putBE(o, n, 2); }
    else { put8(o, m32); putBE(o, n, 4); }
}

void write(std::vector<uint8_t>& o, const json& j) {
    switch (j.type()) {
        case json::value_t::null: put8(o, 0xc0); break;
        case json::value_t::boolean: put8(o, j.get<bool>() ? 0xc3 : 0xc2); break;
        case json::value_t::number_unsigned: writeUnsigned(o, j.get<uint64_t>()); break;
        case json::value_t::number_integer: writeSigned(o, j.get<int64_t>()); break;
        case json::value_t::number_float: {
            const double d = j.get<double>();
            uint64_t bits;
            std::memcpy(&bits, &d, sizeof bits);
            put8(o, 0xcb);
            putBE(o, bits, 8);
            break;
        }
        case json::value_t::string: writeString(o, j.get_ref<const std::string&>()); break;
        case json::value_t::array:
            writeLength(o, j.size(), 0x90, 0xdc, 0xdd);
            for (const json& e : j) write(o, e);
            break;
        case json::value_t::object:
            writeLength(o, j.size(), 0x80, 0xde, 0xdf);
            for (auto it = j.begin(); it != j.end(); ++it) {  // nlohmann objects iterate in sorted key order
                writeString(o, it.key());
                write(o, it.value());
            }
            break;
        case json::value_t::binary: {
            const auto& b = j.get_binary();
            const size_t n = b.size();
            if (n <= 0xff) { put8(o, 0xc4); putBE(o, n, 1); }
            else if (n <= 0xffff) { put8(o, 0xc5); putBE(o, n, 2); }
            else { put8(o, 0xc6); putBE(o, n, 4); }
            o.insert(o.end(), b.begin(), b.end());
            break;
        }
        default: put8(o, 0xc0); break;
    }
}

}  // namespace

std::vector<uint8_t> encodeMsgPack(const json& j) {
    std::vector<uint8_t> out;
    write(out, j);
    return out;
}

std::vector<uint8_t> encodeBJson(const json& j) {
    static const char magic[] = "Neoarc's bJson v0.1|";
    std::vector<uint8_t> out(magic, magic + sizeof magic - 1);
    write(out, j);
    return out;
}

std::vector<uint8_t> encodeMmr(const json& j) {
    std::vector<uint8_t> out(levelfile::kMmrMagic, levelfile::kMmrMagic + sizeof levelfile::kMmrMagic - 1);
    if (!j.is_object()) {
        write(out, j);
        return out;
    }
    json doc = j;
    doc[levelfile::kMmrBlock] = {{"Format", levelfile::kMmrFormat}};
    write(out, doc);
    return out;
}

std::vector<uint8_t> encodeLevelFile(const json& j, const std::string& path) {
    return levelfile::isMmrPath(path) ? encodeMmr(j) : encodeBJson(j);
}

std::string encodeTileData16(const std::vector<uint16_t>& tiles) {
    std::vector<uint8_t> bytes;
    bytes.reserve(tiles.size() * 2);
    for (uint16_t t : tiles) {
        bytes.push_back(static_cast<uint8_t>(t & 0xff));
        bytes.push_back(static_cast<uint8_t>(t >> 8));
    }
    return codec::base64Encode(codec::zlibDeflate(bytes));
}

json levelToJson(const Level& lv) {
    json j = lv.raw.is_object() ? lv.raw : json::object();
    j["TileData"] = encodeTileData16(lv.tiles);
    j["MaxPage"] = lv.widthTiles / Level::kPageTiles;
    j["MaxVerticalPage"] = lv.heightTiles / Level::kPageTiles;
    // Ability cards: the stage's own AbilityFlag as a plain int, the type the original reads (Stage.c l.476, an int
    // setting). Absent stays absent (the stage keeps the default). The original editor always writes it [I]; we do not
    // invent a value for a stage that never had one.
    if (j.contains("AbilityFlag")) {
        if (auto f = ability::read(j)) j["AbilityFlag"] = *f;
        else j.erase("AbilityFlag");
    } else if (lv.abilityFlag >= 0) {  // set on the Level without raw (tests, generated stages)
        j["AbilityFlag"] = lv.abilityFlag;
    }
    // Version: "Neoarc's Mario Map vX.Y". Levels older than v2 (8-bit tiles) become v2.4, the newest seen in Demo 2.1
    // (91 of its 94 levels). Status: confirmed string (MarioMapEditor.exe and the shipped files).
    const std::string v = j.value("Version", std::string());
    const auto at = v.rfind('v');
    const double number = at == std::string::npos ? 0.0 : std::atof(v.c_str() + at + 1);
    if (number < 2.0) j["Version"] = "Neoarc's Mario Map v2.4";
    // Keys the original editor always writes: object lists (null when empty) and the editor's Design block.
    for (const char* list : {"Enemy", "EventObject", "Helmet", "Item", "MapObject", "SubStage", "Vehicle"}) {
        auto it = j.find(list);
        if (it == j.end() || (it->is_array() && it->empty())) j[list] = nullptr;
    }
    if (!j.contains("Design") || !j["Design"].is_object()) {
        j["Design"] = {{"Camera", {{"X", 0.0}, {"Y", 0.0}}},
                       {"PlayBot", {{"X", 40.0}, {"Y", static_cast<double>(lv.heightTiles * 16 - 3 * 16)}}}};
    }
    for (const char* key : {"Title", "Texture", "CustomEnemyTemplate"})
        if (!j.contains(key)) j[key] = key == std::string("Title") ? json("") : json(nullptr);
    return j;
}

void saveLevel(const Level& lv, const std::string& path) {
    const std::vector<uint8_t> bytes = encodeLevelFile(levelToJson(lv), path);
    // Save safety (Vfs.h): tmp + flush + rename, the previous readable copy kept as "<path>.bak".
    if (!vfs::writeFileSafe(path, bytes.data(), bytes.size(), [](std::string_view s) { return levelBytesReadable(s.data(), s.size()); }))
        throw std::runtime_error("cannot write " + path);
}

}  // namespace mvr
