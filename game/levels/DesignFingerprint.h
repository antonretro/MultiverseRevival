#pragma once
// Design fingerprint and the hidden "copied from" mark (ours, 1.0; docs/server_protocol.md section 6 "Upload originality").
// Anthony (2026-11-30): "you can't upload a level whose design already exists". A level copied from a built-in or downloaded
// level keeps a hidden MvrCopiedFrom block (source id + the source's fingerprint) so the upload check can refuse copies, even
// renamed or re-themed. The editor never shows or edits it; it rides along in Level::raw, so save / load keep it.
//
// The fingerprint is one small, dependency-free function so the server can use the same rule. Canonical form (version 1):
//   for the stage and then each SubStage in file order:
//     "S<index>|W<width>|H<height>\n"
//     every non-empty tile, row by row:            "T<x>,<y>,<id>\n"
//     every object of MapObject / Item / Enemy / EventObject / Vehicle / Helmet, as "O<Group>|<object JSON, keys sorted>\n",
//     the object lines sorted (placement order does not count)
//   hashed with 64-bit FNV-1a, written as 16 lower-case hex digits.
// Everything else (Title, Creator, Comment, theme / style, music, camera, MvrCopiedFrom) is not part of it.
#include <cstdint>
#include <string>
#include <nlohmann/json.hpp>

namespace mvr::design {

constexpr int kFingerprintVersion = 1;
constexpr const char* kCopiedFromKey = "MvrCopiedFrom";

// The canonical text the fingerprint hashes (tests and the server use it to compare two designs).
std::string canonicalDesign(const nlohmann::json& level);
// 16 hex digits of FNV-1a 64 over canonicalDesign(level).
std::string fingerprint(const nlohmann::json& level);
uint64_t fnv1a64(const std::string& s);

// The hidden mark (spec section 6 "Upload originality and remixes"): {"source": <id>, "title": <source Title>, "creator":
// <source Creator>, "fingerprint": <hex>, "version": 1}. Title and creator let "Remix of <title> by <creator>" show offline.
// Source ids: "official:<path under the data folder>" or "online:<uid>@<revision>".
nlohmann::json copiedFromBlock(const std::string& sourceId, const nlohmann::json& sourceLevel);
// Writes the mark into `copy` (the level JSON). A level that already carries one keeps the original source (a copy of a
// copy still points at the official level).
void markCopy(nlohmann::json& copy, const std::string& sourceId, const nlohmann::json& sourceLevel);
bool isCopy(const nlohmann::json& level);

}  // namespace mvr::design
