#pragma once
#include <functional>
#include <string>
#include <nlohmann/json.hpp>
#include "game/editor/PixelArtEditor.h"
#include "game/objects/CustomBlock.h"

namespace mvr::customedit {

// The editor side of Custom Blocks (game/objects/CustomBlock.h; spec custom_blocks_spec.md): the level-JSON edits the "Custom blocks"
// panel makes, kept pure so tests can run them. Level keys (ours): "MVRCustomBlocks" [{Type 900..907, ...}], "MVRTileOverrides"
// {"<tile id>": "<picture ID>"}; pictures in the level's "Texture" list (the Pixel Art format).

// The MVRCustomBlocks entry of block `type` (900..907), made with the defaults when missing.
inline nlohmann::json& entry(nlohmann::json& level, int type) {
    nlohmann::json& list = level["MVRCustomBlocks"];
    if (!list.is_array()) list = nlohmann::json::array();
    for (nlohmann::json& o : list)
        if (o.is_object() && o.value("Type", 0) == type) return o;
    const CustomBlockDef d;
    list.push_back({{"Type", type}, {"Name", "Custom Block #" + std::to_string(type - CustomBlocks::kFirst + 1)},
                    {"BounceOnHit", d.bounceOnHit}, {"CanHurtPlayer", d.canHurtPlayer}, {"CanKillEnemy", d.canKillEnemy},
                    {"CanKillPlayer", d.canKillPlayer}, {"CollideWith", d.collideWith}, {"Friction", d.friction},
                    {"PixelArtID", d.pixelArtId}, {"Strength", d.strength}});
    return list.back();
}

// The keys the panel edits, in the original dialog's order (devlog screenshot) [doc].
inline const char* const kKeys[] = {"Name", "BounceOnHit", "CanHurtPlayer", "CanKillEnemy", "CanKillPlayer", "CollideWith", "Friction",
                                    "PixelArtID", "Strength"};

// The panel's working copy for block index 0..7: {"Block": i, the block's keys, "Action": 0}.
inline nlohmann::json viewOf(nlohmann::json& level, int block) {
    block = std::clamp(block, 0, 7);
    const nlohmann::json& e = entry(level, CustomBlocks::kFirst + block);
    nlohmann::json v = {{"Block", block}, {"Action", 0}};
    for (const char* k : kKeys) v[k] = e.contains(k) ? e[k] : nlohmann::json();
    return v;
}

// Writes the working copy's keys back into the level's entry for its block.
inline void applyView(nlohmann::json& level, const nlohmann::json& view) {
    nlohmann::json& e = entry(level, CustomBlocks::kFirst + std::clamp(view.value("Block", 0), 0, 7));
    for (const char* k : kKeys)
        if (view.contains(k) && !view[k].is_null()) e[k] = view[k];
}

// One tile's override picture ("" = none), and setting it by hand (the dialog's per-tile list; "" removes it).
inline std::string overrideOf(const nlohmann::json& level, int tile) {
    if (auto it = level.find("MVRTileOverrides"); it != level.end() && it->is_object())
        if (auto o = it->find(std::to_string(tile)); o != it->end() && o->is_string()) return o->get<std::string>();
    return {};
}
inline void setOverride(nlohmann::json& level, int tile, const std::string& picture) {
    nlohmann::json& o = level["MVRTileOverrides"];
    if (!o.is_object()) o = nlohmann::json::object();
    if (picture.empty()) o.erase(std::to_string(tile));
    else o[std::to_string(tile)] = picture;
}

// The rows of the dialog's left list: tile ids 0 .. lastTile, then the Custom Blocks 900-907 (devlog screenshot [doc]).
inline std::vector<int> listRows(int lastTile = 256) {
    std::vector<int> rows;
    for (int i = 0; i <= lastTile; ++i) rows.push_back(i);
    for (int i = CustomBlocks::kFirst; i <= CustomBlocks::kLast; ++i) rows.push_back(i);
    return rows;
}

// Removes every override and the TileSet_* pictures an earlier import made.
inline void clearOverrides(nlohmann::json& level) {
    level["MVRTileOverrides"] = nlohmann::json::object();
    if (auto it = level.find("Texture"); it != level.end() && it->is_array()) {
        nlohmann::json kept = nlohmann::json::array();
        for (const nlohmann::json& t : *it)
            if (!(t.is_object() && t.value("ID", std::string()).rfind("TileSet_", 0) == 0)) kept.push_back(t);
        *it = std::move(kept);
    }
}

// Import TileSet: replaces the earlier import with the cells of `sheet` that change a tile (cutTileSet). Returns how many tiles
// it overrides.
inline int importTileSet(nlohmann::json& level, const PixelArtImage& sheet, const std::function<bool(int, const PixelArtImage&)>& sameAsTheme) {
    clearOverrides(level);
    std::map<int, std::string> ov;
    const std::vector<PixelArtImage> cells = cutTileSet(sheet, sameAsTheme, ov);
    nlohmann::json& tex = level["Texture"];
    if (!tex.is_array()) tex = nlohmann::json::array();
    for (const PixelArtImage& c : cells) {
        pixelart::Bitmap b;
        b.w = c.width;
        b.h = c.height;
        b.px = c.rgba;
        tex.push_back(pixelart::makeEntry(c.id, b));
    }
    nlohmann::json& o = level["MVRTileOverrides"];
    for (const auto& [id, pic] : ov) o[std::to_string(id)] = pic;
    return static_cast<int>(cells.size());
}

}  // namespace mvr::customedit
