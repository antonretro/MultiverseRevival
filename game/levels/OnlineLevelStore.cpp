#include "game/levels/OnlineLevelStore.h"
#include "engine/assets/LevelFormat.h"
#include "engine/platform/Vfs.h"
#include "game/levels/LevelCode.h"
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>

namespace mvr {
namespace fs = std::filesystem;
using nlohmann::json;

std::string levelCodeCrc(const std::string& code) {
    // "MVR2-" + base64url(crc32 LE (4 bytes) + zlib data): the first 8 characters hold the CRC.
    std::string c;
    for (char ch : code)
        if (static_cast<unsigned char>(ch) > ' ') c += ch;
    const size_t dash = c.find('-');
    if (c.size() < 4 || (c[0] != 'M' && c[0] != 'm') || dash == std::string::npos || dash > 8 || c.size() < dash + 9) return {};
    auto val = [](char ch) -> int {
        if (ch >= 'A' && ch <= 'Z') return ch - 'A';
        if (ch >= 'a' && ch <= 'z') return ch - 'a' + 26;
        if (ch >= '0' && ch <= '9') return ch - '0' + 52;
        if (ch == '-') return 62;
        if (ch == '_') return 63;
        return -1;
    };
    uint8_t b[6];
    for (int i = 0; i < 2; ++i) {
        int v[4];
        for (int k = 0; k < 4; ++k) {
            v[k] = val(c[dash + 1 + i * 4 + k]);
            if (v[k] < 0) return {};
        }
        const uint32_t x = (v[0] << 18) | (v[1] << 12) | (v[2] << 6) | v[3];
        b[i * 3] = static_cast<uint8_t>(x >> 16);
        b[i * 3 + 1] = static_cast<uint8_t>(x >> 8);
        b[i * 3 + 2] = static_cast<uint8_t>(x);
    }
    const uint32_t crc = b[0] | (b[1] << 8) | (b[2] << 16) | (static_cast<uint32_t>(b[3]) << 24);
    char out[9];
    std::snprintf(out, sizeof out, "%08x", crc);
    return out;
}

OnlineLevelStore::OnlineLevelStore(std::string path) : path_(std::move(path)) {
    std::ifstream f(path_, std::ios::binary);
    if (f) {
        std::stringstream ss;
        ss << f.rdbuf();
        doc_ = json::parse(ss.str(), nullptr, false);
    }
    if (!doc_.is_object()) doc_ = json::object();
    if (!doc_["proofs"].is_object()) doc_["proofs"] = json::object();
    if (!doc_["uploads"].is_object()) doc_["uploads"] = json::object();
}

void OnlineLevelStore::save() const {
    try {
        const fs::path p(path_);
        if (p.has_parent_path()) fs::create_directories(p.parent_path());
        // tmp + flush + rename in one step (Vfs.h): the old remove-then-rename could lose the file in between.
        vfs::writeFileAtomic(p, doc_.dump(2));
    } catch (const std::exception&) {}
}

void OnlineLevelStore::saveProof(const std::string& crc, const ClearProof& p) {
    std::lock_guard<std::mutex> lock(mu_);
    json j = {{"clear_ms", p.clearMs}, {"frames", p.frames}, {"fps", p.fps}, {"replay_version", p.replayVersion}};
    if (!p.replay.empty()) j["replay"] = p.replay;
    if (p.alwaysRun) j["always_run"] = true;
    doc_["proofs"][crc] = j;
    // Keep only the newest 50 proofs: older ones belong to versions that were edited away.
    json& proofs = doc_["proofs"];
    while (proofs.size() > 50) proofs.erase(proofs.begin());
    save();
}

std::optional<ClearProof> OnlineLevelStore::proof(const std::string& crc) const {
    std::lock_guard<std::mutex> lock(mu_);
    const auto it = doc_["proofs"].find(crc);
    if (it == doc_["proofs"].end() || !it->is_object()) return std::nullopt;
    ClearProof p;
    p.clearMs = it->value("clear_ms", 0);
    p.frames = it->value("frames", 0);
    p.fps = it->value("fps", 60);
    p.replay = it->value("replay", std::string());
    p.replayVersion = it->value("replay_version", 1);
    p.alwaysRun = it->value("always_run", false);
    if (p.clearMs <= 0 || p.frames <= 0) return std::nullopt;
    return p;
}

std::string OnlineLevelStore::proofJson(const std::string& crc) const {
    const auto p = proof(crc);
    if (!p) return {};
    json j = {{"level_crc", crc}, {"clear_ms", p->clearMs}, {"frames", p->frames}, {"fps", p->fps}};
    if (!p->replay.empty()) {
        j["replay"] = p->replay;
        j["replay_version"] = p->replayVersion;
        if (p->alwaysRun) j["always_run"] = true;  // the server keeps it with the replay (docs/server_api.md)
    }
    return j.dump();
}

std::optional<UploadRecord> OnlineLevelStore::upload(const std::string& key) const {
    std::lock_guard<std::mutex> lock(mu_);
    auto it = doc_["uploads"].find(key);
    // A level uploaded as "X.sfmb_map" and saved since as "X.mmr" (#122) is the same upload: its edit key still updates it.
    if (it == doc_["uploads"].end() || !it->is_object())
        if (const std::string old = levelfile::legacyKeyOf(key); !old.empty()) it = doc_["uploads"].find(old);  // "X.MMR" too
    if (it == doc_["uploads"].end() || !it->is_object()) return std::nullopt;
    UploadRecord r;
    r.id = it->value("id", int64_t{0});
    r.shareCode = it->value("code", std::string());
    r.editKey = it->value("edit_key", std::string());
    r.version = it->value("version", 1);
    r.pending = it->value("pending", false);
    if (r.id <= 0 || r.editKey.empty()) return std::nullopt;
    return r;
}

std::vector<UploadRecord> OnlineLevelStore::uploads() const {
    std::lock_guard<std::mutex> lock(mu_);
    std::vector<UploadRecord> out;
    const auto it = doc_.find("uploads");
    if (it == doc_.end() || !it->is_object()) return out;
    for (const auto& [key, v] : it->items()) {
        if (!v.is_object()) continue;
        UploadRecord r;
        r.id = v.value("id", int64_t{0});
        r.shareCode = v.value("code", std::string());
        r.version = v.value("version", 1);
        r.pending = v.value("pending", false);
        if (r.id > 0 && !r.shareCode.empty()) out.push_back(r);
    }
    return out;
}

void OnlineLevelStore::saveUpload(const std::string& key, const UploadRecord& r) {
    std::lock_guard<std::mutex> lock(mu_);
    doc_["uploads"][key] = {{"id", r.id}, {"code", r.shareCode}, {"edit_key", r.editKey}, {"version", r.version}, {"pending", r.pending}};
    // The record moves to the .mmr name (#122): the old "X.sfmb_map" entry of the same upload goes.
    if (const std::string old = levelfile::legacyKeyOf(key); !old.empty()) {
        const auto o = doc_["uploads"].find(old);
        if (o != doc_["uploads"].end() && o->is_object() && o->value("id", int64_t{0}) == r.id) doc_["uploads"].erase(old);
    }
    save();
}

void OnlineLevelStore::markApproved(const std::string& shareCode) {
    std::lock_guard<std::mutex> lock(mu_);
    bool changed = false;
    for (auto& [key, v] : doc_["uploads"].items())
        if (v.is_object() && v.value("code", std::string()) == shareCode && v.value("pending", false)) {
            v["pending"] = false;
            changed = true;
        }
    if (changed) save();
}

void OnlineLevelStore::renameLevel(const std::string& from, const std::string& to) {
    std::lock_guard<std::mutex> lock(mu_);
    const auto it = doc_["uploads"].find(from);
    if (it == doc_["uploads"].end() || from == to) return;
    doc_["uploads"][to] = *it;
    doc_["uploads"].erase(from);
    save();
}

void OnlineLevelStore::forgetUpload(const std::string& key) {
    std::lock_guard<std::mutex> lock(mu_);
    doc_["uploads"].erase(key);
    save();
}

bool runUpload(IStageService& svc, OnlineLevelStore& store, const std::string& levelKey, const std::string& levelCode,
               UploadResult& out, const std::string& thumbnailFile) {
    out = {};
    const std::string crc = levelCodeCrc(levelCode);
    const std::string proof = crc.empty() ? std::string() : store.proofJson(crc);
    if (proof.empty()) {
        out.message = "Beat your level in a clear check first. Any edit locks this again.";
        return false;
    }
    UploadRequest req;
    req.levelCode = levelCode;
    if (!thumbnailFile.empty()) {  // the card picture the hub already made; the server takes up to 60 KB
        std::ifstream f(thumbnailFile, std::ios::binary);
        if (f) {
            std::vector<uint8_t> png((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
            if (png.size() <= 60 * 1024) req.thumbnailPng = std::move(png);
        }
    }
    // The maker's comment goes along as the card's text: only one of the fixed ones (LevelTags.h), never free text.
    if (const DecodedLevelCode d = decodeLevelCode(levelCode); d.ok) req.description = d.info.comment;
    req.proofJson = proof;
    const auto rec = store.upload(levelKey);
    if (rec) {
        req.updateId = rec->id;
        req.editKey = rec->editKey;
    }
    if (!svc.upload(req, out)) return false;
    UploadRecord now;
    now.id = out.id ? out.id : (rec ? rec->id : 0);
    now.shareCode = out.shareCode.empty() && rec ? rec->shareCode : out.shareCode;
    now.editKey = out.editKey.empty() && rec ? rec->editKey : out.editKey;  // an update keeps the key
    now.version = out.version ? out.version : 1;
    now.pending = out.status == "pending";
    if (now.id > 0 && !now.editKey.empty()) store.saveUpload(levelKey, now);
    return true;
}

}  // namespace mvr
