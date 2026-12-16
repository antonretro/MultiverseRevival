#include "game/packs/PackMount.h"

#include <SDL.h>

#include <algorithm>
#include <cctype>
#include <set>

#include "engine/assets/StyleCatalog.h"
#include "engine/platform/Vfs.h"
#include "game/packs/PackDownload.h"

namespace fs = std::filesystem;

namespace mvr::packs {

namespace {

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

MountResult& last() {
    static MountResult r;
    return r;
}

std::string canon(const fs::path& p) { return lower(p.lexically_normal().generic_string()); }

}  // namespace

std::vector<fs::path> themePacksDirs() {
    std::vector<fs::path> out;
    auto add = [&out](const fs::path& p) {
        if (p.empty()) return;
        for (const fs::path& q : out)
            if (canon(q) == canon(p)) return;
        out.push_back(p);
    };
    const std::string base = vfs::baseDir();
    if (!base.empty()) add(fs::path(base) / "ThemePacks");
#ifdef __ANDROID__
    // Android/data/<package>/files/ThemePacks: a file manager or a USB cable can drop packs here (no permission on 7.1+).
    if (const char* ext = SDL_AndroidGetExternalStoragePath()) add(fs::path(ext) / "ThemePacks");
#endif
    const std::string user = vfs::userDir();
    if (!user.empty()) add(fs::path(user) / "ThemePacks");
    return out;
}

std::vector<const Installed*> mountOrder(const std::vector<Installed>& packs) {
    std::vector<const Installed*> left;
    for (const Installed& p : packs) left.push_back(&p);
    std::sort(left.begin(), left.end(), [](const Installed* a, const Installed* b) {
        const bool ca = a->manifest.kind == Kind::Core, cb = b->manifest.kind == Kind::Core;
        if (ca != cb) return ca;
        return lower(a->manifest.id) < lower(b->manifest.id);
    });
    std::set<std::string> inList, placed;
    for (const Installed* p : left) inList.insert(lower(p->manifest.id));
    std::vector<const Installed*> out;
    while (!left.empty()) {
        auto ready = std::find_if(left.begin(), left.end(), [&](const Installed* p) {
            for (const std::string& n : p->manifest.needs)
                if (inList.count(lower(n)) && !placed.count(lower(n))) return false;
            return true;
        });
        if (ready == left.end()) ready = left.begin();  // a requirement cycle: take the first in order
        placed.insert(lower((*ready)->manifest.id));
        out.push_back(*ready);
        left.erase(ready);
    }
    return out;
}

MountResult mountInstalled(const std::vector<fs::path>& dirs, const fs::path& base, const ScanOptions& opt) {
    MountResult r;
    std::set<std::string> seenIds;
    std::vector<Installed> usable;
    for (const fs::path& dir : dirs) {
        promotePending(dir);  // a pack updated while the old one was open replaces it now, before anything is mounted
        std::vector<Installed> found = scan(dir, opt);
        bool legacyHere = false;
        for (Installed& p : found) {
            const std::string key = lower(p.manifest.id);
            if (p.usable() && seenIds.count(key)) {  // the same pack in an earlier ThemePacks folder wins
                p.status = Status::Duplicate;
                p.problem = "Same pack as one in an earlier ThemePacks folder, which is used instead";
            }
            if (p.usable()) {
                seenIds.insert(key);
                if (p.manifest.kind == Kind::Legacy) legacyHere = true;
                else usable.push_back(p);
            }
            r.packs.push_back(p);
        }
        if (legacyHere) {
            StyleCatalog::addPackDir(dir.string());
            r.legacyDirs.push_back(dir);
            for (const Installed& p : found)
                if (p.usable() && p.manifest.kind == Kind::Legacy) r.mountedIds.push_back(p.manifest.id);
        }
    }
    for (const Installed* p : mountOrder(usable)) {
        if (p->isPak) {
            if (vfs::mount(p->path, base)) {
                r.mountedIds.push_back(p->manifest.id);
            } else {
                SDL_Log("packs: %s could not be mounted", p->path.string().c_str());
                for (Installed& q : r.packs)
                    if (q.path == p->path) { q.status = Status::Broken; q.problem = "Could not be opened"; }
            }
        } else {
            r.folderPacks.push_back(p->path);
            std::error_code ec;
            if (fs::is_directory(p->path / "Data" / "Styles", ec)) StyleCatalog::addPackDir((p->path / "Data" / "Styles").string());
            r.mountedIds.push_back(p->manifest.id);
        }
    }
    SDL_Log("packs: %d theme pack(s) found, %d in use", static_cast<int>(r.packs.size()), static_cast<int>(r.mountedIds.size()));
    last() = r;
    return r;
}

const MountResult& lastMount() { return last(); }

std::vector<std::string> withFolderPacks(const std::vector<std::string>& dataDirs, const std::string& base,
                                         const std::vector<fs::path>& folderPacks) {
    if (folderPacks.empty()) return dataDirs;
    std::vector<std::string> out;
    const fs::path b = fs::path(base).lexically_normal();
    for (const std::string& d : dataDirs) {
        const fs::path rel = fs::path(d).lexically_normal().lexically_relative(b);
        const std::string r = rel.generic_string();
        if (!r.empty() && r != "." && r.rfind("..", 0) != 0) {
            for (const fs::path& pack : folderPacks) {
                std::error_code ec;
                if (fs::is_directory(pack / rel, ec)) out.push_back((pack / rel).string());
            }
        }
        out.push_back(d);
    }
    return out;
}

void removeIncomingCopy(const std::string& path) {
#ifdef __ANDROID__
    const char* files = SDL_AndroidGetInternalStoragePath();  // /data/user/0/<app>/files; getCacheDir() is its sibling
    if (!files || path.empty()) return;
    const fs::path incoming = (fs::path(files).parent_path() / "cache" / "incoming").lexically_normal();
    const fs::path p = fs::u8path(path).lexically_normal();
    if (p.parent_path() != incoming) return;
    std::error_code ec;
    fs::remove(p, ec);
#else
    (void)path;
#endif
}

}  // namespace mvr::packs
