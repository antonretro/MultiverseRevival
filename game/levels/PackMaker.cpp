#include "game/levels/PackMaker.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <system_error>

#include <nlohmann/json.hpp>

#include "engine/assets/LevelFormat.h"
#include "game/levels/JsonGet.h"
#include "game/levels/LevelLibrary.h"

namespace mvr::packmaker {

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace {

constexpr const char* kPackFile = "StagePack.json";

json readJson(const fs::path& dir) {
    std::ifstream f(dir / kPackFile, std::ios::binary);
    if (!f) return json::object();
    json j = json::parse(f, nullptr, false);
    return j.is_object() ? j : json::object();
}

bool writeJson(const fs::path& dir, const json& j, std::string& error) {
    const fs::path tmp = dir / (std::string(kPackFile) + ".tmp");
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        f << j.dump(1, '\t');
        if (!f) {
            error = "Could not save the stage pack file.";
            return false;
        }
    }
    std::error_code ec;
    fs::rename(tmp, dir / kPackFile, ec);
    if (ec) {
        error = "Could not save the stage pack file: " + ec.message();
        return false;
    }
    return true;
}

std::string stemOf(const fs::path& p) { return p.stem().string(); }

// The level files of a pack folder in play order: the "Stages" list first, then any other level file by name.
std::vector<std::string> ordered(const fs::path& dir, const json& j) {
    std::vector<fs::path> files;
    std::error_code ec;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
        if (it->is_regular_file() && levelfile::isLevelPath(it->path())) files.push_back(it->path());
    std::sort(files.begin(), files.end());
    std::vector<std::string> out;
    std::vector<bool> used(files.size(), false);
    if (auto s = j.find("Stages"); s != j.end() && s->is_array())
        for (const json& v : *s) {
            if (!v.is_string()) continue;
            for (size_t i = 0; i < files.size(); ++i)
                if (!used[i] && stemOf(files[i]) == v.get<std::string>()) {
                    used[i] = true;
                    out.push_back(files[i].string());
                    break;
                }
        }
    for (size_t i = 0; i < files.size(); ++i)
        if (!used[i]) out.push_back(files[i].string());
    return out;
}

// Writes the order back: "Stages" by stem and InitialStage = the first (the original starts there).
bool saveOrder(const fs::path& dir, json j, const std::vector<std::string>& stages, std::string& error) {
    json st = json::array();
    for (const std::string& s : stages) st.push_back(stemOf(s));
    j["Stages"] = st;
    j["InitialStage"] = stages.empty() ? std::string() : stemOf(stages.front());
    return writeJson(dir, j, error);
}

}  // namespace

MyPack load(const std::string& dirStr) {
    const fs::path dir(dirStr);
    const json j = readJson(dir);
    MyPack p;
    p.dir = dirStr;
    p.name = jget(j, "Name", dir.filename().string());  // type-checked: a hand-edited file must not throw
    p.creator = jget(j, "Creator", std::string());
    p.serverId = j.contains("ServerPackId") && j["ServerPackId"].is_number_integer() ? j["ServerPackId"].get<int>() : 0;
    p.uploadedId = j.contains("UploadedPackId") && j["UploadedPackId"].is_number_integer() ? j["UploadedPackId"].get<int>() : 0;
    p.stages = ordered(dir, j);
    const json src = jget(j, "Sources", json::object());  // ours: {stage stem: MyLevels file it was copied from}
    for (const std::string& s : p.stages) p.sources.push_back(jget(src, stemOf(s), std::string()));
    return p;
}

std::vector<MyPack> list(const std::string& myDir) {
    std::vector<MyPack> out;
    std::error_code ec;
    for (fs::directory_iterator it(myDir, ec), end; !ec && it != end; it.increment(ec)) {
        if (!it->is_directory()) continue;
        const std::string n = it->path().filename().string();
        if (n.empty() || n[0] == '.' || n == "Downloaded") continue;  // hidden install folders, the online downloads
        MyPack p = load(it->path().string());
        if (p.stages.empty() && !fs::exists(it->path() / kPackFile)) continue;  // a plain folder, not a pack
        out.push_back(std::move(p));
    }
    std::sort(out.begin(), out.end(), [](const MyPack& a, const MyPack& b) { return a.name < b.name; });
    return out;
}

bool create(const std::string& myDir, const std::string& name, const std::string& creator, std::string& dir, std::string& error) {
    const std::string folder = sanitizeLevelName(name);
    if (folder.empty()) {
        error = "Give the stage pack a name.";
        return false;
    }
    const fs::path d = fs::path(myDir) / folder;
    std::error_code ec;
    if (fs::exists(d, ec)) {
        error = "There is already a folder called \"" + folder + "\" in My levels.";
        return false;
    }
    fs::create_directories(d, ec);
    if (ec) {
        error = "Could not make the folder: " + ec.message();
        return false;
    }
    json j = {{"Name", name}, {"Creator", creator}, {"InitialStage", ""}, {"Stages", json::array()}};
    if (!writeJson(d, j, error)) return false;
    dir = d.string();
    return true;
}

bool addLevel(const std::string& packDir, const std::string& levelFile, std::string& error) {
    const fs::path dir(packDir), src(levelFile);
    std::error_code ec;
    if (!fs::is_regular_file(src, ec)) {
        error = "That level file is gone.";
        return false;
    }
    json j = readJson(dir);
    std::vector<std::string> stages = ordered(dir, j);
    // A free name: "<level>", then "<level> 2", ...
    fs::path to = dir / src.filename();
    for (int n = 2; fs::exists(to, ec); ++n) to = dir / (src.stem().string() + " " + std::to_string(n) + src.extension().string());
    fs::copy_file(src, to, ec);
    if (ec) {
        error = "Could not copy the level: " + ec.message();
        return false;
    }
    stages.push_back(to.string());
    if (!j.contains("Sources") || !j["Sources"].is_object()) j["Sources"] = json::object();
    j["Sources"][stemOf(to)] = src.filename().string();  // the upload record of that level (OnlineLevelStore key)
    return saveOrder(dir, j, stages, error);
}

bool move(const std::string& packDir, int index, int delta, std::string& error) {
    const fs::path dir(packDir);
    const json j = readJson(dir);
    std::vector<std::string> stages = ordered(dir, j);
    const int to = index + delta;
    if (index < 0 || to < 0 || index >= static_cast<int>(stages.size()) || to >= static_cast<int>(stages.size())) return true;
    std::swap(stages[static_cast<size_t>(index)], stages[static_cast<size_t>(to)]);
    return saveOrder(dir, j, stages, error);
}

bool remove(const std::string& packDir, int index, std::string& error) {
    const fs::path dir(packDir);
    const json j = readJson(dir);
    std::vector<std::string> stages = ordered(dir, j);
    if (index < 0 || index >= static_cast<int>(stages.size())) return true;
    std::error_code ec;
    fs::remove(stages[static_cast<size_t>(index)], ec);  // the pack's own copy; the level in MyLevels stays
    if (ec) {
        error = "Could not take the stage out: " + ec.message();
        return false;
    }
    stages.erase(stages.begin() + index);
    return saveOrder(dir, j, stages, error);
}

bool setUploadedId(const std::string& packDir, int id, std::string& error) {
    json j = readJson(packDir);
    j["UploadedPackId"] = id;
    return writeJson(packDir, j, error);
}

}  // namespace mvr::packmaker
