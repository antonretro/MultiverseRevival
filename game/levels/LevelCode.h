#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>
#include "game/levels/LevelLibrary.h"

namespace mvr {

// Level share codes: a whole level (with its sub-stages and every field the file holds) as one line of text that
// can be pasted into a chat. No server. Ours; the original has no such thing.
//
//   "MVR1-" + base64url( crc32(body) as 4 bytes little-endian + zlib(body) ),   body = the .sfmb_map file bytes
//   "MVR2-" the same, but body = the level JSON as MessagePack with every TileData stored as raw uint16 tiles
//           instead of base64(zlib(...)) (a second compression of already compressed data wastes space) and the
//           keys the writer adds anyway left out. Decodes back to the very same .sfmb_map bytes as MVR1 would.
// The prefix is the version. Decoding never throws and never crashes: a bad code gives ok = false and a readable
// error. Spaces and line breaks inside the code are ignored (chats wrap long lines).

constexpr size_t kMaxLevelCodeChars = 4u << 20;   // longest text that is even looked at
constexpr size_t kMaxLevelFileBytes = 16u << 20;  // longest level file a code may unpack to
constexpr int kLatestLevelCodeVersion = 2;

struct LevelCodeInfo {
    std::string title, creator, style, theme;
    int pagesW = 0, pagesH = 0;  // size in 16x16-tile pages
    int subStages = 0;
    std::string comment;         // the maker's comment, one of the fixed ones (LevelTags.h)
};

struct DecodedLevelCode {
    bool ok = false;
    std::string error;            // readable reason when !ok
    int version = 0;              // 1 or 2
    std::vector<uint8_t> file;    // the .sfmb_map bytes
    LevelCodeInfo info;
};

// File bytes of a .sfmb_map (as the writer produces them) -> code. Empty string when the bytes are not a readable level.
std::string encodeLevelCode(const std::vector<uint8_t>& sfmbMapBytes, int version = kLatestLevelCodeVersion);
// A level of any version (.map or .sfmb_map) -> code, through the level writer. False + error on a read problem.
// creator: non-empty = the code says this Creator (the uploader's profile name: a level goes online under the player's
// name, never one typed into the file such as "Nintendo"). The clear proof and the upload must pass the same one.
bool levelFileToCode(const std::string& path, std::string& code, std::string& error, int version = kLatestLevelCodeVersion,
                     const std::string& creator = {});

DecodedLevelCode decodeLevelCode(std::string_view text);

// Writes a decoded code into <myDir> as "<title>.mmr" (numbered when taken; same level JSON, #122). Never overwrites.
FileResult saveDecodedLevel(const DecodedLevelCode& d, const std::string& myDir);
// Writes any level (.mmr / .map / .sfmb_map) to `dst` in the format dst's extension names, nothing stripped. "" = ok.
bool exportLevelFile(const std::string& src, const std::string& dst, std::string& error);
// "Export for classic (2.1)" (#122): any level to `dst` as the original's .sfmb_map with Revival-only data stripped
// (compat::exportClassic); `note` gets the player-facing "Removed for 2.1: ..." line.
bool exportClassicFile(const std::string& src, const std::string& dst, std::string& note, std::string& error);
// "Export for older versions (.map)" (GH-79): the same for the releases before 2.1 (compat::exportOldMap).
bool exportOldMapFile(const std::string& src, const std::string& dst, std::string& note, std::string& error);
// Copies a .mmr / .map / .sfmb_map into myDir under its own name (numbered when taken), normalised to .mmr.
FileResult importLevelFile(const std::string& src, const std::string& myDir);

// Only hand-tested pairs, with the exact destination installed. Empty means no suggestion.
std::string compatibleStyle(const std::string& source);
FileResult saveStyleCopy(const std::string& src, const std::string& myDir, const std::string& source);

}  // namespace mvr
