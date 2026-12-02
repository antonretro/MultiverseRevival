#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include "game/objects/PixelArt.h"

namespace mvr {

// Custom Blocks 900-907, tile overrides and Import TileSet (devlog "Manage Custom Blocks v0.1" / "Import TileSet from file v0.1";
// spec: side-session-notes custom_blocks_spec.md). No decomp has any of it and no level uses it, so the property names are from the
// devlog screenshots [doc] and the rest is ours [I]:
//   CollideWith  0 None, 1 Player, 2 Enemy, 3 Player & Enemy (default 3; only 3 is seen) [I]. One collision table serves every mover
//                here, so any non-zero value is solid for all of them [I, simplification].
//   Strength     0 Solid (never breaks), 1 Weak Brick (big Mario's head breaks it like a brick), 2 Hard [I].
//   Friction     1 = normal ground; below 1 it is slippery like ice [I].
//   BounceOnHit  hit from below it bumps (the brick bump, nothing comes out) [I].
//   CanHurtPlayer / CanKillPlayer / CanKillEnemy   touching it hurts / kills Mario, knocks an enemy out [I].
//   PixelArtID   its picture, from the level's "Texture" list (as Pixel Art) [doc name].
// Level keys (ours): "MVRCustomBlocks" [{Type 900..907, Name, the properties above}], "MVRTileOverrides" {"<tile id>": "<PixelArtID>"}.
struct CustomBlockDef {
    int type = 900;
    std::string name;
    bool bounceOnHit = false, canHurtPlayer = false, canKillEnemy = false, canKillPlayer = false;
    int collideWith = 3;
    float friction = 1.0f;
    std::string pixelArtId;
    int strength = 0;
};

struct CustomBlocks {
    static constexpr int kFirst = 900, kLast = 907;
    static bool isCustom(int id) { return id >= kFirst && id <= kLast; }

    std::array<CustomBlockDef, 8> defs{};
    std::map<int, std::string> overrides;  // tile id -> picture ID

    CustomBlocks() { reset(); }
    void reset() {
        for (int i = 0; i < 8; ++i) { defs[static_cast<size_t>(i)] = CustomBlockDef{}; defs[static_cast<size_t>(i)].type = kFirst + i;
                                      defs[static_cast<size_t>(i)].name = "Custom Block #" + std::to_string(i + 1); }
        overrides.clear();
    }
    const CustomBlockDef* def(int id) const { return isCustom(id) ? &defs[static_cast<size_t>(id - kFirst)] : nullptr; }
    bool solid(int id) const { const CustomBlockDef* d = def(id); return d && d->collideWith != 0; }

    void load(const nlohmann::json& level) {
        reset();
        if (auto it = level.find("MVRCustomBlocks"); it != level.end() && it->is_array())
            for (const auto& o : *it) {
                if (!o.is_object()) continue;
                const int type = o.value("Type", 0);
                if (!isCustom(type)) continue;
                CustomBlockDef& d = defs[static_cast<size_t>(type - kFirst)];
                auto b = [&](const char* k, bool& v) { if (auto f = o.find(k); f != o.end() && f->is_boolean()) v = f->get<bool>(); };
                if (auto f = o.find("Name"); f != o.end() && f->is_string()) d.name = f->get<std::string>();
                b("BounceOnHit", d.bounceOnHit);
                b("CanHurtPlayer", d.canHurtPlayer);
                b("CanKillEnemy", d.canKillEnemy);
                b("CanKillPlayer", d.canKillPlayer);
                if (auto f = o.find("CollideWith"); f != o.end() && f->is_number_integer()) d.collideWith = std::clamp(f->get<int>(), 0, 3);
                if (auto f = o.find("Friction"); f != o.end() && f->is_number()) d.friction = f->get<float>();
                if (auto f = o.find("PixelArtID"); f != o.end() && f->is_string()) d.pixelArtId = f->get<std::string>();
                if (auto f = o.find("Strength"); f != o.end() && f->is_number_integer()) d.strength = std::clamp(f->get<int>(), 0, 2);
            }
        if (auto it = level.find("MVRTileOverrides"); it != level.end() && it->is_object())
            for (auto o = it->begin(); o != it->end(); ++o) {
                if (!o.value().is_string() || o.value().get<std::string>().empty()) continue;
                try { overrides[std::stoi(o.key())] = o.value().get<std::string>(); } catch (...) {}
            }
    }

    // The picture a drawn tile uses instead of the sheet: a custom block's PixelArtID, else the tile's override ("" = none).
    std::string pictureFor(int id) const {
        if (const CustomBlockDef* d = def(id)) return d->pixelArtId;
        auto it = overrides.find(id);
        return it == overrides.end() ? std::string() : it->second;
    }
};

// Import TileSet: cut `sheet` into 16 x 16 cells, left to right and top to bottom (cell n = tile id n, the theme sheet's 16-wide
// layout). A cell is kept when it is not fully transparent and `sameAsTheme(id, cell)` says it differs from the theme's own
// tile; each kept cell becomes a picture "TileSet_<id>" and an entry in `overrides` [I].
inline std::vector<PixelArtImage> cutTileSet(const PixelArtImage& sheet, const std::function<bool(int, const PixelArtImage&)>& sameAsTheme,
                                             std::map<int, std::string>& overrides) {
    std::vector<PixelArtImage> out;
    constexpr int T = 16;
    if (sheet.width < T || sheet.height < T || sheet.rgba.size() < static_cast<size_t>(sheet.width) * sheet.height * 4) return out;
    const int cols = sheet.width / T, rows = sheet.height / T;
    for (int r = 0; r < rows; ++r)
        for (int c = 0; c < cols; ++c) {
            const int id = r * 16 + c;  // the 16-wide tile numbering, whatever the image's width
            if (c >= 16) continue;
            PixelArtImage cell;
            cell.id = "TileSet_" + std::to_string(id);
            cell.width = cell.height = T;
            cell.rgba.resize(T * T * 4);
            bool any = false;
            for (int y = 0; y < T; ++y) {
                const uint8_t* src = &sheet.rgba[(static_cast<size_t>(r * T + y) * sheet.width + static_cast<size_t>(c * T)) * 4];
                std::memcpy(&cell.rgba[static_cast<size_t>(y) * T * 4], src, T * 4);
                for (int x = 0; x < T && !any; ++x) any = src[x * 4 + 3] != 0;
            }
            if (!any || (sameAsTheme && sameAsTheme(id, cell))) continue;
            overrides[id] = cell.id;
            out.push_back(std::move(cell));
        }
    return out;
}

}  // namespace mvr
