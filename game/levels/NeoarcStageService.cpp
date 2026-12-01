#include "game/levels/NeoarcStageService.h"
#include <cctype>
#include <chrono>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>
#include "game/levels/ServerList.h"
#include "game/profile/NameFilter.h"

namespace mvr {
namespace fs = std::filesystem;
using nlohmann::json;

namespace {

int64_t steadySeconds() {
    return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

std::string readFile(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

bool writeFile(const fs::path& p, const std::string& bytes) {
    std::error_code ec;
    fs::create_directories(p.parent_path(), ec);
    const fs::path tmp = p.string() + ".part";
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        f.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        if (!f) return false;
    }
    fs::rename(tmp, p, ec);
    if (ec) { fs::remove(tmp, ec); return false; }
    return true;
}

std::string str(const json& j, const char* k) { return j.contains(k) && j[k].is_string() ? j[k].get<std::string>() : std::string(); }

// The file extension of a picture URL (".png" / ".jpg" / ".jpeg" / ".gif" / ".webp"), ".png" when unclear.
std::string pictureExt(const std::string& url) {
    std::string path = url.substr(0, url.find('?'));
    const size_t dot = path.rfind('.');
    std::string ext = dot == std::string::npos ? std::string() : path.substr(dot);
    for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".gif" || ext == ".webp" ? ext : ".png";
}

bool allDigits(const std::string& s) {
    if (s.empty() || s.size() > 19) return false;  // fits uint64
    for (char c : s)
        if (c < '0' || c > '9') return false;
    return true;
}

}  // namespace

NeoarcStageService::NeoarcStageService(std::string baseUrl, std::string cacheDir, Fetch fetch, int timeoutMs)
    : base_(std::move(baseUrl)), cacheDir_(std::move(cacheDir)), fetch_(std::move(fetch)), timeoutMs_(timeoutMs) {
    while (!base_.empty() && base_.back() == '/') base_.pop_back();
    if (!fetch_)  // every backend sends the generic "MultiverseRevival/1.0" User-Agent
        fetch_ = [](const std::string& url, int ms) { return net::httpRequest("GET", url, "", {}, ms); };
    worker_ = std::thread([this] { pictureWorker(); });
}

NeoarcStageService::~NeoarcStageService() {
    {
        std::lock_guard<std::mutex> lock(mu_);
        stop_ = true;
    }
    cv_.notify_all();
    if (worker_.joinable()) worker_.join();
}

int NeoarcStageService::jumpCount(const json& reactions) {
    json r = reactions;
    if (r.is_string()) r = json::parse(r.get<std::string>(), nullptr, false);  // the live list stores the object as a string
    if (!r.is_object() || !r.contains("jump") || !r["jump"].is_number_integer()) return 0;
    const int64_t n = r["jump"].get<int64_t>();
    return n < 0 ? 0 : n > 1000000 ? 1000000 : static_cast<int>(n);
}

bool NeoarcStageService::looksLikeLevel(const std::string& b) {
    static const std::string kMagic = "Neoarc's bJson v0.1|";
    if (b.compare(0, kMagic.size(), kMagic) == 0) return true;
    const size_t first = b.find_first_not_of(" \t\r\n\xEF\xBB\xBF");
    return first != std::string::npos && b[first] == '{';  // the 2019 .map JSON text
}

std::string NeoarcStageService::creditPath(const std::string& levelPath) { return levelPath + ".credit.json"; }

bool NeoarcStageService::parseList(const std::string& text, std::vector<Entry>& out) {
    const json j = json::parse(text, nullptr, false);
    if (!j.is_array()) return false;
    for (const json& t : j) {
        if (!t.is_object()) continue;
        Entry e;
        const std::string id = str(t, "thread_id");
        e.mapUrl = str(t, "main_map_file_url");
        if (!allDigits(id) || e.mapUrl.rfind("http", 0) != 0) continue;  // a forum post without a level file
        e.pictureUrl = str(t, "main_image_url");
        if (e.pictureUrl.rfind("http", 0) != 0) e.pictureUrl.clear();
        e.authorId = str(t, "author_id");
        StageMeta& s = e.meta;
        s.id = id;
        s.updatedId = static_cast<int64_t>(std::stoull(id) >> 22);  // a Discord snowflake: the top bits are the post time
        s.uploaded = static_cast<int64_t>(((std::stoull(id) >> 22) + 1420070400000ull) / 1000);  // Discord epoch -> unix seconds
        s.title = str(t, "title");
        s.creator = str(t, "author_name");
        if (s.title.empty() || namefilter::looksOffensive(s.title)) s.title = "Untitled level";
        if (s.title.size() > 64) s.title.resize(64);
        if (namefilter::looksOffensive(s.creator)) s.creator.clear();
        if (s.creator.size() > 32) s.creator.resize(32);
        s.creatorId = e.authorId;
        s.likes = jumpCount(t.contains("reactions") ? t["reactions"] : json());
        // Not shown (preset-message rule): description, reaction emoji, avatar.
        out.push_back(std::move(e));
    }
    return true;
}

bool NeoarcStageService::loadList(std::vector<Entry>& out, std::string& error, bool& fromCache) {
    fromCache = false;
    const fs::path cache = fs::path(cacheDir_) / "stages.json";
    const net::HttpResponse r = fetch_(base_ + "/stages.json", timeoutMs_);
    if (r.ok()) {
        std::vector<Entry> list;
        if (parseList(r.body, list)) {
            writeFile(cache, r.body);  // for offline use; failure to save is not an error
            out = std::move(list);
            return true;
        }
        error = "neoarc's server sent something unexpected.";
    } else {
        error = r.status == 0 ? "Can't reach neoarc's server right now." : "neoarc's server said no (" + std::to_string(r.status) + ").";
    }
    std::error_code ec;
    if (fs::exists(cache, ec)) {
        std::vector<Entry> list;
        if (parseList(readFile(cache), list)) {
            out = std::move(list);
            fromCache = true;
            return true;
        }
    }
    return false;
}

bool NeoarcStageService::fetchList(std::vector<StageMeta>& out, std::string& error) {
    out.clear();
    {
        std::lock_guard<std::mutex> lock(mu_);
        if (fetchedAt_ != 0 && !list_.empty()) {  // once per session: the hub's reload calls forgetList() first
            for (const Entry& e : list_) out.push_back(e.meta);
            return true;
        }
    }
    std::vector<Entry> list;
    bool fromCache = false;
    if (!loadList(list, error, fromCache)) return false;
    std::lock_guard<std::mutex> lock(mu_);
    list_ = std::move(list);
    byId_.clear();
    for (size_t i = 0; i < list_.size(); ++i) byId_[list_[i].meta.id] = i;
    fetchedAt_ = fromCache ? 0 : steadySeconds();  // a cached list is tried again next time
    if (fromCache) notice_ = "Offline: showing the saved list from neoarc's server";
    for (const Entry& e : list_) out.push_back(e.meta);
    return true;
}

void NeoarcStageService::forgetList() {
    std::lock_guard<std::mutex> lock(mu_);
    if (fetchedAt_ != 0 && steadySeconds() - fetchedAt_ < kMinRefreshSeconds) return;  // gentle: keep a list under a minute old
    fetchedAt_ = 0;
}

std::string NeoarcStageService::takeListNotice() {
    std::lock_guard<std::mutex> lock(mu_);
    std::string n;
    n.swap(notice_);
    return n;
}

bool NeoarcStageService::entryFor(const std::string& id, Entry& out) {
    std::lock_guard<std::mutex> lock(mu_);
    const auto it = byId_.find(id);
    if (it == byId_.end()) return false;
    out = list_[it->second];
    return true;
}

bool NeoarcStageService::download(const StageMeta& stage, const std::string& destDir, std::string& outPath, std::string& error) {
    Entry e;
    if (!entryFor(stage.id, e)) { error = "That level is no longer on neoarc's server."; return false; }
    net::HttpResponse r = fetch_(e.mapUrl, timeoutMs_);
    if (!r.ok() || !looksLikeLevel(r.body)) {
        // Discord's file links expire after about a day: ask for the list again (once) and retry with the fresh link.
        {
            std::lock_guard<std::mutex> lock(mu_);
            fetchedAt_ = 0;
        }
        std::vector<StageMeta> ignored;
        std::string listError;
        if (!fetchList(ignored, listError) || !entryFor(stage.id, e)) {
            error = listError.empty() ? "That level is no longer on neoarc's server." : listError;
            return false;
        }
        r = fetch_(e.mapUrl, timeoutMs_);
    }
    if (r.status == 0) { error = tlsProblemMessage(r.error).empty() ? "Can't download right now. Try again later." : tlsProblemMessage(r.error); return false; }
    if (!r.ok()) { error = "The level file is not available (" + std::to_string(r.status) + ")."; return false; }
    if (r.body.size() > kMaxLevelBytes || !looksLikeLevel(r.body)) { error = "That download is not a level file."; return false; }
    outPath = downloadedPath(destDir, stage);
    if (!writeFile(outPath, r.body)) { error = "Could not save " + outPath; return false; }
    const json credit = {{"source", "neoarc"}, {"server", base_}, {"thread_id", stage.id}, {"title", stage.title},
                         {"author_name", stage.creator}, {"author_id", e.authorId},
                         {"downloaded", static_cast<int64_t>(std::time(nullptr))}};
    writeFile(creditPath(outPath), credit.dump(1));
    return true;
}

bool NeoarcStageService::like(const StageMeta&, int&, std::string& error) {
    error = "Likes come from reactions on neoarc's Discord.";
    return false;
}

bool NeoarcStageService::rate(const StageMeta&, int, double&, std::string& error) {
    error = "Not available on neoarc's server.";
    return false;
}

std::string NeoarcStageService::picturePath(const StageMeta& stage) {
    if (!pictures_) return {};
    Entry e;
    if (!entryFor(stage.id, e) || e.pictureUrl.empty()) return {};
    const fs::path file = fs::path(cacheDir_) / "pictures" / (stage.id + pictureExt(e.pictureUrl));
    std::error_code ec;
    if (fs::exists(file, ec)) return file.string();
    std::lock_guard<std::mutex> lock(mu_);
    if (!asked_.count(file.string())) {
        asked_[file.string()] = true;
        queue_.emplace_front(e.pictureUrl, file.string());  // newest request first: the cards on screen now
        if (queue_.size() > 64) {                            // a long scroll forgets the old ones (asked again later)
            asked_.erase(queue_.back().second);
            queue_.pop_back();
        }
        cv_.notify_one();
    }
    return {};
}

void NeoarcStageService::pictureWorker() {
    for (;;) {
        std::pair<std::string, std::string> job;
        {
            std::unique_lock<std::mutex> lock(mu_);
            cv_.wait(lock, [this] { return stop_ || !queue_.empty(); });
            if (stop_) return;
            job = queue_.front();
            queue_.pop_front();
        }
        if (!pictures_) continue;
        const net::HttpResponse r = fetch_(job.first, timeoutMs_);  // Discord's CDN, one at a time
        if (r.ok() && !r.body.empty() && r.body.size() <= kMaxPictureBytes) writeFile(job.second, r.body);
        std::this_thread::sleep_for(std::chrono::milliseconds(150));
    }
}

}  // namespace mvr
