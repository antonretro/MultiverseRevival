#include "game/levels/DesignFingerprint.h"
#include <algorithm>
#include <cstdio>
#include <vector>
#include "engine/assets/Level.h"

namespace mvr::design {

namespace {

constexpr const char* kGroups[] = {"MapObject", "Item", "Enemy", "EventObject", "Vehicle", "Helmet"};

void appendStage(std::string& out, const nlohmann::json& stage, int index) {
    Level lv;
    try {
        lv = levelFromJson(stage, "");
    } catch (...) {  // a stage without readable tiles still counts by its objects
    }
    out += "S" + std::to_string(index) + "|W" + std::to_string(lv.widthTiles) + "|H" + std::to_string(lv.heightTiles) + "\n";
    const int w = lv.widthTiles;
    for (size_t i = 0; i < lv.tiles.size(); ++i) {
        if (lv.tiles[i] == 0 || w <= 0) continue;
        out += "T" + std::to_string(static_cast<int>(i) % w) + "," + std::to_string(static_cast<int>(i) / w) + "," +
               std::to_string(lv.tiles[i]) + "\n";
    }
    std::vector<std::string> objects;
    for (const char* group : kGroups) {
        auto it = stage.find(group);
        if (it == stage.end() || !it->is_array()) continue;
        for (const nlohmann::json& o : *it) objects.push_back(std::string("O") + group + "|" + o.dump() + "\n");
    }
    std::sort(objects.begin(), objects.end());  // the order things were placed in does not count
    for (const std::string& s : objects) out += s;
}

}  // namespace

std::string canonicalDesign(const nlohmann::json& level) {
    std::string out;
    if (!level.is_object()) return out;
    appendStage(out, level, 0);
    if (auto sub = level.find("SubStage"); sub != level.end() && sub->is_array()) {
        int i = 1;
        for (const nlohmann::json& s : *sub)
            if (s.is_object()) appendStage(out, s, i++);
    }
    return out;
}

uint64_t fnv1a64(const std::string& s) {
    uint64_t h = 0xcbf29ce484222325ull;
    for (unsigned char c : s) {
        h ^= c;
        h *= 0x100000001b3ull;
    }
    return h;
}

std::string fingerprint(const nlohmann::json& level) {
    char buf[17];
    std::snprintf(buf, sizeof buf, "%016llx", static_cast<unsigned long long>(fnv1a64(canonicalDesign(level))));
    return buf;
}

nlohmann::json copiedFromBlock(const std::string& sourceId, const nlohmann::json& sourceLevel) {
    auto text = [&](const char* key) {
        auto it = sourceLevel.find(key);
        return it != sourceLevel.end() && it->is_string() ? it->get<std::string>() : std::string();
    };
    return {{"source", sourceId}, {"title", text("Title")}, {"creator", text("Creator")}, {"fingerprint", fingerprint(sourceLevel)},
            {"version", kFingerprintVersion}};
}

bool isCopy(const nlohmann::json& level) {
    auto it = level.find(kCopiedFromKey);
    return it != level.end() && it->is_object() && it->contains("source");
}

void markCopy(nlohmann::json& copy, const std::string& sourceId, const nlohmann::json& sourceLevel) {
    if (isCopy(sourceLevel)) {  // a copy of a copy keeps pointing at the first source
        copy[kCopiedFromKey] = sourceLevel[kCopiedFromKey];
        return;
    }
    copy[kCopiedFromKey] = copiedFromBlock(sourceId, sourceLevel);
}

}  // namespace mvr::design
