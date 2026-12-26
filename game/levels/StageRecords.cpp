#include "game/levels/StageRecords.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <nlohmann/json.hpp>
#include "engine/assets/LevelFormat.h"
#include "engine/platform/Vfs.h"

namespace mvr {

namespace fs = std::filesystem;

std::string StageRecords::keyFor(const std::string& levelPath) {
    std::string k = fs::path(levelPath).filename().string();
    std::transform(k.begin(), k.end(), k.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return k;
}

namespace {
bool jsonObjectText(std::string_view s) { return nlohmann::json::parse(s.begin(), s.end(), nullptr, false).is_object(); }
}  // namespace

bool StageRecords::load(const std::string& path) {
    path_ = path;
    map_.clear();
    std::error_code ec;
    if (!fs::exists(path, ec) && !fs::exists(vfs::backupPathOf(path), ec)) return true;  // no records yet
    std::string text;  // a damaged file falls back to the .bak (Vfs.h)
    if (!vfs::readFileSafe(path, text, jsonObjectText)) return false;
    const nlohmann::json j = nlohmann::json::parse(text, nullptr, false);
    if (!j.is_object()) return false;
    for (auto it = j.begin(); it != j.end(); ++it) {
        if (!it->is_object()) continue;
        Record r;
        r.timeMs = it->value("TimeMs", static_cast<int64_t>(-1));
        r.score = it->value("Score", -1);
        if (const auto top = it->find("Top"); top != it->end() && top->is_array())
            for (const auto& t : *top) {
                if (!t.is_object() || r.top.size() >= kTop) continue;
                const int64_t ms = t.value("TimeMs", static_cast<int64_t>(-1));
                if (ms >= 0) r.top.push_back({ms, t.value("Hero", std::string()), t.value("Date", std::string())});
            }
        if (r.top.empty() && r.timeMs >= 0) r.top.push_back({r.timeMs, "", ""});  // a record from before 2.0
        map_[it.key()] = r;
    }
    return true;
}

bool StageRecords::save() const {
    if (path_.empty()) return false;
    nlohmann::json j = nlohmann::json::object();
    for (const auto& [k, r] : map_) {
        j[k] = {{"TimeMs", r.timeMs}, {"Score", r.score}};
        for (const Record::Time& t : r.top) j[k]["Top"].push_back({{"TimeMs", t.ms}, {"Hero", t.hero}, {"Date", t.date}});
    }
    // A file name can hold bytes that are not UTF-8 (Linux, Android): replaced, never thrown on when a level is cleared.
    const std::string text = j.dump(2, ' ', false, nlohmann::json::error_handler_t::replace);
    return vfs::writeFileSafe(path_, text, jsonObjectText);  // tmp + flush + rename, the last good copy as .bak
}

// "x.mmr" saved from "x.sfmb_map" (#122) keeps that level's records: the legacy key is read when the .mmr has none.
static std::string legacyKey(const std::string& key) { return levelfile::legacyKeyOf(key); }  // "X.MMR" too

StageRecords::Record StageRecords::get(const std::string& key) const {
    auto it = map_.find(key);
    if (it == map_.end()) {
        const std::string old = legacyKey(key);
        if (!old.empty()) it = map_.find(old);
    }
    return it == map_.end() ? Record{} : it->second;
}

StageRecords::Result StageRecords::add(const std::string& key, int64_t timeMs, int score, const std::string& hero, const std::string& date) {
    if (!map_.count(key))
        if (const std::string old = legacyKey(key); !old.empty() && map_.count(old)) map_[key] = map_[old];
    Record& r = map_[key];
    Result out;
    if (timeMs >= 0 && (r.timeMs < 0 || timeMs < r.timeMs)) { r.timeMs = timeMs; out.newTime = true; }
    if (timeMs >= 0) {
        size_t at = 0;
        while (at < r.top.size() && r.top[at].ms <= timeMs) ++at;  // a tie stays behind the older time
        if (at < kTop) {
            r.top.insert(r.top.begin() + static_cast<std::ptrdiff_t>(at), {timeMs, hero, date});
            if (r.top.size() > kTop) r.top.resize(kTop);
            out.place = static_cast<int>(at) + 1;
        }
    }
    if (score >= 0 && (r.score < 0 || score > r.score)) { r.score = score; out.newScore = true; }
    out.best = r;
    return out;
}

std::string formatClearTime(int64_t ms) {
    if (ms < 0) return "--:--.--";
    const long long h = ms / 3600000, m = (ms / 60000) % 60, s = (ms / 1000) % 60, cs = (ms / 10) % 100;
    char buf[32];
    if (h > 0) std::snprintf(buf, sizeof buf, "%lld:%02lld:%02lld.%02lld", h, m, s, cs);
    else std::snprintf(buf, sizeof buf, "%02lld:%02lld.%02lld", m, s, cs);
    return buf;
}

}  // namespace mvr
