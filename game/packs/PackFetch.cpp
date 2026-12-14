#include "game/packs/PackFetch.h"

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
    }
    const std::vector<fs::path> dirs = themePacksDirs();
    const fs::path dir = dirs.empty() ? fs::path(vfs::userDir()) / "ThemePacks" : dirs.front();
    std::thread([st = st_, ids, dir] {
        std::string error;
        PackList list;
        const std::string url = defaultListUrl();
        bool ok = fetchPackList(url, dir / ".list", list, error);
        int got = 0;
        if (ok) {
            // Already on disk (a pack downloaded before but not mounted, e.g. waiting as .new) still counts as "have".
            std::vector<std::string> have;
            for (const std::string& id : ids)
                if (std::error_code ec; fs::exists(dir / (id + ".mvrpack"), ec)) have.push_back(id);
            const std::vector<std::string> order = downloadOrder(list, ids, have);
            if (order.empty() && have.empty()) {
                ok = false;
                error = "The pack is not on the server.";
            }
            for (const std::string& id : order) {
                const ListEntry* e = list.find(id);
                if (!e) continue;
                std::string err;
                const DownloadResult r = downloadPack(*e, url, dir, [](uint64_t, uint64_t) { return true; }, err);
                if (r != DownloadResult::Ok) {
                    ok = false;
                    error = err.empty() ? downloadResultText(r) : err;
                    break;
                }
                ++got;
                std::lock_guard<std::mutex> lock(st->mu);
                st->readyFiles.push_back((dir / (id + ".mvrpack")).string());
            }
        }
        std::lock_guard<std::mutex> lock(st->mu);
        st->ok = ok;
        st->message = ok ? (got == 1 ? "Downloaded! The costume is ready." : "Downloaded! The costumes are ready.")
                         : "Download failed: " + (error.empty() ? std::string("no connection") : error);
        st->finished = true;
        st->running = false;
    }).detach();
    return true;
}

bool PackFetch::busy() const {
    std::lock_guard<std::mutex> lock(st_->mu);
    return st_->running;
}

PackFetch::Done PackFetch::poll() {
    Done d;
    std::vector<std::string> files;
    {
        std::lock_guard<std::mutex> lock(st_->mu);
        files.swap(st_->readyFiles);
        if (st_->finished) {
            st_->finished = false;
            d.finished = true;
            d.ok = st_->ok;
            d.message = st_->message;
        }
    }
    for (const std::string& f : files)
        if (vfs::mount(f, vfs::baseDir())) ++d.mounted;
    return d;
}

}  // namespace mvr::packs
