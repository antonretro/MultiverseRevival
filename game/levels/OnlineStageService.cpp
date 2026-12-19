#include "game/levels/OnlineStageService.h"
#include <ctime>
#include <condition_variable>
#include <chrono>
#include <thread>
#include <deque>
#include <map>
#include <set>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <SDL.h>
#include "engine/assets/Codec.h"
#include "engine/net/Http.h"
#include "game/levels/JsonGet.h"
#include "game/levels/LevelCode.h"
#include "game/levels/LevelLibrary.h"
#include "game/levels/ServerList.h"

namespace mvr {
namespace fs = std::filesystem;
using nlohmann::json;

struct OnlineStageService::Reply {
    bool ok = false;
    std::string error;  // player-facing, when !ok
    json body;          // parsed JSON (an object) for JSON replies
    std::string text;   // raw body
};

std::string OnlineStageService::offlineMessage() { return "Online levels coming soon: the level server is offline."; }

// Only visible stages request artwork. A single worker keeps network and file I/O off the renderer.
struct OnlineStageService::Pictures {
    using Clock = std::chrono::steady_clock;
    struct Request { std::string url, file; };
    std::mutex mutex;
    std::condition_variable cv;
    std::deque<Request> queue;
    std::set<std::string> pending, ready;
    std::map<std::string, Clock::time_point> retry;
    bool stop = false;
    const fs::path dir;
    std::thread worker;

