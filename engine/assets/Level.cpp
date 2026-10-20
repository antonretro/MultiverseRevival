#include "engine/assets/Level.h"
#include "engine/assets/Codec.h"
#include <stdexcept>

namespace mvr {

using nlohmann::json;

static json parseLevelFile(const std::vector<uint8_t>& bytes) {
    if (codec::isNeoarcBJson(bytes)) return json::from_msgpack(codec::bJsonPayload(bytes));
    std::string text = codec::isNeoarcEncrypted(bytes) ? codec::decryptNeoarcJson(bytes)
                                                       : std::string(bytes.begin(), bytes.end());
    if (text.size() >= 3 && static_cast<uint8_t>(text[0]) == 0xEF) text.erase(0, 3);  // UTF-8 BOM
    return json::parse(text);
}

// 2019 format: "2696x0,21x121,…" (count x tile id)
static std::vector<uint16_t> decodeRunLength(const std::string& s) {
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
            out.insert(out.end(), static_cast<size_t>(count), id);
        }
        i = comma + 1;
    }
    return out;
}

// 2025 format: base64(zlib(uint16 little-endian ids))
static std::vector<uint16_t> decodeCompressed16(const std::string& s) {
    std::vector<uint8_t> raw = codec::zlibInflate(codec::base64Decode(s));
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

Level loadLevel(const std::string& path) {
    Level lv;
    lv.path = path;
    lv.raw = parseLevelFile(codec::readFile(path));
    const json& j = lv.raw;

    lv.version = str(j, "Version");
    lv.title = str(j, "Title");
    lv.creator = str(j, "Creator");
    lv.gameTheme = str(j, "GameTheme");
    lv.theme = str(j, "Theme");
    lv.backgroundColor = integer(j, "BackgroundColor", -1);

    const int pagesX = integer(j, "MaxPage", 16);
    const int pagesY = integer(j, "MaxVerticalPage", 1);
    lv.widthTiles = pagesX * Level::kPageTiles;
    lv.heightTiles = pagesY * Level::kPageTiles;

    std::string td = str(j, "TileData");
    lv.tiles = (td.find('x') != std::string::npos && td.find(',') != std::string::npos) ? decodeRunLength(td)
                                                                                        : decodeCompressed16(td);
    const size_t expected = static_cast<size_t>(lv.widthTiles) * lv.heightTiles;
    if (lv.tiles.size() != expected)
        throw std::runtime_error("TileData has " + std::to_string(lv.tiles.size()) + " tiles, expected " +
                                 std::to_string(expected) + " (" + path + ")");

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
            lv.objects.push_back(p);
        }
    }
    return lv;
}

}  // namespace mvr
