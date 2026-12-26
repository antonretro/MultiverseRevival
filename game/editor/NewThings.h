#pragma once
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

namespace mvr {

// The NEW tag (Anthony, 2026-12-26: "new ones added in an update should say new until u hover them"). Everything the editor can
// show has a key: "o:3057" an object, "s:SMB2Restored" a style, "a:SMWVanilla/DarkForest" an area of a style. The file remembers what
// this player already had, group by group ("o", "s", "a:SMWVanilla"); a key that turns up later is new until it is pointed at, picked
// or reached with a pad. A new player sees no tags: everything is new to them.
class NewThings {
public:
    // upgrading: the player used an earlier version that had no tags. What 2.0 added is new to them (shipped).
    void load(const std::filesystem::path& file, bool upgrading) {
        file_ = file;
        known_.clear();
        new_.clear();
        met_.clear();
        std::ifstream in(file);
        const nlohmann::json j = in ? nlohmann::json::parse(in, nullptr, false) : nlohmann::json();
        if (!j.is_object()) { upgrading_ = upgrading; return; }
        upgrading_ = j.contains("Upgraded") && j["Upgraded"].is_boolean() && j["Upgraded"].get<bool>();
        if (j.contains("Known") && j["Known"].is_object())
            for (const auto& [group, list] : j["Known"].items())
                if (list.is_array())
                    for (const auto& k : list)
                        if (k.is_string()) known_[group].insert(k.get<std::string>());
        if (j.contains("New") && j["New"].is_array())
            for (const auto& k : j["New"])
                if (k.is_string()) new_.insert(k.get<std::string>());
    }

    // The names a group has now ("o": object numbers, "s": styles, "a:<style>": its areas). Cheap to call every frame.
    void meet(const std::string& group, const std::vector<std::string>& names) {
        size_t& count = met_[group];
        if (names.empty() || count == names.size()) return;
        count = names.size();
        const bool first = !known_.count(group);
        std::set<std::string>& known = known_[group];
        bool changed = first;
        for (const std::string& n : names) {
            if (!known.insert(n).second) continue;
            changed = true;
            const std::string k = key(group, n);
            if (!first || (upgrading_ && (shipped().count(k) || group == "c" || group == "c@SMB3" || group == "c@SMW"))) new_.insert(k);  // the Creatures shelf and these two styles' own came with 2.0
        }
        if (changed) save();
    }
    bool isNew(const std::string& k) const { return new_.count(k) > 0; }
    bool anyNew(const std::string& prefix) const {
        const auto it = new_.lower_bound(prefix);
        return it != new_.end() && it->compare(0, prefix.size(), prefix) == 0;
    }
    void seen(const std::string& k) {
        if (new_.erase(k)) save();
    }
    static std::string key(const std::string& group, const std::string& name) { return group + (group.size() > 1 ? "/" : ":") + name; }
    // An object tile; tpl: a custom tile ("lib:&<name>" is one from the Creatures shelf, "lib:@<name>" one of the open style's own; the
    // player's own never count as new).
    static std::string object(int type, const std::string& tpl = {}, const std::string& style = {}) {
        if (tpl.empty()) return "o:" + std::to_string(type);
        if (tpl.rfind("lib:&", 0) == 0) return key("c", tpl.substr(5));
        return tpl.rfind("lib:@", 0) == 0 ? key("c@" + style, tpl.substr(5)) : std::string();
    }

    // What 2.0 added, for a player whose earlier version kept no list. Later updates need no entry here.
    static const std::set<std::string>& shipped() {
        static const std::set<std::string> k = {
            "s:SML2Renewed", "s:SMB3Reborn", "s:SMBLLUnleashed", "s:SMB2Restored", "s:SMBSpecial", "s:SMASDeconstructed", "s:SMA4Atlantis",
            "s:MarioAltern", "s:NSMBReloaded", "s:SMOReforged",
            "a:SMWVanilla/City", "a:SMWVanilla/Overwater", "a:SMWVanilla/Swamp", "a:SMWVanilla/DarkForest", "a:SMWVanilla/ForestTop",
            "a:SMWVanilla/SnowLand", "a:SMWVanilla/UnderwaterNight", "a:SMWVanilla/AthleticAlt",
            "o:3062", "o:3063", "o:6055", "o:6058",
        };
        return k;
    }

private:
    void save() const {
        if (file_.empty()) return;
        std::error_code ec;
        std::filesystem::create_directories(file_.parent_path(), ec);
        nlohmann::json j{{"Upgraded", upgrading_}, {"Known", nlohmann::json::object()}, {"New", new_}};
        for (const auto& [group, names] : known_) j["Known"][group] = names;
        std::ofstream(file_, std::ios::binary | std::ios::trunc) << j.dump(1);
    }

    std::filesystem::path file_;
    std::map<std::string, std::set<std::string>> known_;
    std::set<std::string> new_;
    std::map<std::string, size_t> met_;
    bool upgrading_ = false;
};

}  // namespace mvr
