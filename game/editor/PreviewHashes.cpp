#include "game/editor/PreviewHashes.h"
#include <algorithm>
#include <filesystem>
#include <functional>
#include <sstream>
#include "engine/assets/StyleCatalog.h"
#include "engine/platform/Vfs.h"

namespace mvr {

namespace fs = std::filesystem;

PreviewHashes::~PreviewHashes() {
    {
        std::lock_guard<std::mutex> lock(m_);
        stop_ = true;
    }
    cv_.notify_all();
    if (thread_.joinable()) thread_.join();
}

// Same text as the Editor's styleHash always made (the saved hash.txt files stay valid).
std::string PreviewHashes::compute(const std::vector<std::string>& roots, const std::string& style) {
    std::ostringstream h;
    std::vector<fs::path> dirs;
    for (const std::string& root : roots)
        dirs.push_back(style == "SMB" && !vfs::exists(fs::path(root) / "Resources" / "GameThemes" / style)
                           ? fs::path(root) / "Resources" / "Sprite"
                           : fs::path(root) / "Resources" / "GameThemes" / style);
    if (StyleCatalog::packFor(style)) dirs = StyleCatalog::styleFolders(roots, style);
    for (const fs::path& dir : dirs) {
        if (!vfs::exists(dir)) continue;
        uint64_t sum = 0, count = 0;
        for (const auto& e : vfs::listRecursive(dir)) {  // names and sizes (packed files have no dates)
            sum = sum * 31 + std::hash<std::string>{}(e.path().filename().string()) + static_cast<uint64_t>(e.file_size());
            ++count;
        }
        h << dir.string() << ':' << count << ':' << sum << '\n';
    }
    h << "sample v1\n";  // bump when the sample stage changes
    return h.str();
}

void PreviewHashes::start(std::vector<std::string> roots, std::vector<std::string> styles) {
    if (started_) return;
    started_ = true;
    roots_ = std::move(roots);
    {
        std::lock_guard<std::mutex> lock(m_);
        for (std::string& s : styles)  // after any want() so far
            if (std::find(todo_.begin(), todo_.end(), s) == todo_.end()) todo_.push_back(std::move(s));
    }
    thread_ = std::thread([this] { run(); });
}

void PreviewHashes::want(const std::string& style) {
    {
        std::lock_guard<std::mutex> lock(m_);
        if (done_.count(style)) return;
        const auto it = std::find(todo_.begin(), todo_.end(), style);
        if (it != todo_.end()) todo_.erase(it);
        todo_.push_front(style);
    }
    cv_.notify_one();
}

bool PreviewHashes::ready(const std::string& style, std::string& out) {
    std::lock_guard<std::mutex> lock(m_);
    const auto it = done_.find(style);
    if (it == done_.end()) return false;
    out = it->second;
    return true;
}

void PreviewHashes::run() {
    while (true) {
        std::string style;
        {
            std::unique_lock<std::mutex> lock(m_);
            cv_.wait(lock, [this] {
                while (!todo_.empty() && done_.count(todo_.front())) todo_.pop_front();
                return stop_ || !todo_.empty();
            });
            if (stop_) return;
            style = todo_.front();
            todo_.pop_front();
        }
        std::string h = compute(roots_, style);
        std::lock_guard<std::mutex> lock(m_);
        done_[style] = std::move(h);
    }
}

}  // namespace mvr
