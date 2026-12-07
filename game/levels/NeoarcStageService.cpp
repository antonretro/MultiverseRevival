#include "game/levels/NeoarcStageService.h"
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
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
    if (!fetch_)
        fetch_ = [](const std::string& url, int ms) { return net::httpRequest("GET", url, "", {}, ms); };  // every backend sends "MultiverseRevival/1.0"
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
        s.hasPicture = !e.pictureUrl.empty();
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

void NeoarcStageService::setList(std::vector<Entry> list) {
    list_ = std::move(list);
    byId_.clear();
    for (size_t i = 0; i < list_.size(); ++i) byId_[list_[i].meta.id] = i;
}

bool NeoarcStageService::fetchList(std::vector<StageMeta>& out, std::string& error) {
    out.clear();
    {
        std::lock_guard<std::mutex> lock(mu_);
        if (!list_.empty() && (fetchedAt_ != 0 || refreshing_ || savedFresh_)) {  // once per session: the hub's reload calls forgetList() first
            out.reserve(list_.size());
            for (const Entry& e : list_) out.push_back(e.meta);
            return true;
        }
    }
    // Speed (Anthony: "way way way faster"): the list saved last time opens at once (1.2 MB / 1600 levels took ~1.6 s from
    // the server); a list older than kCacheFreshSeconds is refreshed on the worker thread and the hub picks the new one up
    // through takeListUpdated().
    const fs::path cache = fs::path(cacheDir_) / "stages.json";
    std::error_code ec;
    bool reload = false;
    {
        std::lock_guard<std::mutex> lock(mu_);
        reload = reload_;
        reload_ = false;
    }
    if (!reload && fs::exists(cache, ec)) {
        std::vector<Entry> saved;
        if (parseList(readFile(cache), saved) && !saved.empty()) {
            const auto age = fs::file_time_type::clock::now() - fs::last_write_time(cache, ec);
            const bool fresh = !ec && age < std::chrono::seconds(kCacheFreshSeconds);
            std::lock_guard<std::mutex> lock(mu_);
            setList(std::move(saved));
            if (fresh) {
                savedFresh_ = true;  // used as it is; a reload (forgetList) still asks the server
            } else {
                fetchedAt_ = 0;
                refreshing_ = wantRefresh_ = true;
                cv_.notify_one();
            }
            out.reserve(list_.size());
            for (const Entry& e : list_) out.push_back(e.meta);
            return true;
        }
    }
    std::vector<Entry> list;
    bool fromCache = false;
    if (!loadList(list, error, fromCache)) return false;
    std::lock_guard<std::mutex> lock(mu_);
    setList(std::move(list));
    fetchedAt_ = fromCache ? 0 : steadySeconds();  // a cached list is tried again next time
    if (fromCache) notice_ = "Offline: showing the saved list from neoarc's server";
    out.reserve(list_.size());
    for (const Entry& e : list_) out.push_back(e.meta);
    return true;
}

std::string NeoarcStageService::thumbPath(const std::string& id) const {
    return (fs::path(cacheDir_) / "pictures" / (id + ".small.png")).string();
}

std::string NeoarcStageService::localLevelFile(const StageMeta& stage) const {
    const std::string p = levelCachePath(stage.id);
    std::error_code ec;
    return !p.empty() && std::filesystem::exists(p, ec) ? p : std::string();
}

std::string NeoarcStageService::levelCachePath(const std::string& id) const {
    return (fs::path(cacheDir_) / "levels" / (id + ".level")).string();
}

void NeoarcStageService::prefetch(const StageMeta& stage) {
    std::lock_guard<std::mutex> lock(mu_);
    if (levelAsked_.count(stage.id)) return;
    const auto it = byId_.find(stage.id);
    if (it == byId_.end()) return;
    levelAsked_.insert(stage.id);
    std::error_code ec;
    const std::string file = levelCachePath(stage.id);
    if (fs::exists(file, ec)) return;
    levelQueue_.push_front({stage.id, list_[it->second].mapUrl, file});
    if (levelQueue_.size() > 8) {  // only the last few the player looked at
        levelAsked_.erase(levelQueue_.back().id);
        levelQueue_.pop_back();
    }
    cv_.notify_one();
}

// Decodes a downloaded picture and saves it shrunk to fit kThumbW x kThumbH (the hub then loads a small PNG on the main
// thread instead of decoding an 80 KB+ forum picture there). Worker thread only: no renderer involved.
bool NeoarcStageService::makeThumb(const std::string& bytes, const std::string& thumb) {
    SDL_RWops* rw = SDL_RWFromConstMem(bytes.data(), static_cast<int>(bytes.size()));
    SDL_Surface* src = rw ? IMG_Load_RW(rw, 1) : nullptr;
    if (!src) return false;
    const float k = std::min(1.0f, std::min(static_cast<float>(kThumbW) / src->w, static_cast<float>(kThumbH) / src->h));
    const int w = std::max(1, static_cast<int>(src->w * k)), h = std::max(1, static_cast<int>(src->h * k));
    SDL_Surface* dst = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
    bool ok = false;
    if (dst) {
        SDL_SetSurfaceBlendMode(src, SDL_BLENDMODE_NONE);
        SDL_Surface* conv = SDL_ConvertSurfaceFormat(src, SDL_PIXELFORMAT_ARGB8888, 0);
        if (conv) {
            SDL_Rect to{0, 0, w, h};
            ok = SDL_BlitScaled(conv, nullptr, dst, &to) == 0;
            SDL_FreeSurface(conv);
        }
        std::error_code ec;
        fs::create_directories(fs::path(thumb).parent_path(), ec);
        ok = ok && IMG_SavePNG(dst, thumb.c_str()) == 0;
        SDL_FreeSurface(dst);
    }
    SDL_FreeSurface(src);
    return ok;
}

