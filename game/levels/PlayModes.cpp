#include "game/levels/PlayModes.h"
#include "engine/platform/Vfs.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <random>
#include <nlohmann/json.hpp>
#include "engine/assets/Codec.h"
#include "engine/assets/LevelFormat.h"

namespace fs = std::filesystem;

namespace mvr {

namespace {

bool isLevel(const fs::path& p) {
    return levelfile::isLevelPath(p);  // .mmr too (#122)
}

// StagePack.json (plain) or StagePack.sfmb_stagepack (Neoarc-encrypted JSON).
bool readPackFile(const fs::path& dir, nlohmann::json& out) {
    for (const char* name : {"StagePack.json", "StagePack.sfmb_stagepack"}) {
        const fs::path p = dir / name;
        if (!vfs::isFile(p)) continue;
        try {
            const std::vector<uint8_t> data = codec::readFile(p.string());
            const std::string text = codec::isNeoarcEncrypted(data) ? codec::decryptNeoarcJson(data) : std::string(data.begin(), data.end());
            out = nlohmann::json::parse(text, nullptr, true, true);
            if (out.is_object()) return true;
        } catch (const std::exception&) {
        }
    }
    return false;
}

std::string stemOf(const std::string& path) { return fs::path(path).stem().string(); }

}  // namespace

StagePackInfo loadStagePack(const std::string& dir, const std::string& group, LevelSource source) {
    StagePackInfo p;
    p.dir = dir;
    p.group = group;
    p.source = source;
    p.name = fs::path(dir).filename().string();
    nlohmann::json j;
    if (readPackFile(dir, j)) {
        p.hasPackFile = true;
        p.name = j.value("Name", p.name);
        p.creator = j.value("Creator", std::string());
        p.initialStage = j.value("InitialStage", std::string());
        if (auto it = j.find("Stages"); it != j.end() && it->is_array())
            for (const auto& s : *it)
                if (s.is_string() && !s.get<std::string>().empty()) p.order.push_back(s.get<std::string>());
        if (auto it = j.find("ServerPackId"); it != j.end() && it->is_number_integer()) p.serverId = it->get<int>();
    }
    for (const auto& e : vfs::list(dir))
        if (e.is_regular_file() && isLevel(e.path())) p.stages.push_back(e.path().string());
    // A stage saved once in Revival ("1-1.mmr" beside the pack's "1-1.sfmb_map") is one stage, the .mmr (#122).
    levelfile::dropLegacyTwins(p.stages, [](const std::string& s) { return fs::path(s); });
    std::sort(p.stages.begin(), p.stages.end());
    return p;
}

std::vector<StagePackInfo> scanStagePacks(const std::vector<std::string>& dataDirs, const std::string& myDir) {
    std::vector<StagePackInfo> out;
    auto addFolders = [&](const fs::path& root, const std::string& group, LevelSource src, bool skipDownloaded) {
        if (!vfs::isDir(root)) return;
        std::vector<fs::path> dirs;
        for (const auto& e : vfs::list(root)) {
            if (!e.is_directory()) continue;
            const std::string n = e.path().filename().string();
            if (n.empty() || n[0] == '.' || (skipDownloaded && n == "Downloaded")) continue;
            dirs.push_back(e.path());
        }
        std::sort(dirs.begin(), dirs.end());
        for (const fs::path& d : dirs) {
            StagePackInfo p = loadStagePack(d.string(), group, src);
            if (!p.stages.empty()) out.push_back(std::move(p));
        }
    };
    for (const std::string& root : dataDirs) {
        std::string folder = fs::path(root).filename().string();
        if (folder.empty()) folder = fs::path(root).parent_path().filename().string();
        addFolders(fs::path(root) / "Resources" / "Map", folder, LevelSource::Game, true);
    }
    if (!myDir.empty()) addFolders(fs::path(myDir), "My levels", LevelSource::Mine, true);
    return out;
}

size_t defaultStagePack(const std::vector<StagePackInfo>& packs) {
    for (size_t i = 0; i < packs.size(); ++i)
        if (packs[i].hasPackFile && fs::path(packs[i].dir).filename() == "Classic") return i;
    for (size_t i = 0; i < packs.size(); ++i)
        if (packs[i].hasPackFile) return i;
    return 0;
}

std::string firstStage(const StagePackInfo& pack) {
    if (pack.stages.empty()) return {};
    for (const std::string& s : pack.stages)
        if (!pack.initialStage.empty() && stemOf(s) == pack.initialStage) return s;
    return pack.stages.front();
}

std::string nextStage(const StagePackInfo& pack, const std::string& current, const std::string& next) {
    if (!pack.order.empty()) {  // ours: the pack file's own play order wins (installed from the levels server)
        const auto at = std::find(pack.order.begin(), pack.order.end(), stemOf(current));
        for (auto it = at == pack.order.end() ? at : at + 1; it != pack.order.end(); ++it)
            for (const std::string& s : pack.stages)
                if (stemOf(s) == *it) return s;
        return {};
    }
    if (!next.empty()) {
        for (const std::string& s : pack.stages)
            if (stemOf(s) == next) return s;
    }
    if (pack.hasPackFile) return {};  // [C] empty (or missing) NextStageName ends the pack
    // ours: folders without a pack file go on in file-name order
    const auto it = std::find(pack.stages.begin(), pack.stages.end(), current);
    if (it == pack.stages.end() || it + 1 == pack.stages.end()) return {};
    return *(it + 1);
}

// --- Challenge ---

const char* challengeDifficultyName(ChallengeDifficulty d) {
    switch (d) {
        case ChallengeDifficulty::Easy: return "EASY";
        case ChallengeDifficulty::Normal: return "NORMAL";
        case ChallengeDifficulty::Hard: return "HARD";
        default: return "HELL";
    }
}

const char* challengeBgm(ChallengeDifficulty d) {
    switch (d) {
        case ChallengeDifficulty::Easy: return "ChallengeEasy";
        case ChallengeDifficulty::Normal: return "ChallengeNormal";
        case ChallengeDifficulty::Hard: return "ChallengeHard";
        default: return "ChallengeHell";
    }
}

const char* challengeLifeModeName(ChallengeLifeMode m) { return m == ChallengeLifeMode::Lives ? "Lives" : "One life"; }

ChallengeRules challengeRules(ChallengeDifficulty d, ChallengeLifeMode m) {
    ChallengeRules r;  // ours, see the header
    switch (d) {
        case ChallengeDifficulty::Easy: r.startLives = 5; r.skips = 3; break;
        case ChallengeDifficulty::Normal: r.startLives = 3; r.skips = 2; break;
        case ChallengeDifficulty::Hard: r.startLives = 2; r.skips = 1; r.timePercent = 75; break;
        case ChallengeDifficulty::Hell: r.startLives = 1; r.skips = 0; r.timePercent = 50; r.keepPower = false; break;
    }
    if (m == ChallengeLifeMode::OneLife) r.startLives = 0;  // the first miss ends the run
    return r;
}

int challengeTime(int levelTime, const ChallengeRules& r) {
    return std::max(1, levelTime * r.timePercent / 100);
}

void ChallengeRun::start(std::vector<std::string> pool, ChallengeDifficulty d, ChallengeLifeMode m, uint32_t seed) {
    pool_ = std::move(pool);
    std::mt19937 rng(seed);
    std::shuffle(pool_.begin(), pool_.end(), rng);  // [C] "This list appears randomly shuffled."
    at_ = 0;
    cleared_ = 0;
    diff_ = d;
    mode_ = m;
    skipsLeft_ = challengeRules(d, m).skips;
    active_ = true;
}

const std::string& ChallengeRun::current() const {
    static const std::string none;
    return at_ < pool_.size() ? pool_[at_] : none;
}

void ChallengeRun::cleared() {
    if (finished()) return;
    ++cleared_;
    ++at_;
}

bool ChallengeRun::skip() {
    if (finished() || skipsLeft_ <= 0) return false;
    --skipsLeft_;
    ++at_;
    return true;
}

void ChallengeRecords::load(const std::string& file) {
    file_ = file;
    for (auto& row : best_) for (auto& r : row) r = {};
    std::string text;  // a damaged file falls back to the .bak (Vfs.h)
    if (!vfs::readFileSafe(file, text, [](std::string_view s) {
            return nlohmann::json::parse(s.begin(), s.end(), nullptr, false).is_object();
        }))
        return;
    try {
        const nlohmann::json j = nlohmann::json::parse(text);
        for (const auto& e : j.value("records", nlohmann::json::array())) {
            const int d = e.value("difficulty", -1), m = e.value("lifeMode", -1);
            if (d < 0 || d >= kChallengeDifficulties || m < 0 || m > 1) continue;
            best_[d][m] = {e.value("cleared", 0), e.value("date", std::string())};
        }
    } catch (const std::exception&) {
    }
}

bool ChallengeRecords::save() const {
    if (file_.empty()) return false;
    nlohmann::json rows = nlohmann::json::array();
    for (int d = 0; d < kChallengeDifficulties; ++d)
        for (int m = 0; m < 2; ++m)
            if (best_[d][m].cleared > 0 || !best_[d][m].date.empty())
                rows.push_back({{"difficulty", d}, {"lifeMode", m}, {"cleared", best_[d][m].cleared}, {"date", best_[d][m].date}});
    // tmp + flush + rename, the last good copy as .bak (Vfs.h)
    return vfs::writeFileSafe(file_, nlohmann::json{{"records", rows}}.dump(2), [](std::string_view s) {
        return nlohmann::json::parse(s.begin(), s.end(), nullptr, false).is_object();
    });
}

bool ChallengeRecords::submit(ChallengeDifficulty d, ChallengeLifeMode m, int cleared, const std::string& date) {
    ChallengeRecord& b = best_[int(d)][int(m)];
    if (cleared <= b.cleared) return false;
    b = {cleared, date};
    return true;
}

}  // namespace mvr
