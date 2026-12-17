#pragma once
#include <mutex>
#include <optional>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include "game/levels/StageService.h"

namespace mvr {

// What the game remembers about the player's own online levels, in MyLevels/.online.json (so it is backed up with the levels):
//  - clear proofs: "this exact version of the level was beaten" (the clear check). Keyed by the level code's CRC, so any edit
//    makes the old proof useless and the Upload button locks again.
//  - uploads: per level file name, the server id, the shareable code (XXX-XXX-XXX), the SECRET edit key (the only way to update
//    that level later: keep it with the level) and the version.
// Thread-safe: the upload runs on a worker thread.
struct ClearProof {
    int clearMs = 0;      // start to goal
    int frames = 0;       // fixed steps played
    int fps = 60;         // the game's fixed step rate
    std::string replay;   // optional: base64 of zlib(one input-bitmask byte per frame); "" = none
    int replayVersion = 1;
    bool alwaysRun = false;  // "always_run": played with Options > Always run (N-28); the replay holds the raw buttons
};

struct UploadRecord {
    int64_t id = 0;
    std::string shareCode, editKey;
    int version = 1;
    bool pending = false;  // waiting for a moderator (the server's "status": "pending"); cleared once ONLINE lists it
};

// The CRC32 a level code carries (8 lowercase hex digits), "" if `code` is not a level code. The server's clear proof refers to it.
std::string levelCodeCrc(const std::string& code);

class OnlineLevelStore {
public:
    explicit OnlineLevelStore(std::string path);  // missing file = empty

    // Clear check results (called by the clear-check play when the creator reaches the goal).
    void saveProof(const std::string& crc, const ClearProof& proof);
    std::optional<ClearProof> proof(const std::string& crc) const;
    // The proof as the JSON the server wants ({level_crc, clear_ms, frames, fps, replay?}); "" when there is none.
    std::string proofJson(const std::string& crc) const;

    std::optional<UploadRecord> upload(const std::string& levelKey) const;
    // Every upload of this player (the ONLINE tab's "Yours" / "My uploads").
    std::vector<UploadRecord> uploads() const;
    void saveUpload(const std::string& levelKey, const UploadRecord& rec);
    // ONLINE listed this code publicly: the upload is approved (the Pending pill goes).
    void markApproved(const std::string& shareCode);
    void renameLevel(const std::string& from, const std::string& to);  // keep the edit key when a level is renamed
    void forgetUpload(const std::string& levelKey);

private:
    void save() const;  // caller holds mu_
    std::string path_;
    mutable std::mutex mu_;
    nlohmann::json doc_;  // {"proofs": {crc: {...}}, "uploads": {levelKey: {...}}}
};

// One upload or update, start to finish (blocking: run it on a worker thread). Looks the level up in `store` by `levelKey`
// (its file name): no record = new upload, a record = update with its edit key. Needs a clear proof for exactly this code, or
// it refuses with a message to beat the level first. On success it saves the id, code and edit key and copies nothing.
bool runUpload(IStageService& svc, OnlineLevelStore& store, const std::string& levelKey, const std::string& levelCode,
               UploadResult& out, const std::string& thumbnailFile = "");

}  // namespace mvr
