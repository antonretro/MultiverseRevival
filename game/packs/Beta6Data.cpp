#include "game/packs/Beta6Data.h"

#include <SDL.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <fstream>

#include "engine/platform/Vfs.h"

namespace fs = std::filesystem;

namespace mvr::packs {

namespace {

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string canon(const fs::path& p) {
    std::error_code ec;
    fs::path a = fs::weakly_canonical(p, ec);
    if (ec) a = p;
    return lower(a.lexically_normal().generic_string());
}

template <class T> T rd(const unsigned char*& p) {
    T v = 0;
    for (size_t i = 0; i < sizeof(T); ++i) v |= static_cast<T>(p[i]) << (8 * i);
    p += sizeof(T);
    return v;
}

// A MultiverseRevival*.exe / *.pak name that may hold old data (never an add-on such as MultiverseRevival.Wonder.pak).
bool candidateName(const std::string& fileName) {
    const std::string n = lower(fileName);
    if (n.rfind("multiverserevival", 0) != 0) return false;
    // tools/ship.ps1 moves the running exe aside as "MultiverseRevival.running-<date>.exe": an older copy of this very
    // game, never Beta 6 data (review).
    if (n.find(".running-") != std::string::npos) return false;
    const bool exe = n.size() > 4 && n.compare(n.size() - 4, 4, ".exe") == 0;
    const bool pak = n.size() > 4 && n.compare(n.size() - 4, 4, ".pak") == 0;
    if (!exe && !pak) return false;
    if (pak && n != "multiverserevival.pak") {  // MultiverseRevival.<Name>.pak: an add-on, mounted by mountSelf
        const std::string mid = n.substr(17, n.size() - 17 - 4);
        if (!mid.empty() && mid[0] == '.') return false;
    }
    return true;
}

std::vector<fs::path>& mountedList() {
    static std::vector<fs::path> v;
    return v;
}

}  // namespace

bool hasOldData(const fs::path& file) {
    std::ifstream f(file, std::ios::binary);
    if (!f) return false;
    f.seekg(0, std::ios::end);
    const int64_t size = f.tellg();
    if (size < 32) return false;
    unsigned char foot[32];
    f.seekg(size - 32);
    if (!f.read(reinterpret_cast<char*>(foot), 32) || std::memcmp(foot + 24, "MVRPACK1", 8) != 0) return false;
    const unsigned char* q = foot;
    rd<uint64_t>(q);  // pack start
    const uint64_t indexOff = rd<uint64_t>(q), indexSize = rd<uint64_t>(q);
    if (indexSize < 4 || indexOff + indexSize > static_cast<uint64_t>(size) || indexSize > (256u << 20)) return false;
    std::vector<unsigned char> idx(static_cast<size_t>(indexSize));
    f.seekg(static_cast<std::streamoff>(indexOff));
    if (!f.read(reinterpret_cast<char*>(idx.data()), static_cast<std::streamsize>(indexSize))) return false;
    const unsigned char* p = idx.data();
    const unsigned char* end = p + idx.size();
    const uint32_t count = rd<uint32_t>(p);
    for (uint32_t i = 0; i < count && p + 2 <= end; ++i) {
        const uint16_t len = rd<uint16_t>(p);
        if (p + len + 25 > end) return false;
        std::string rel(reinterpret_cast<const char*>(p), len);
        if (lower(rel).rfind("data/", 0) == 0) return true;
        p += len + 25;
    }
    return false;
}

std::vector<fs::path> findBeta6Data(const fs::path& gameDir, const std::vector<std::string>& skip) {
    std::vector<std::string> skipKeys;
    for (const std::string& s : skip) skipKeys.push_back(canon(s));
    std::vector<fs::path> folders{gameDir};
    std::error_code ec;
    const fs::path here = gameDir.lexically_normal();
    const fs::path parent = (here.has_filename() ? here : here.parent_path()).parent_path();
    std::vector<fs::path> siblings;
    if (!parent.empty())
        for (fs::directory_iterator it(parent, ec), e; !ec && it != e; it.increment(ec)) {
            if (!it->is_directory(ec)) continue;
            const std::string name = lower(it->path().filename().string());
            if (name.rfind("multiverse revival", 0) == 0 && canon(it->path()) != canon(gameDir)) siblings.push_back(it->path());
        }
    std::sort(siblings.begin(), siblings.end());
    folders.insert(folders.end(), siblings.begin(), siblings.end());
    std::vector<fs::path> out;
    for (const fs::path& dir : folders) {
        std::vector<fs::path> files;
        for (fs::directory_iterator it(dir, ec), e; !ec && it != e; it.increment(ec))
            if (it->is_regular_file(ec) && candidateName(it->path().filename().string())) files.push_back(it->path());
        std::sort(files.begin(), files.end());
        for (const fs::path& f : files) {
            const std::string key = canon(f);
            if (std::find(skipKeys.begin(), skipKeys.end(), key) != skipKeys.end()) continue;
            if (hasOldData(f)) out.push_back(f);
        }
    }
    return out;
}

std::vector<fs::path> mountBeta6Data(const fs::path& gameDir) {
    std::vector<fs::path>& done = mountedList();
#if defined(__3DS__) || defined(__WII__) || defined(__WIIU__) || defined(__ANDROID__)
    (void)gameDir;
#else
    // The game has its own Data already (loose next to it, or in its own pack: a full play copy, a dev folder): the old
    // data is not needed and must never be read in its place (review: Anthony's Downloads play copy sits beside the
    // "Multiverse Revival Release" folder). Theme packs mount after this, so only the game's own Data counts here.
    if (vfs::isDir(gameDir / "Data")) return done;
    for (const fs::path& f : findBeta6Data(gameDir, vfs::mountedFiles())) {
        if (vfs::mount(f, gameDir, "Data/")) {  // the first (best) one only: older copies hold the same styles
            SDL_Log("packs: Beta 6 data kept from %s (its Data/ folders)", f.string().c_str());
            done.push_back(f);
            break;
        }
    }
#endif
    return done;
}

const std::vector<fs::path>& beta6DataMounted() { return mountedList(); }

}  // namespace mvr::packs
