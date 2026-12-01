#include "game/levels/StageRecords.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <nlohmann/json.hpp>

namespace mvr {

namespace fs = std::filesystem;

std::string StageRecords::keyFor(const std::string& levelPath) {
    std::string k = fs::path(levelPath).filename().string();
    std::transform(k.begin(), k.end(), k.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return k;
}

bool StageRecords::load(const std::string& path) {
    path_ = path;
    map_.clear();
    std::ifstream f(path, std::ios::binary);
    if (!f) return true;
    const std::string text{std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
    const nlohmann::json j = nlohmann::json::parse(text, nullptr, false);
    if (!j.is_object()) return false;
    for (auto it = j.begin(); it != j.end(); ++it) {
        if (!it->is_object()) continue;
        Record r;
        r.timeMs = it->value("TimeMs", static_cast<int64_t>(-1));
        r.score = it->value("Score", -1);
        map_[it.key()] = r;
    }
    return true;
}

bool StageRecords::save() const {
    if (path_.empty()) return false;
    nlohmann::json j = nlohmann::json::object();
    for (const auto& [k, r] : map_) j[k] = {{"TimeMs", r.timeMs}, {"Score", r.score}};
    std::ofstream f(path_, std::ios::binary | std::ios::trunc);
    f << j.dump(2);
    return static_cast<bool>(f);
}

StageRecords::Record StageRecords::get(const std::string& key) const {
    auto it = map_.find(key);
    return it == map_.end() ? Record{} : it->second;
}

StageRecords::Result StageRecords::add(const std::string& key, int64_t timeMs, int score) {
    Record& r = map_[key];
    Result out;
    if (timeMs >= 0 && (r.timeMs < 0 || timeMs < r.timeMs)) { r.timeMs = timeMs; out.newTime = true; }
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
