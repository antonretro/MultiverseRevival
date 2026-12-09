// Release gate, phase 1 (load check): writes a level as Revival's loader parsed it, in the same JSON shape as
// tools/accuracy/parity/orig_dump.py writes the original Demo 2.1's parsed stage, so compare.py can diff them field by
// field. Read only: it calls mvr::loadLevel (engine/assets/Level.cpp) and mvr::levelFromJson for each "SubStage" entry,
// the same calls LevelViewer uses, and changes nothing.
//
//   mvr_parity_dump <level.sfmb_map> <out.json>
//   mvr_parity_dump --list <pairs.txt>        (one "<level>\t<out.json>" per line)
//
// Output keys: stage {W, H, MaxPage, MaxVerticalPage, Version, props}, tiles_b64 (uint16 LE, row-major),
// MapObject/Item/Enemy/EventObject/Vehicle/Helmet [{type, x, y, layer, props}] (Item: {index, type, props}),
// substages [same]. "props" = the object's keys as Revival keeps them (raw JSON, without Type/X/Y/Index).
#include "engine/assets/Codec.h"
#include "engine/assets/Level.h"
#include "game/objects/CustomEnemyPreset.h"
#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

using nlohmann::json;

namespace {

json stageJson(const mvr::Level& lv) {
    json out;
    const json& j = lv.raw;
    json st;
    st["W"] = lv.widthTiles;
    st["H"] = lv.heightTiles;
    st["MaxPage"] = lv.widthTiles / mvr::Level::kPageTiles;
    st["MaxVerticalPage"] = lv.heightTiles / mvr::Level::kPageTiles;
    st["Version"] = lv.version;
    // Stage keys as Revival holds them after loading: every scalar key of raw (loadLevel may have stamped AbilityFlag),
    // plus the modelled fields under the original's property names.
    json props = json::object();
    if (j.is_object())
        for (auto it = j.begin(); it != j.end(); ++it)
            if (!it->is_array() && !it->is_object() && !it->is_null() && it.key() != "TileData") props[it.key()] = *it;
    json modelled = json::object();
    modelled["Title"] = lv.title;
    modelled["Creator"] = lv.creator;
    modelled["GameTheme"] = lv.gameTheme;
    modelled["Theme"] = lv.theme;
    modelled["BackgroundColor"] = lv.backgroundColor;
    modelled["AbilityFlag"] = lv.abilityFlag;
    st["props"] = props;
    st["modelled"] = modelled;
    out["stage"] = st;

    std::vector<uint8_t> bytes(lv.tiles.size() * 2);
    for (size_t i = 0; i < lv.tiles.size(); ++i) {
        bytes[2 * i] = static_cast<uint8_t>(lv.tiles[i] & 0xFF);
        bytes[2 * i + 1] = static_cast<uint8_t>(lv.tiles[i] >> 8);
    }
    out["tiles_b64"] = mvr::codec::base64Encode(bytes);

    // lv.objects is built by refreshObjects in this group order, skipping non-object entries; walk raw the same way
    // so each PlacedObject gets its own raw keys.
    size_t k = 0;
    for (const char* group : {"MapObject", "Item", "Enemy", "EventObject", "Vehicle", "Helmet"}) {
        json list = json::array();
        auto it = j.is_object() ? j.find(group) : j.end();
        if (j.is_object() && it != j.end() && it->is_array()) {
            for (const json& o : *it) {
                if (!o.is_object()) continue;
                const mvr::PlacedObject& p = lv.objects.at(k++);
                json e;
                json props = json::object();
                for (auto pi = o.begin(); pi != o.end(); ++pi)
                    if (pi.key() != "Type" && pi.key() != "X" && pi.key() != "Y" && pi.key() != "Index") props[pi.key()] = *pi;
                // A custom enemy plays with its BehaviorPreset's forced fields, not the file's (CustomEnemyPreset.h, the
                // engine's own table): report the values the game uses, as the original's dump does after its init.
                if (p.type == 3068 && props.contains("BehaviorPreset") && props["BehaviorPreset"].is_number()) {
                    const json forced = mvr::behaviorPresetJson(props["BehaviorPreset"].get<int>());
                    for (auto fi = forced.begin(); fi != forced.end(); ++fi) props[fi.key()] = fi.value();
                }
                e["type"] = p.type;
                if (std::string(group) == "Item") {
                    e["index"] = o.contains("Index") ? o["Index"] : json(nullptr);
                } else {
                    e["x"] = p.x;
                    e["y"] = p.y;
                }
                e["layer"] = p.layer;
                e["props"] = props;
                list.push_back(e);
            }
        }
        out[group] = list;
    }
    return out;
}

int dumpOne(const std::string& in, const std::string& outPath) {
    json result;
    result["map"] = in;
    result["error"] = nullptr;
    try {
        mvr::Level lv = mvr::loadLevel(in);
        json main = stageJson(lv);
        for (auto it = main.begin(); it != main.end(); ++it) result[it.key()] = *it;
        json subs = json::array();
        if (auto s = lv.raw.find("SubStage"); s != lv.raw.end() && s->is_array()) {
            for (const json& sj : *s) {
                try {
                    mvr::Level sub = mvr::levelFromJson(sj, in);
                    json d = stageJson(sub);
                    d["name"] = sj.value("Name", std::string());
                    subs.push_back(d);
                } catch (const std::exception& e) {
                    subs.push_back(json{{"error", e.what()}});
                }
            }
        }
        result["substages"] = subs;
    } catch (const std::exception& e) {
        result["error"] = e.what();
    }
    std::ofstream f(outPath, std::ios::binary);
    f << result.dump(-1, ' ', false, json::error_handler_t::replace);
    return result["error"].is_null() ? 0 : 2;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc == 3 && std::string(argv[1]) == "--list") {
        std::ifstream list(argv[2]);
        std::string line;
        int bad = 0, n = 0;
        while (std::getline(list, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            const size_t tab = line.find('\t');
            if (tab == std::string::npos) continue;
            ++n;
            if (dumpOne(line.substr(0, tab), line.substr(tab + 1)) != 0) ++bad;
        }
        std::printf("parity_dump: %d levels, %d load errors\n", n, bad);
        return 0;
    }
    if (argc != 3) {
        std::fprintf(stderr, "usage: mvr_parity_dump <level> <out.json> | --list <pairs.txt>\n");
        return 1;
    }
    return dumpOne(argv[1], argv[2]);
}
