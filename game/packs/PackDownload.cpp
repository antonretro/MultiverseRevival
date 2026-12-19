#include "game/packs/PackDownload.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <functional>
#include <set>
#include <system_error>

#include <nlohmann/json.hpp>

#include "engine/net/Http.h"
#include "game/packs/PackCrypto.h"
#include "game/packs/ThemePack.h"
#include "game/update/UpdateCheck.h"

namespace mvr::packs {

namespace fs = std::filesystem;
using json = nlohmann::json;

std::string defaultListUrl() {
#if defined(__WII__)
    return "http://themes.antonretro.com/wii/packs.json";  // no TLS on the Wii: the list is signed instead
#else
    return "https://themes.antonretro.com/packs.json";
#endif
}

std::string platformKey() {
#if defined(__WII__)
    return "wii";
#elif defined(__3DS__)
    return "3ds";
#else
    return "";
#endif
}

const ListEntry* PackList::find(const std::string& id) const {
    for (const ListEntry& e : packs)
        if (e.id == id) return &e;
    return nullptr;
}

const ListEntry* PackList::findStyle(const std::string& style) const {
    for (const ListEntry& e : packs) {
        if (e.kind != "style" && e.kind != "core") continue;
        if (e.id == style) return &e;
        for (const std::string& s : e.styles)
            if (s == style) return &e;
    }
    return nullptr;
}

namespace {

std::string str(const json& j, const char* k) {
    auto it = j.find(k);
    return it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
}

std::vector<std::string> strs(const json& j, const char* k) {
    std::vector<std::string> out;
    auto it = j.find(k);
    if (it == j.end() || !it->is_array()) return out;
    for (const json& v : *it) {
        if (v.is_string()) out.push_back(v.get<std::string>());
        else if (v.is_object() && v.contains("name") && v["name"].is_string()) out.push_back(v["name"].get<std::string>());
    }
    return out;
}

bool isHex64(const std::string& s) {
    if (s.size() != 64) return false;
    return std::all_of(s.begin(), s.end(), [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}

bool readFile(const fs::path& p, std::string& out) {
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    out.assign(std::istreambuf_iterator<char>(f), {});
    return true;
}

bool writeFile(const fs::path& p, const std::string& data) {
    std::error_code ec;
    fs::create_directories(p.parent_path(), ec);
    const fs::path tmp = fs::path(p).concat(".tmp");
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        if (!f.write(data.data(), static_cast<std::streamsize>(data.size()))) return false;
    }
    fs::rename(tmp, p, ec);
    return !ec;
}

// "https://host/a/b/packs.json" -> scheme "https", host "host", folder "https://host/a/b/"
struct UrlParts {
    std::string scheme, host, folder;
};
UrlParts splitUrl(const std::string& url) {
    UrlParts u;
    const size_t s = url.find("://");
    if (s == std::string::npos) return u;
    u.scheme = url.substr(0, s);
    const size_t h = url.find('/', s + 3);
    u.host = url.substr(s + 3, h == std::string::npos ? std::string::npos : h - s - 3);
    for (char& c : u.host) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    const size_t last = url.rfind('/');
    u.folder = (last != std::string::npos && last > s + 2) ? url.substr(0, last + 1) : url + "/";
    return u;
}

}  // namespace

bool parsePackList(const std::string& text, const std::string& platform, PackList& out, std::string& error) {
    out = {};
    json j = json::parse(text, nullptr, false);
    if (j.is_discarded() || !j.is_object()) {
        error = "The pack list is not valid JSON.";
        return false;
    }
    if (!j.contains("format") || !j["format"].is_number_integer() || j["format"].get<int>() != 1) {
        error = "The pack list is from a newer version of the game.";
        return false;
    }
    out.updated = str(j, "updated");
    auto ps = j.find("packs");
    if (ps == j.end() || !ps->is_array()) {
        error = "The pack list has no packs.";
        return false;
    }
    for (const json& p : *ps) {
        if (!p.is_object()) continue;
        ListEntry e;
        e.id = str(p, "id");
        e.kind = str(p, "kind");
        e.name = str(p, "name");
        e.version = str(p, "version");
        e.gameVersion = str(p, "gameVersion");
        e.description = str(p, "description");
        e.icon = str(p, "icon");
        e.requires_ = strs(p, "requires");
        e.styles = strs(p, "styles");
        e.credits = strs(p, "credits");
        const json* build = &p;
        if (!platform.empty()) {
            auto pl = p.find("platforms");
            if (pl != p.end() && pl->is_object() && pl->contains(platform)) {
                const json& b = (*pl)[platform];
                if (b.is_null()) continue;  // not offered on this platform
                if (b.is_object()) build = &b;
            }
        }
        e.size = build->value("size", uint64_t(0));
        e.sha256 = str(*build, "sha256");
        e.urls = strs(*build, "urls");
        // validId (review): the id names a file in ThemePacks/; the version is compared and shown, so it gets the same rule.
        if (!validId(e.id) || (!e.version.empty() && !validId(e.version)) || e.urls.empty() || !isHex64(e.sha256) || e.size == 0) continue;
        out.packs.push_back(std::move(e));
    }
    return true;
}

std::string resolveUrl(const std::string& listUrl, const std::string& rel) {
    const UrlParts base = splitUrl(listUrl);
    if (rel.find("://") == std::string::npos) {
        if (rel.empty() || rel[0] == '/' || rel.find("..") != std::string::npos || rel.find('\\') != std::string::npos) return {};
        return base.folder + rel;
    }
    const UrlParts u = splitUrl(rel);
    if (u.scheme == "https" && (u.host == base.host || u.host == "drive.usercontent.google.com")) return rel;
    return {};
}

bool fetchPackList(const std::string& listUrl, const fs::path& cacheDir, PackList& out, std::string& error, bool* fromCache) {
    if (fromCache) *fromCache = false;
    const std::string platform = platformKey();
    const net::HttpResponse list = net::httpRequest("GET", listUrl, "", {}, 15000);
    if (list.ok()) {
        const net::HttpResponse sig = net::httpRequest("GET", listUrl + ".sig", "", {}, 15000);
        if (!sig.ok()) {
            error = "The pack list's signature is missing.";
            return false;
        }
        if (!packListSigned(list.body, sig.body)) {
            error = "The pack list did not pass the signature check.";
            return false;
        }
        if (!parsePackList(list.body, platform, out, error)) return false;
        // Replay check (Beta 7 review): a signed list older than the one already cached (its "updated" time, ISO text
        // that sorts in time order) is an old list sent again; keep the newer cached one.
        {
            std::string oldBody, oldSig, e2;
            PackList cached;
            if (readFile(cacheDir / "packs.json", oldBody) && readFile(cacheDir / "packs.json.sig", oldSig) &&
                packListSigned(oldBody, oldSig) && parsePackList(oldBody, platform, cached, e2) && out.updated < cached.updated) {
                std::fprintf(stderr, "packs: the server's list (%s) is older than the cached one (%s); using the cached list\n",
                             out.updated.c_str(), cached.updated.c_str());
                out = std::move(cached);
                if (fromCache) *fromCache = true;
                return true;
            }
        }
        writeFile(cacheDir / "packs.json", list.body);
        writeFile(cacheDir / "packs.json.sig", sig.body);
        return true;
    }
    std::string body, sig;
    if (readFile(cacheDir / "packs.json", body) && readFile(cacheDir / "packs.json.sig", sig) && packListSigned(body, sig) &&
        parsePackList(body, platform, out, error)) {
        if (fromCache) *fromCache = true;
        return true;
    }
    error = list.status == 0 ? "No internet connection." : "The pack server answered " + std::to_string(list.status) + ".";
    return false;
}

bool cachedPackList(const fs::path& cacheDir, PackList& out) {
    std::string body, sig, error;
    return readFile(cacheDir / "packs.json", body) && readFile(cacheDir / "packs.json.sig", sig) && packListSigned(body, sig) &&
           parsePackList(body, platformKey(), out, error);
}

const char* downloadResultText(DownloadResult r) {
    switch (r) {
        case DownloadResult::Ok: return "Done";
        case DownloadResult::Offline: return "No internet connection";
        case DownloadResult::ServerError: return "The server did not send the pack";
        case DownloadResult::BadChecksum: return "The download was damaged; try again";
        case DownloadResult::NoSpace: return "Not enough free space";
        case DownloadResult::Cancelled: return "Paused";
        case DownloadResult::WriteError: return "Could not save the pack";
    }
    return "";
}

namespace {

uint64_t fileSize(const fs::path& p) {
    std::error_code ec;
    const auto n = fs::file_size(p, ec);
    return ec ? 0 : static_cast<uint64_t>(n);
}

std::string hashFile(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    Sha256 h;
    std::vector<char> buf(1 << 20);
    while (f) {
        f.read(buf.data(), static_cast<std::streamsize>(buf.size()));
        if (f.gcount() > 0) h.update(buf.data(), static_cast<size_t>(f.gcount()));
    }
    return h.hex();
}

}  // namespace

DownloadResult downloadPack(const ListEntry& e, const std::string& listUrl, const fs::path& dir, const ProgressFn& progress,
                            std::string& error, uint64_t chunk) {
    std::error_code ec;
    fs::create_directories(dir, ec);
    const fs::path final = dir / (e.id + ".mvrpack");
    const fs::path part = fs::path(final).concat(".part");
    const fs::path partSha = fs::path(final).concat(".part.sha256");
    // A .part from another build of the pack (the list changed while it was paused) starts over.
    std::string was;
    if (!readFile(partSha, was) || was != e.sha256) {
        fs::remove(part, ec);
        if (!writeFile(partSha, e.sha256)) {
            error = "Could not write to the ThemePacks folder.";
            return DownloadResult::WriteError;
        }
    }
    uint64_t have = fileSize(part);
    if (have > e.size) {
        fs::remove(part, ec);
        have = 0;
    }
    {
        const fs::space_info sp = fs::space(dir, ec);
        const uint64_t need = (e.size - have) + (e.size - have) / 10;
        if (!ec && sp.available > 0 && sp.available < need) {
            error = "Needs " + std::to_string((need >> 20) + 1) + " MB free.";
            return DownloadResult::NoSpace;
        }
    }
    std::vector<std::string> urls;
    for (const std::string& u : e.urls)
        if (std::string r = resolveUrl(listUrl, u); !r.empty()) urls.push_back(r);
    if (urls.empty()) {
        error = "The pack list has no usable address for " + e.id + ".";
        return DownloadResult::ServerError;
    }
    size_t which = 0;
    int failures = 0;
    while (have < e.size) {
        if (progress && !progress(have, e.size)) return DownloadResult::Cancelled;
        const uint64_t want = std::min<uint64_t>(chunk, e.size - have);
        const std::string range = "bytes=" + std::to_string(have) + "-" + std::to_string(have + want - 1);
        const net::HttpResponse r = net::httpRequest("GET", urls[which], "", {{"Range", range}}, 30000);
        std::string data;
        if (r.status == 206) {
            data = r.body;
        } else if (r.status == 200 && have == 0 && r.body.size() == e.size) {
            data = r.body;  // the server ignored Range but the whole (small) pack fit in one answer
        } else {
            // Next address (Drive mirror), and a few retries on a flaky line before giving up (the .part is kept).
            if (++failures > 3 * static_cast<int>(urls.size())) {
                error = r.status == 0 ? r.error : "The server answered " + std::to_string(r.status) + ".";
                return r.status == 0 ? DownloadResult::Offline : DownloadResult::ServerError;
            }
            which = (which + 1) % urls.size();
            continue;
        }
        if (data.empty() || data.size() > e.size - have) {
            error = "The server sent the wrong part of the pack.";
            return DownloadResult::ServerError;
        }
        {
            std::ofstream f(part, std::ios::binary | std::ios::app);
            if (!f.write(data.data(), static_cast<std::streamsize>(data.size()))) {
                error = "Could not save the pack (disk full?).";
                return DownloadResult::WriteError;
            }
        }
        have += data.size();
        failures = 0;
    }
    if (progress) progress(have, e.size);
    if (hashFile(part) != e.sha256) {
        fs::remove(part, ec);
        error = "The download was damaged (checksum).";
        return DownloadResult::BadChecksum;
    }
    fs::remove(partSha, ec);
    fs::rename(part, final, ec);
    if (ec) {  // the old pack is open (mounted): it is swapped in at the next start
        const fs::path pending = fs::path(final).concat(".new");
        fs::remove(pending, ec);
        fs::rename(part, pending, ec);
        if (ec) {
            error = "Could not save the pack.";
            return DownloadResult::WriteError;
        }
    }
    return DownloadResult::Ok;
}

bool downloadIcon(const ListEntry& e, const std::string& listUrl, const fs::path& file) {
    std::error_code ec;
    if (fs::exists(file, ec)) return true;
    if (e.icon.empty()) return false;
    const std::string url = resolveUrl(listUrl, e.icon);
    if (url.empty()) return false;
    const net::HttpResponse r = net::httpRequest("GET", url, "", {}, 15000);
    static const char kPng[] = "\x89PNG\r\n\x1a\n";
    if (r.status != 200 || r.body.size() > (256u << 10) || r.body.compare(0, 8, kPng, 8) != 0) return false;
    fs::create_directories(file.parent_path(), ec);
    const fs::path part = file.string() + ".part";
    {
        std::ofstream out(part, std::ios::binary | std::ios::trunc);
        if (!out.write(r.body.data(), static_cast<std::streamsize>(r.body.size()))) return false;
    }
    fs::rename(part, file, ec);
    return !ec;
}

int promotePending(const fs::path& dir) {
    int n = 0;
    std::error_code ec;
    std::vector<fs::path> pend;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
        if (it->path().extension() == ".new") pend.push_back(it->path());
    for (const fs::path& p : pend) {
        fs::path target = p;
        target.replace_extension();  // X.mvrpack.new -> X.mvrpack
        // Keep the working pack until the new one is in place (Beta 7 review): old -> .old, new -> live, then drop .old;
        // a failed swap puts the old one back, so a crash or a locked file never leaves no pack at all.
        std::error_code e2;
        fs::path old = target;
        old += ".old";
        fs::remove(old, e2);
        const bool hadOld = fs::exists(target, e2);
        if (hadOld) {
            fs::rename(target, old, e2);
            if (e2) continue;  // the live pack is locked: try again next start
        }
        fs::rename(p, target, e2);
        if (e2) {
            if (hadOld) { std::error_code e3; fs::rename(old, target, e3); }
            continue;
        }
        if (hadOld) fs::remove(old, e2);
        // A from-file update carries its "installed from file" mark along (ThemePack.cpp installPackFile).
        fs::path waitMark = p, liveMark = target;
        waitMark += ".local";
        liveMark += ".local";
        if (fs::exists(waitMark, e2)) fs::rename(waitMark, liveMark, e2);
        ++n;
    }
    return n;
}

bool outdated(const PackList& list, const InstalledVersions& installed, const std::string& id) {
    const ListEntry* e = list.find(id);
    if (!e || e->version.empty()) return false;
    bool any = false;
    for (const auto& [iid, ver] : installed) {
        if (iid != id) continue;
        any = true;
        // Current: the same version text, or a newer one. compareVersions answers 0 for text it cannot read (review), so
        // "0" alone never means current: a different, unreadable version is an update (once: the new copy then matches).
        if (ver.empty() || ver == e->version || update::compareVersions(ver, e->version) > 0) return false;  // one current copy is enough
    }
    return any;
}

std::vector<std::string> upToDate(const PackList& list, const InstalledVersions& installed) {
    std::vector<std::string> out;
    for (const auto& [id, ver] : installed)
        if (!outdated(list, installed, id) && std::find(out.begin(), out.end(), id) == out.end()) out.push_back(id);
    return out;
}

std::vector<std::string> downloadOrder(const PackList& list, const std::vector<std::string>& want,
                                       const std::vector<std::string>& have) {
    std::vector<std::string> out;
    // An installed style can gain a new shared dependency. Walk its edges
    // even when its own file can be reused; never fetch a shared pack twice.
    const std::set<std::string> installed(have.begin(), have.end());
    std::set<std::string> done, visiting;
    std::function<void(const std::string&)> visit = [&](const std::string& id) {
        if (done.count(id) || visiting.count(id)) return;
        const ListEntry* e = list.find(id);
        if (!e) return;
        visiting.insert(id);
        for (const std::string& r : e->requires_) visit(r);
        visiting.erase(id);
        done.insert(id);
        if (!installed.count(id)) out.push_back(id);
    };
    for (const std::string& id : want) visit(id);
    return out;
}

}  // namespace mvr::packs
