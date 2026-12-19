#include "game/packs/PackFetch.h"

#include <algorithm>
#include <filesystem>
#include <thread>

#include "engine/platform/Vfs.h"
#include "game/packs/PackDownload.h"
#include "game/packs/PackMount.h"

namespace mvr::packs {

namespace fs = std::filesystem;

bool PackFetch::start(const std::vector<std::string>& ids) {
    {
        std::lock_guard<std::mutex> lock(st_->mu);
        if (st_->running) return false;
        st_->running = true;
        st_->finished = st_->ok = false;
        st_->message.clear();
        st_->done = st_->total = st_->percent = 0;
        st_->waiting = 0;
        st_->visibleUntil = {};
        st_->index = 0;
        st_->mountFailed = false;
        st_->failedPack.clear();
        st_->current = ids.size() == 1 ? ids.front() : "Theme packs";
    }
    const std::vector<fs::path> dirs = themePacksDirs();
    const fs::path dir = dirs.empty() ? fs::path(vfs::userDir()) / "ThemePacks" : dirs.front();
    const InstalledVersions installed = installedVersions();  // main thread: lastMount() is not shared with the worker
    std::thread([st = st_, ids, dir, installed] {
        std::string error;
        PackList list;
        const std::string url = defaultListUrl();
        bool ok = false;
        int got = 0;
        try {  // never let an exception out of a detached thread (Beta 7 review)
        ok = fetchPackList(url, dir / ".list", list, error);
        // An empty request refreshes just the signed catalog. Never install
        // anything until the player has seen the required packs and size.
        if (ok && !ids.empty()) {
            // "Have" (Beta 7 review): every pack in use whose version is current against the signed list, the ones it
            // needs (MarioCore) included, so a style never fetches MarioCore again. An older installed pack is fetched
            // (an update). A pack already waiting as .new (downloaded earlier, used at the next start) counts too.
            std::vector<std::string> have = upToDate(list, installed);
            for (const ListEntry& e : list.packs)
                if (std::error_code ec; fs::exists(dir / (e.id + ".mvrpack.new"), ec)) have.push_back(e.id);
            const std::vector<std::string> order = downloadOrder(list, ids, have);
            bool wanted = false;  // something asked for is on the list at all
            for (const std::string& id : ids) wanted = wanted || list.find(id) != nullptr;
            if (order.empty() && !wanted) {
                ok = false;
                error = "The pack is not on the server.";
            }
            {
                std::lock_guard<std::mutex> lock(st->mu);
                st->total = static_cast<int>(order.size());
            }
            for (const std::string& id : order) {
                const ListEntry* e = list.find(id);
                if (!e) continue;
                {
                    std::lock_guard<std::mutex> lock(st->mu);
                    st->index = st->done + 1;
                    st->current = e->name.empty() ? id : e->name;
                    st->percent = 0;
                }
                std::string err;
                const DownloadResult r = downloadPack(*e, url, dir, [st](uint64_t done, uint64_t total) {
                    std::lock_guard<std::mutex> lock(st->mu);
                    st->percent = total ? static_cast<int>(done * 100 / total) : 0;
                    return true;
                }, err);
                if (r != DownloadResult::Ok) {
                    ok = false;
                    error = err.empty() ? downloadResultText(r) : err;
                    break;
                }
                ++got;
                clearInstalledFromFile(dir / (id + ".mvrpack"));  // the signed download replaced a pack installed from a file
                std::lock_guard<std::mutex> lock(st->mu);
                ++st->done;
                // The old copy was open (an update of a pack in use): the new one waits as .new and replaces it at the next
                // start (promotePending). Mounting <id>.mvrpack now would only lay the OLD pack over itself again.
                if (std::error_code ec; fs::exists(dir / (id + ".mvrpack.new"), ec)) ++st->waiting;
                else st->readyFiles.emplace_back((dir / (id + ".mvrpack")).string(), e->version);
            }
        }
        } catch (const std::exception& e) {
            ok = false;
            error = e.what();
        }
        std::lock_guard<std::mutex> lock(st->mu);
        st->ok = ok;
        // The caller (AppContext::tick) decides between "ready to use" and "restart to use"; this is the plain outcome.
        st->message = !ok ? "Download failed: " + (error.empty() ? std::string("no connection") : error)
                    : ids.empty() ? std::string("Pack list updated.")
                    : got == 0 ? std::string("Already installed and up to date.")
                    : got == 1 ? std::string("Downloaded!") : "Downloaded " + std::to_string(got) + " packs!";
        st->finished = true;
        st->running = false;
    }).detach();
    return true;
}

bool PackFetch::busy() const {
    std::lock_guard<std::mutex> lock(st_->mu);
    return st_->running;
}

PackFetch::Display PackFetch::display() const {
    std::lock_guard<std::mutex> lock(st_->mu);
    Display v;
    if (!st_->running && !st_->finished && std::chrono::steady_clock::now() >= st_->visibleUntil) return v;
    v.name = st_->current;
    if (!st_->running && !st_->finished) {
        v.finished = true;
        v.failed = !st_->ok;
        if (v.failed) {
            v.status = "Download failed";
            v.detail = st_->message;
            if (v.detail.find("Download failed: ") == 0) v.detail.erase(0, 17);
            if (st_->mountFailed) v.name = st_->failedPack;
        } else {
            v.status = st_->index ? (st_->waiting ? "Downloaded - restart to use" : "Download complete") : st_->message;
            if (st_->index) v.percent = 100;
        }
    } else if (!st_->index) {
        v.status = "Checking pack list...";
    } else {
        v.percent = std::clamp(st_->percent, 0, 100);
        v.status = v.percent == 100 ? "Verifying" : "Downloading";
        if (st_->total > 1) v.status += " " + std::to_string(st_->index) + " of " + std::to_string(st_->total);
    }
    return v;
}

std::string PackFetch::progressText() const {
    std::lock_guard<std::mutex> lock(st_->mu);
    if (!st_->running) return {};
    if (st_->total == 0) return "Getting the pack list...";
    return std::string(st_->percent == 100 ? "Verifying " : "Downloading ") + std::to_string(std::max(1, st_->index)) + " / " + std::to_string(st_->total) + ": " + st_->current +
           " (" + std::to_string(st_->percent) + "%)";
}

float PackFetch::progress() const {
    std::lock_guard<std::mutex> lock(st_->mu);
    if (!st_->running || st_->total <= 0) return 0.0f;
    const float f = (static_cast<float>(std::min(st_->done, st_->total)) + st_->percent / 100.0f) / static_cast<float>(st_->total);
    return std::min(1.0f, std::max(0.0f, f));
}

std::vector<std::string> PackFetch::mountedIds() const {
    std::lock_guard<std::mutex> lock(st_->mu);
    return st_->mounted;
}

PackFetch::Done PackFetch::poll() {
    Done d;
    std::vector<std::pair<std::string, std::string>> files;
    {
        std::lock_guard<std::mutex> lock(st_->mu);
        files.swap(st_->readyFiles);
        if (st_->finished) {
            st_->finished = false;
            d.finished = true;
            d.ok = st_->ok;
            d.message = st_->message;
            d.waiting = st_->waiting;
        }
    }
    for (const auto& [f, version] : files)
        if (vfs::mount(f, vfs::baseDir())) {
            ++d.mounted;
            std::lock_guard<std::mutex> lock(st_->mu);
            st_->mounted.push_back(fs::path(f).stem().string());
            st_->mountedVer.emplace_back(fs::path(f).stem().string(), version);
        } else {
            std::lock_guard<std::mutex> lock(st_->mu);
            st_->mountFailed = true;
            st_->failedPack = fs::path(f).stem().string();
        }
    if (d.finished) {
        std::lock_guard<std::mutex> lock(st_->mu);
        if (st_->mountFailed) {
            d.ok = st_->ok = false;
            d.message = st_->message = "Could not open the downloaded pack. Try installing it again.";
        }
        st_->visibleUntil = std::chrono::steady_clock::now() + std::chrono::seconds(d.ok ? 3 : 7);
    }
    return d;
}

bool PackFetch::mountFile(const fs::path& file, const std::string& id, const std::string& version) {
    if (!vfs::mount(file, vfs::baseDir())) return false;
    std::lock_guard<std::mutex> lock(st_->mu);
    st_->mounted.push_back(id);
    st_->mountedVer.emplace_back(id, version);
    return true;
}

InstalledVersions PackFetch::installedVersions() const {
    InstalledVersions out;
    for (const Installed& p : lastMount().packs)
        if (p.usable() || p.status == Status::Duplicate) out.emplace_back(p.manifest.id, p.manifest.version);
    std::lock_guard<std::mutex> lock(st_->mu);
    out.insert(out.end(), st_->mountedVer.begin(), st_->mountedVer.end());
    return out;
}

}  // namespace mvr::packs
