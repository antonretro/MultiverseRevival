#include "game/levels/ImportOld.h"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include "game/levels/LevelLibrary.h"

namespace mvr::importold {

namespace fs = std::filesystem;

namespace {

std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

bool isLevel(const fs::path& p) {
    const std::string e = lower(p.extension().string());
    return e == ".mmr" || e == ".sfmb_map" || e == ".map";
}

std::string readAll(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}

// Every level file name the game ships (lower case), from each data folder's Resources\Map tree.
std::set<std::string> shippedNames(const std::vector<std::string>& dataDirs) {
    std::set<std::string> names;
    for (const std::string& d : dataDirs) {
        std::error_code ec;
        const fs::path map = fs::path(d) / "Resources" / "Map";
        if (!fs::is_directory(map, ec)) continue;
        for (fs::recursive_directory_iterator it(map, fs::directory_options::skip_permission_denied, ec), end; it != end; it.increment(ec)) {
            if (ec) break;
            if (it->is_regular_file(ec) && isLevel(it->path())) names.insert(lower(it->path().filename().string()));
        }
    }
    return names;
}

// Copies the level files directly in `from` (not its sub-folders) into `to`. Already there (same name, same bytes) or
// shipped: skipped. A different file of the same name gets "<name> (2)".
void copyFolder(const fs::path& from, const fs::path& to, const std::set<std::string>* shipped, int& copied, Result& r) {
    std::error_code ec;
    if (!fs::is_directory(from, ec)) return;
    std::vector<fs::path> files;
    for (fs::directory_iterator it(from, fs::directory_options::skip_permission_denied, ec), end; it != end; it.increment(ec)) {
        if (ec) break;
        if (it->is_regular_file(ec) && isLevel(it->path())) files.push_back(it->path());
    }
    std::sort(files.begin(), files.end());
    for (const fs::path& f : files) {
        const std::string name = f.filename().string();
        if (shipped && shipped->count(lower(name))) { ++r.builtIn; continue; }
        const fs::path same = to / name;
        const std::string bytes = readAll(f);
        if (fs::exists(same, ec) && readAll(same) == bytes) { ++r.already; continue; }
        fs::create_directories(to, ec);
        const std::string dest = fs::exists(same, ec) ? uniqueLevelPath(to.string(), f.stem().string(), f.extension().string()) : same.string();
        std::ofstream out(dest, std::ios::binary);  // written by us: the source is only read
        out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        if (out) ++copied;
        else { ++r.failed; out.close(); fs::remove(dest, ec); }
    }
}

}  // namespace

std::string findRoot(const std::string& picked) {
    if (picked.empty()) return {};
    std::error_code ec;
    fs::path p = fs::path(picked);
    if (!fs::is_directory(p, ec)) p = p.parent_path();
    for (int up = 0; up <= 3 && !p.empty(); ++up) {
        if (fs::is_directory(p / "Resources" / "Map", ec)) return p.string();
        if (lower(p.filename().string()) == "map" && lower(p.parent_path().filename().string()) == "resources")
            return p.parent_path().parent_path().string();
        if (p == p.parent_path()) break;
        p = p.parent_path();
    }
    return {};
}

Result importLevels(const std::string& root, const std::string& myDir, const std::vector<std::string>& dataDirs) {
    Result r;
    r.root = root;
    if (root.empty()) return r;
    const std::set<std::string> shipped = shippedNames(dataDirs);
    const fs::path map = fs::path(root) / "Resources" / "Map";
    copyFolder(map, fs::path(myDir), &shipped, r.levels, r);
    copyFolder(map / "Download", fs::path(myDir) / "Downloaded", nullptr, r.downloaded, r);
    return r;
}

std::string Result::summary() const {
    if (root.empty()) return "That is not a Mario Multiverse folder (no Resources\\Map found)";
    const std::string from = fs::path(root).filename().string();
    std::string s;
    if (levels == 0 && downloaded == 0) s = "Nothing new to import from " + from;
    else {
        s = "Imported " + std::to_string(levels) + (levels == 1 ? " level" : " levels");
        if (downloaded > 0) s += " and " + std::to_string(downloaded) + " downloaded";
        s += " from " + from;
    }
    if (already > 0) s += " (" + std::to_string(already) + " already here)";
    if (failed > 0) s += ", " + std::to_string(failed) + " could not be copied";
    return s;
}

}  // namespace mvr::importold
