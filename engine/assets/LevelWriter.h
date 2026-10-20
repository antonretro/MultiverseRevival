#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include "engine/assets/Level.h"

// Writing levels in the newest original format (.sfmb_map, Demo 2.1), so the original game can open what the
// editor saves. Status: format confirmed by round-tripping the shipped levels (tests/level_writer_test.cpp).
namespace mvr {

// MessagePack the way the original files store it: objects with keys in sorted order (jsoncpp maps), integers in
// their smallest form, every float as float64 (0xcb), strings as str8/16/32.
std::vector<uint8_t> encodeMsgPack(const nlohmann::json& j);

// "Neoarc's bJson v0.1|" + MessagePack.
std::vector<uint8_t> encodeBJson(const nlohmann::json& j);

// TileData for .sfmb_map: base64(zlib(uint16 little-endian ids)).
std::string encodeTileData16(const std::vector<uint16_t>& tiles);

// The level's JSON with its current tiles and size written back. Levels from older versions are upgraded to the
// sfmb_map layout (16-bit TileData, Version "2.4").
nlohmann::json levelToJson(const Level& lv);

// Writes levelToJson(lv) as a .sfmb_map file. Throws std::runtime_error on failure.
void saveLevel(const Level& lv, const std::string& path);

}  // namespace mvr