void NeoarcStageService::forgetList() {
    std::lock_guard<std::mutex> lock(mu_);
    if (fetchedAt_ != 0 && steadySeconds() - fetchedAt_ < kMinRefreshSeconds) return;  // gentle: keep a list under a minute old
    fetchedAt_ = 0;
    savedFresh_ = false;
    reload_ = true;  // the player asked: the server, not the saved list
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
    net::HttpResponse r;
    {  // fetched in the background while the row was focused (prefetch): no wait
        const std::string cached = readFile(levelCachePath(stage.id));
        if (!cached.empty() && cached.size() <= kMaxLevelBytes && looksLikeLevel(cached)) {
            r.status = 200;
            r.body = cached;
        }
    }
    if (r.body.empty()) r = fetch_(e.mapUrl, timeoutMs_);
    if (!r.ok() || !looksLikeLevel(r.body)) {
        // Discord's file links expire after about a day: ask for the list again (once) and retry with the fresh link.
        std::vector<Entry> fresh;
        std::string listError;
        bool fromCache = false;
        if (loadList(fresh, listError, fromCache) && !fromCache) {  // the server itself, never the saved list (old links)
            std::lock_guard<std::mutex> lock(mu_);
            setList(std::move(fresh));
            fetchedAt_ = steadySeconds();
        } else if (listError.empty()) {
            listError = "Can't reach neoarc's server right now.";
        }
        if (fromCache || !listError.empty() || !entryFor(stage.id, e)) {
            error = listError.empty() ? "That level is no longer on neoarc's server." : listError;
            return false;
        }
        r = fetch_(e.mapUrl, timeoutMs_);
    }
    if (r.status == 0) { error = tlsProblemMessage(r.error).empty() ? "Can't download right now. Try again later." : tlsProblemMessage(r.error); return false; }
    if (!r.ok()) { error = "The level file is not available (" + std::to_string(r.status) + ")."; return false; }
    if (r.body.size() > kMaxLevelBytes || !looksLikeLevel(r.body)) { error = "That download is not a level file."; return false; }
    writeFile(levelCachePath(stage.id), r.body);  // a second Play of the same level needs no network either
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

// Called for every card on screen (and one page ahead) every frame, so it must be cheap: a set lookup once the small picture
// is known to be on disk; the disk is checked once per level per session.
std::string NeoarcStageService::picturePath(const StageMeta& stage) {
    if (!pictures_) return {};
    const std::string thumb = thumbPath(stage.id);
    {
        std::lock_guard<std::mutex> lock(mu_);
        if (ready_.count(stage.id)) return thumb;
        if (asked_.count(stage.id)) return {};
        asked_[stage.id] = true;
    }
    std::error_code ec;
    if (fs::exists(thumb, ec)) {
        std::lock_guard<std::mutex> lock(mu_);
        ready_.insert(stage.id);
        return thumb;
    }
    std::lock_guard<std::mutex> lock(mu_);
    const auto it = byId_.find(stage.id);
    if (it == byId_.end() || list_[it->second].pictureUrl.empty()) return {};
    const std::string& url = list_[it->second].pictureUrl;
    const std::string big = (fs::path(cacheDir_) / "pictures" / (stage.id + pictureExt(url))).string();
    const bool haveBig = fs::exists(big, ec);  // saved full size by an older build: only shrink it
    queue_.push_front({stage.id, haveBig ? std::string() : url, big, thumb});  // newest request first: the cards on screen now
    if (queue_.size() > 64) {                                                   // a long scroll forgets the old ones
        asked_.erase(queue_.back().id);
        queue_.pop_back();
    }
    cv_.notify_one();
    return {};
}

// Called per visible card without a picture, every frame: set lookups only, the disk is checked once per level.
std::string NeoarcStageService::previewLevelFile(const StageMeta& stage, bool request) {
    if (!pictures_) return {};
    const std::string file = levelCachePath(stage.id);
    std::lock_guard<std::mutex> lock(mu_);
    const auto it = byId_.find(stage.id);
    if (it == byId_.end()) return {};
    if (previewReady_.count(stage.id)) return file;
    // The real picture wins: while one is still expected (a link, and no failure yet) nothing is generated.
    if (!list_[it->second].pictureUrl.empty() && !picFailed_.count(stage.id)) return {};
    if (!previewAsked_.count(stage.id)) {
        std::error_code ec;
        if (fs::exists(file, ec)) {  // downloaded before (Play, prefetch): no network needed
            previewAsked_.insert(stage.id);
            previewReady_.insert(stage.id);
            return file;
        }
        if (!request) return {};
        previewAsked_.insert(stage.id);
        previewQueue_.push_front({stage.id, list_[it->second].mapUrl, file});
        if (previewQueue_.size() > kMaxPreviewQueue) {  // a long scroll forgets the old ones (they may be asked again)
            previewAsked_.erase(previewQueue_.back().id);
            previewQueue_.pop_back();
        }
        cv_.notify_one();
    }
    return {};
}

void NeoarcStageService::pictureWorker() {
    for (;;) {
        enum { kRefresh, kLevel, kPicture, kPreview } kind = kPicture;
        LevelJob level;
        PicJob pic;
        {
            std::unique_lock<std::mutex> lock(mu_);
            cv_.wait(lock, [this] { return stop_ || wantRefresh_ || !levelQueue_.empty() || !queue_.empty() || !previewQueue_.empty(); });
            if (stop_) return;
            if (wantRefresh_) {
                wantRefresh_ = false;
                kind = kRefresh;
            } else if (!levelQueue_.empty()) {
                kind = kLevel;
                level = levelQueue_.front();
                levelQueue_.pop_front();
            } else if (queue_.empty()) {  // pictures first; previews only when nothing else waits
                kind = kPreview;
                level = previewQueue_.front();
                previewQueue_.pop_front();
            } else {
                kind = kPicture;
                pic = queue_.front();
                queue_.pop_front();
            }
        }
        if (kind == kRefresh) {  // the saved list was old: ask the server once, swap the list in when it answers
            std::vector<Entry> list;
            std::string error;
            bool fromCache = false;
            const bool ok = loadList(list, error, fromCache) && !fromCache;
            std::lock_guard<std::mutex> lock(mu_);
            refreshing_ = false;
            fetchedAt_ = steadySeconds();  // either way: not again for a while (gentle)
            if (ok) {
                setList(std::move(list));
                listUpdated_ = true;
            } else {
                notice_ = "Offline: showing the saved list from neoarc's server";
                listUpdated_ = true;  // the hub shows the notice
            }
            continue;
        }
        if (kind == kLevel) {  // Play is instant: the file is already here
            const net::HttpResponse r = fetch_(level.url, timeoutMs_);
            if (r.ok() && r.body.size() <= kMaxLevelBytes && looksLikeLevel(r.body)) writeFile(level.file, r.body);
            continue;  // an expired link is refreshed by download() when the player really plays it
        }
        if (kind == kPreview) {  // a level file for a card without a picture: one request, the expired-link refresh once
            std::error_code ec;
            bool ok = fs::exists(level.file, ec);
            std::string url = level.url;
            for (int attempt = 0; attempt < 2 && !ok && pictures_; ++attempt) {
                const net::HttpResponse r = fetch_(url, timeoutMs_);
                if (r.ok() && r.body.size() <= kMaxLevelBytes && looksLikeLevel(r.body)) {
                    ok = writeFile(level.file, r.body);
                    break;
                }
                if (attempt == 1) break;
                {  // Discord's links expire after about a day: ask the server's list again (gently, not within a minute)
                    std::lock_guard<std::mutex> lock(mu_);
                    if (fetchedAt_ != 0 && steadySeconds() - fetchedAt_ < kMinRefreshSeconds) break;
                }
                std::vector<Entry> fresh;
                std::string error;
                bool fromCache = false;
                const bool got = loadList(fresh, error, fromCache) && !fromCache;
                std::lock_guard<std::mutex> lock(mu_);
                if (!got) break;
                fetchedAt_ = steadySeconds();
                setList(std::move(fresh));
                const auto it = byId_.find(level.id);
                if (it == byId_.end() || list_[it->second].mapUrl == url) break;
                url = list_[it->second].mapUrl;
            }
            {
                std::lock_guard<std::mutex> lock(mu_);
                if (ok) previewReady_.insert(level.id);
                else if (!pictures_) previewAsked_.erase(level.id);  // abandoned (pictures turned off), not failed: may be asked again
                // else previewAsked_ keeps it: a failure is not asked again this session
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(40));  // never while holding mu_ (the UI thread takes it every frame)
            continue;
        }
        if (!pictures_) continue;
        std::string bytes;
        if (pic.url.empty()) {
            bytes = readFile(pic.big);
        } else {
            const net::HttpResponse r = fetch_(pic.url, timeoutMs_);  // Discord's CDN, one at a time
            if (r.ok() && !r.body.empty() && r.body.size() <= kMaxPictureBytes) bytes = r.body;
        }
        bool done = false;
        if (!bytes.empty()) done = makeThumb(bytes, pic.thumb);  // undecodable (e.g. an error page sent with 200): no picture
        {
            std::lock_guard<std::mutex> lock(mu_);
            if (done) ready_.insert(pic.id);
            else picFailed_.insert(pic.id);  // no picture after all: the hub draws a preview of the level instead
        }
        if (!pic.url.empty()) std::this_thread::sleep_for(std::chrono::milliseconds(40));
    }
}

}  // namespace mvr