    explicit Pictures(const std::string& path) : dir(path), worker([this]{ run(); }) {}
    ~Pictures() {
        { std::lock_guard lock(mutex); stop = true; }
        cv.notify_one();
        worker.join();
    }
    std::string request(const std::string& server, const StageMeta& stage) {
        if (!stage.hasPicture || stage.id.empty() || stage.id.size() > 20 ||
            stage.id.find_first_not_of("0123456789") != std::string::npos) return {};
        const std::string name = std::to_string(std::hash<std::string>{}(server)) + "_" + stage.id + "_" + std::to_string(stage.revision) + ".png";
        const std::string file = (dir / name).string();
        std::lock_guard lock(mutex);
        if (ready.count(file)) return file;
        if (pending.count(file) || queue.size() >= 24) return {};
        auto it = retry.find(file);
        if (it != retry.end() && it->second > Clock::now()) return {};
        pending.insert(file);
        queue.push_back({server + "/api/levels/" + stage.id + "/thumb.png", file});
        cv.notify_one();
        return {};
    }
    bool fetch(const Request& q) {
        std::error_code ec;
        if (fs::is_regular_file(q.file, ec) && fs::file_size(q.file, ec) > 0 && !ec) return true;
        const auto response = net::httpRequest("GET", q.url, "", {}, 2000);
        const auto& bytes = response.body;
        if (!response.ok() || bytes.size() < 33 || bytes.size() > 60*1024 ||
            bytes.compare(0, 8, "\x89PNG\r\n\x1a\n") != 0) return false;
        auto dim = [&](int i) {
            uint32_t n = 0;
            for (int k=0; k<4; ++k) n = (n<<8) | static_cast<unsigned char>(bytes[i+k]);
            return n;
        };
        if (dim(16)<8 || dim(16)>416 || dim(20)<8 || dim(20)>240) return false;
        fs::create_directories(dir, ec);
        if (ec) return false;
        const auto temp = q.file + ".part";
        std::ofstream out(temp, std::ios::binary);
        out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        out.close();
        if (!out) return false;
        fs::rename(temp, q.file, ec);
        return !ec;
    }
    void run() {
        std::unique_lock lock(mutex);
        while (true) {
            cv.wait(lock,[this]{return stop || !queue.empty();});
            if (stop) return;
            auto q = std::move(queue.front());
            queue.pop_front();
            lock.unlock();
            bool ok = false;
            try { ok = fetch(q); } catch (const std::exception&) {}
            lock.lock();
            pending.erase(q.file);
            if (ok) { ready.insert(q.file); retry.erase(q.file); }
            else retry[q.file] = Clock::now() + std::chrono::minutes(1);
        }
    }
};

OnlineStageService::~OnlineStageService() = default;

std::string OnlineStageService::picturePath(const StageMeta& stage) {
    return pictures_ && stage.hasPicture ? pictures_->request(base(), stage) : std::string();
}

OnlineStageService::OnlineStageService(std::string baseUrl, std::string deviceKey, int timeoutMs, std::string pictureDir)
    : base_(std::move(baseUrl)), key_(std::move(deviceKey)), timeoutMs_(timeoutMs) {
    if (!pictureDir.empty()) pictures_ = std::make_unique<Pictures>(pictureDir);
    while (!base_.empty() && base_.back() == '/') base_.pop_back();
}

OnlineStageService::Reply OnlineStageService::call(const std::string& method, const std::string& path, const std::string& body,
                                                   bool isJson) const {
    Reply r;
    std::vector<std::pair<std::string, std::string>> h;
    if (!key_.empty()) h.emplace_back("X-Device-Key", key_);
    if (!body.empty()) h.emplace_back("Content-Type", "application/json");
    const net::HttpResponse resp = net::httpRequest(method, base() + path, body, h, timeoutMs_);
    r.text = resp.body;
    if (resp.status == 0) {
        const std::string tls = tlsProblemMessage(resp.error);  // a bad certificate is not "offline": say so
        const bool timedOut = resp.error.find("timeout") != std::string::npos || resp.error.find("timed out") != std::string::npos;
        r.error = !tls.empty() ? tls : timedOut ? "The level server timed out." : offlineMessage();
        return r;
    }
    if (!resp.ok()) {
        const json j = json::parse(resp.body, nullptr, false);
        if (resp.status == 429) r.error = "Too many uploads today. Try again tomorrow.";
        else if (j.is_object() && j.contains("error") && j["error"].is_string()) r.error = j["error"].get<std::string>();
        else if (resp.status == 404) r.error = "Not found on the server.";
        else if (resp.status >= 500) r.error = "The level server had a problem. Try again later.";
        else r.error = "The server said no (" + std::to_string(resp.status) + ").";
        return r;
    }
    if (isJson) {
        r.body = json::parse(resp.body, nullptr, false);
        if (!r.body.is_object()) { r.error = "The level server sent something unexpected."; return r; }
    }
    r.ok = true;
    return r;
}

bool OnlineStageService::parseMeta(const json& l, StageMeta& s) {
    if (!l.is_object() || !l.contains("id") || !l["id"].is_number_integer()) return false;
    const int64_t id = l["id"].get<int64_t>();
    s.id = std::to_string(id);
    s.updatedId = id;  // ids rise with every upload: "Uploaded time" sorts by it
    s.title = jget(l, "title", std::string("Untitled"));
    s.creator = jget(l, "creator", std::string());
    s.comment = jget(l, "description", std::string());
    s.style = jget(l, "game_theme", std::string());
    s.theme = jget(l, "theme", std::string());
    s.shareCode = jget(l, "code", std::string());
    s.hasPicture = jget(l, "has_thumb", false);
    s.creatorIcon = jget(l, "creator_icon", std::string());
    if (l.contains("creator_bg") && l["creator_bg"].is_number_integer()) s.creatorBg = static_cast<uint32_t>(l["creator_bg"].get<int64_t>());
    s.likes = jget(l, "likes", 0);
    s.downloads = jget(l, "downloads", 0);
    s.revision = jget(l, "version", 1);
    if (l.contains("created") && l["created"].is_number()) s.uploaded = static_cast<int64_t>(l["created"].get<double>());
    return true;
}

void OnlineStageService::setBase(std::string baseUrl) {
    while (!baseUrl.empty() && baseUrl.back() == '/') baseUrl.pop_back();
    std::lock_guard<std::mutex> lock(creatorMu_);
    base_ = std::move(baseUrl);
}

std::string OnlineStageService::base() const {
    std::lock_guard<std::mutex> lock(creatorMu_);
    return base_;
}

void OnlineStageService::setCreator(std::string iconData, uint32_t bg, std::string playerName) {
    std::lock_guard<std::mutex> lock(creatorMu_);
    creatorIcon_ = std::move(iconData);
    creatorBg_ = bg;
    playerName_ = std::move(playerName);
}

bool OnlineStageService::parseList(const std::string& text, std::vector<StageMeta>& out) {
    const json j = json::parse(text, nullptr, false);
    if (!j.is_object() || !j.contains("levels") || !j["levels"].is_array()) return false;
    for (const json& l : j["levels"]) {
        StageMeta s;
        if (parseMeta(l, s)) out.push_back(std::move(s));
    }
    return true;
}

bool OnlineStageService::findByCode(const std::string& code, StageMeta& out, std::string& error) {
    std::string clean;
    for (char c : code)
        if (std::isalnum(static_cast<unsigned char>(c))) clean += c;
    if (clean.size() != 9) { error = "A level code has 9 letters and numbers, like ABC-DEF-GHJ."; return false; }
    const Reply r = call("GET", "/api/levels/by-code/" + clean, "", true);
    if (!r.ok) { error = r.error == "Not found on the server." ? "Level not available." : r.error; return false; }
    if (!parseMeta(r.body, out)) { error = "The level server sent something unexpected."; return false; }
    return true;
}

bool OnlineStageService::fetchList(std::vector<StageMeta>& out, std::string& error) {
    out.clear();
    constexpr int kPage = 100, kMaxPages = 5;  // the newest 500 levels; the hub sorts and searches them locally
    for (int page = 0; page < kMaxPages; ++page) {
        const Reply r = call("GET", "/api/levels?sort=new&icons=1&limit=" + std::to_string(kPage) + "&offset=" + std::to_string(page * kPage), "", false);
        if (!r.ok) {  // N-19: say why in the log (Android: logcat), not only in the hub's line
            SDL_Log("Online list page %d failed: %s", page, r.error.c_str());
            error = r.error;
            out.clear();
            return false;
        }
        const size_t before = out.size();
        if (!parseList(r.text, out)) {
            SDL_Log("Online list page %d: not a level list (%zu bytes, starts \"%.40s\")", page, r.text.size(), r.text.c_str());
            error = "The level server sent something unexpected.";
            out.clear();
            return false;
        }
        if (out.size() - before < static_cast<size_t>(kPage)) break;
    }
    SDL_Log("Online list: %zu levels", out.size());
    return true;
}

bool OnlineStageService::parseStagePacks(const std::string& text, std::vector<OnlinePack>& out) {
    const json j = json::parse(text, nullptr, false);
    if (!j.is_object() || !j.contains("stagepacks") || !j["stagepacks"].is_array()) return false;
    for (const json& p : j["stagepacks"]) {
        if (!p.is_object() || !p.contains("id") || !p["id"].is_number_integer()) continue;
        OnlinePack o;
        o.id = p["id"].get<int>();
        o.name = jget(p, "name", std::string());
        o.creator = jget(p, "creator", std::string());
        o.description = jget(p, "description", std::string());
        o.levels = jget(p, "levels", 0);
        o.downloads = jget(p, "downloads", 0);
        o.official = jget(p, "official", false);
        if (p.contains("thumb_level") && p["thumb_level"].is_number_integer()) o.thumbLevel = p["thumb_level"].get<int>();
        if (p.contains("styles") && p["styles"].is_array())
            for (const json& s : p["styles"])
                if (s.is_string()) o.styles.push_back(s.get<std::string>());
        if (o.name.empty() || o.levels <= 0) continue;
        out.push_back(std::move(o));
    }
    return true;
}

bool OnlineStageService::fetchStagePacks(std::vector<OnlinePack>& out, std::string& error) {
    out.clear();
    const Reply r = call("GET", "/api/stagepacks?sort=new&limit=100", "", false);
    if (!r.ok) { error = r.error; return false; }
    if (!parseStagePacks(r.text, out)) { error = "The level server sent something unexpected."; return false; }
    return true;
}

bool OnlineStageService::installStagePack(int id, const std::string& myDir, const std::function<void(int, int)>& progress,
                                          std::string& outDir, std::string& error) {
    const Reply r = call("GET", "/api/stagepacks/" + std::to_string(id) + "?install=1", "", true);
    if (!r.ok) { error = r.error; return false; }
    const json& stages = r.body.contains("stages") && r.body["stages"].is_array() ? r.body["stages"] : json::array();
    if (stages.empty()) { error = "That stage pack has no levels right now."; return false; }
    std::string name = sanitizeLevelName(jget(r.body, "name", std::string()));
    if (name.empty()) name = "Stage Pack " + std::to_string(id);
    // The folder (Beta 7 review): never wipe a folder that is not this same server pack installed before. A pack named
    // like the player's own pack, or like a reserved folder ("Downloaded"), gets "Name (2)", "Name (3)"...
    std::string low = name;
    for (char& c : low) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (low == "downloaded" || name.front() == '.') name = "Stage Pack " + name;
    auto sameInstall = [id](const fs::path& d) {
        std::ifstream f(d / "StagePack.json", std::ios::binary);
        if (!f) return false;
        const json pj = json::parse(f, nullptr, false);
        return jget(pj, "ServerPackId", 0) == id;
    };
    fs::path dir = fs::path(myDir) / name;
    for (int n = 2;; ++n) {
        std::error_code e0;
        if (!fs::exists(dir, e0) || sameInstall(dir)) break;
        if (n > 999) { error = "Too many folders named " + name + "."; return false; }
        dir = fs::path(myDir) / (name + " (" + std::to_string(n) + ")");
    }
    const fs::path part = fs::path(myDir) / (".installing " + std::to_string(id));  // nothing half-done shows in the list
    std::error_code ec;
    fs::remove_all(part, ec);
    fs::create_directories(part, ec);
    if (ec) { error = "Could not make the folder: " + ec.message(); return false; }
    json order = json::array();
    const int total = static_cast<int>(stages.size());
    for (int i = 0; i < total; ++i) {
        if (progress) progress(i, total);
        const json& s = stages[static_cast<size_t>(i)];
        if (!s.is_object() || !s.contains("id") || !s["id"].is_number_integer()) continue;
        const Reply c = call("GET", "/api/levels/" + std::to_string(s["id"].get<int>()) + "/code", "", false);
        if (!c.ok) { error = c.error; fs::remove_all(part, ec); return false; }
        const DecodedLevelCode d = decodeLevelCode(c.text);
        if (!d.ok) { error = "A level in that pack is damaged: " + d.error; fs::remove_all(part, ec); return false; }
        char num[8];
        std::snprintf(num, sizeof num, "%02d ", i + 1);
        std::string title = sanitizeLevelName(jget(s, "title", std::string()));
        const std::string stem = num + (title.empty() ? std::string("Stage") : title);
        std::ofstream f(part / (stem + ".sfmb_map"), std::ios::binary | std::ios::trunc);
        f.write(reinterpret_cast<const char*>(d.file.data()), static_cast<std::streamsize>(d.file.size()));
        if (!f) { error = "Could not save the stage pack (disk full?)."; fs::remove_all(part, ec); return false; }
        order.push_back(stem);
    }
    if (progress) progress(total, total);
    // The pack file the original reads (plain JSON, as v7.8 / 2019 "StagePack.json") plus our play order.
    json pj = {{"Name", jget(r.body, "name", name)}, {"Creator", jget(r.body, "creator", std::string())},
               {"InitialStage", order.empty() ? std::string() : order[0].get<std::string>()}, {"Stages", order},
               {"ServerPackId", id}};
    {
        std::ofstream f(part / "StagePack.json", std::ios::binary | std::ios::trunc);
        f << pj.dump(1, '\t');
        if (!f) { error = "Could not save the stage pack."; fs::remove_all(part, ec); return false; }
    }
    // This pack's own earlier install (see the folder choice above) may hold the player's edits (review): it is kept, moved
    // aside as ".backup <name> <time>" (dot folders never show in the lists), never deleted.
    if (std::error_code e1; fs::exists(dir, e1)) {
        const fs::path bak = fs::path(myDir) / (".backup " + dir.filename().string() + " " + std::to_string(std::time(nullptr)));
        fs::rename(dir, bak, ec);
        if (ec) { error = "Could not keep the old copy of the pack: " + ec.message(); fs::remove_all(part, ec); return false; }
    }
    fs::rename(part, dir, ec);
    if (ec) { error = "Could not finish the install: " + ec.message(); fs::remove_all(part, ec); return false; }
    outDir = dir.string();
    return true;
}

bool OnlineStageService::download(const StageMeta& stage, const std::string& destDir, std::string& outPath, std::string& error) {
    const Reply r = call("GET", "/api/levels/" + stage.id + "/code", "", false);
    if (!r.ok) { error = r.error; return false; }
    const DecodedLevelCode d = decodeLevelCode(r.text);
    if (!d.ok) { error = "That online level is damaged: " + d.error; return false; }
    try {
        fs::create_directories(destDir);
        outPath = downloadedPath(destDir, stage);
        std::ofstream f(outPath, std::ios::binary | std::ios::trunc);
        f.write(reinterpret_cast<const char*>(d.file.data()), static_cast<std::streamsize>(d.file.size()));
        if (!f) { error = "Could not write " + outPath; return false; }
    } catch (const std::exception& ex) {
        error = std::string("Could not save: ") + ex.what();
        return false;
    }
    return true;
}

bool OnlineStageService::like(const StageMeta& stage, int& newCount, std::string& error) {
    const Reply r = call("POST", "/api/levels/" + stage.id + "/like", "", true);
    if (!r.ok) { error = r.error; return false; }
    newCount = jget(r.body, "likes", stage.likes);
    return true;
}

bool OnlineStageService::rate(const StageMeta&, int, double&, std::string& error) {
    error = "Rating is not on the online server yet. Use Like.";
    return false;
}

bool OnlineStageService::report(const StageMeta& stage, const std::string& kind, const std::string& reason, std::string& error) {
    const Reply r = call("POST", "/api/levels/" + stage.id + "/report", json{{"kind", kind}, {"reason", reason}}.dump(), true);
    if (!r.ok) { error = r.error; return false; }
    return true;
}

bool OnlineStageService::uploadStagePack(const std::string& name, const std::vector<PackLevelKey>& levels, int& id, std::string& message) {
    json lv = json::array();
    for (const PackLevelKey& k : levels) lv.push_back({{"code", k.code}, {"edit_key", k.editKey}});
    json body = {{"name", name}, {"levels", lv}};
    {
        std::lock_guard<std::mutex> lock(creatorMu_);
        if (!playerName_.empty()) body["player_name"] = playerName_;
    }
    const Reply r = call("POST", "/api/stagepacks", body.dump(), true);
    if (!r.ok) {
        message = r.error;
        return false;
    }
    id = jget(r.body, "id", 0);
    message = jget(r.body, "status", std::string()) == "pending" ? "Uploaded! Waiting for approval - it appears in Find a stage pack once approved."
                                                                 : "Uploaded! It is in Find a stage pack now.";
    return true;
}

bool OnlineStageService::upload(const UploadRequest& req, UploadResult& out) {
    json body = {{"code", req.levelCode}, {"description", req.description}};
    if (!req.thumbnailPng.empty()) body["thumbnail"] = codec::base64Encode(req.thumbnailPng);
    std::string icon = req.creatorIcon, playerName;
    uint32_t iconBg = req.creatorBg;
    {
        std::lock_guard<std::mutex> lock(creatorMu_);
        if (icon.empty()) {
            icon = creatorIcon_;
            iconBg = creatorBg_;
        }
        playerName = playerName_;
    }
    if (!playerName.empty()) body["player_name"] = playerName;  // received / imported levels: the uploader's name
    if (!icon.empty()) {
        body["creator_icon"] = icon;
        body["creator_bg"] = iconBg;
    }
    const json proof = json::parse(req.proofJson, nullptr, false);
    if (proof.is_object()) body["proof"] = proof;
    const bool update = req.updateId > 0;
    if (update) body["edit_key"] = req.editKey;
    const Reply r = call("POST", update ? "/api/levels/" + std::to_string(req.updateId) + "/update" : "/api/levels", body.dump(), true);
    if (!r.ok) { out.message = r.error; return false; }
    out.ok = true;
    out.id = jget(r.body, "id", int64_t{0});
    out.shareCode = jget(r.body, "code", std::string());
    out.editKey = jget(r.body, "edit_key", std::string());
    out.status = jget(r.body, "status", std::string());
    out.version = jget(r.body, "version", 1);
    // Beta 5 (Anthony): say plainly that a new level waits for a moderator, or the player thinks nothing happened.
    if (out.status == "pending")
        out.message = std::string(update ? "Updated" : "Uploaded") + "! Waiting for approval - it appears in Online once approved. Code " +
                      out.shareCode + ".";
    else
        out.message = (update ? "Updated to version " + std::to_string(out.version) + ". Code " : "Uploaded! Code ") + out.shareCode + ".";
    return true;
}

}  // namespace mvr
