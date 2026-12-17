#include "game/editor/PreviewHashes.h"
#include <algorithm>
#include <filesystem>
#include <functional>
#include <sstream>
#include "engine/assets/StyleCatalog.h"
#include "engine/platform/Vfs.h"
#include "engine/render/PreviewJobs.h"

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
    return hashFolders(folders(roots, style));
}

std::vector<std::string> PreviewHashes::folders(const std::vector<std::string>& roots, const std::string& style) {
    std::vector<std::string> out;
    if (StyleCatalog::packFor(style)) {
        for (const fs::path& d : StyleCatalog::styleFolders(roots, style)) out.push_back(d.string());
        return out;
    }
    for (const std::string& root : roots)
        out.push_back((style == "SMB" && !vfs::exists(fs::path(root) / "Resources" / "GameThemes" / style)
                           ? fs::path(root) / "Resources" / "Sprite"
                           : fs::path(root) / "Resources" / "GameThemes" / style)
                          .string());
    // Pack folders that join this style's entry (the winning copy's art, or themes only a pack has; b6-styledupe): a change
    // there changes the entry's pictures too.
    for (const fs::path& d : StyleCatalog::twinPackFolders(roots, style)) out.push_back(d.string());
    return out;
}

std::string PreviewHashes::hashFolders(const std::vector<std::string>& dirs, const std::atomic<bool>* stop) {
    std::ostringstream h;
    for (const std::string& d : dirs) {
        if (stop && *stop) return {};
        const fs::path dir(d);
        if (!vfs::exists(dir)) continue;
        uint64_t sum = 0, count = 0;
        for (const auto& e : vfs::listRecursive(dir)) {  // names and sizes (packed files have no dates)
            sum = sum * 31 + std::hash<std::string>{}(e.path().filename().string()) + static_cast<uint64_t>(e.file_size());
            ++count;
        }
        h << d << ':' << count << ':' << sum << '\n';
    }
    h << "sample v1\n";  // bump when the sample stage changes
    return h.str();
}

void PreviewHashes::start(std::vector<std::string> roots, std::vector<std::string> styles) {
    if (started_) return;
    started_ = true;
    roots_ = std::move(roots);
    std::vector<std::string> waiting;
    {
        std::lock_guard<std::mutex> lock(m_);
        waiting.assign(todo_.begin(), todo_.end());  // any want() so far
    }
    // The folders on this (the main) thread: the worker never touches the StyleCatalog (b6-themespeed review).
    std::map<std::string, std::vector<std::string>> dirs;
    for (const std::string& s : waiting) dirs[s] = folders(roots_, s);
    for (const std::string& s : styles)
        if (!dirs.count(s)) dirs[s] = folders(roots_, s);
    {
        std::lock_guard<std::mutex> lock(m_);
        for (auto& [s, d] : dirs) dirs_[s] = std::move(d);
        for (std::string& s : styles)  // after any want() so far
            if (std::find(todo_.begin(), todo_.end(), s) == todo_.end()) todo_.push_back(std::move(s));
    }
#ifdef __3DS__
    // No thread (small stacks; the walk is a lookup in the pak's index): want() makes a style's fingerprint at once.
#else
    thread_ = previewjobs::launch([this] {
        try { run(); }
        catch (...) { stop_ = true; }  // want() can still serve visible cards
    });
#endif
}

void PreviewHashes::want(const std::string& style) {
    std::vector<std::string> dirs;
    const bool resolve = started_ && [&] {
        std::lock_guard<std::mutex> lock(m_);
        return !done_.count(style) && !dirs_.count(style);
    }();
    if (resolve) dirs = folders(roots_, style);  // main thread (a style that was not in start's list)
    if (started_ && (!thread_.joinable() || stop_)) {
        {
            std::lock_guard<std::mutex> lock(m_);
            if (done_.count(style)) return;
            if (!resolve) dirs = dirs_[style];
        }
        std::string h = previewjobs::tryRead([&] { return hashFolders(dirs); });
        std::lock_guard<std::mutex> lock(m_);
        done_[style] = std::move(h);
        const auto it = std::find(todo_.begin(), todo_.end(), style);
        if (it != todo_.end()) todo_.erase(it);
        return;
    }
    {
        std::lock_guard<std::mutex> lock(m_);
        if (done_.count(style)) return;
        if (resolve) dirs_[style] = std::move(dirs);
        const auto it = std::find(todo_.begin(), todo_.end(), style);
        if (it != todo_.end()) todo_.erase(it);
        todo_.push_front(style);
    }
    cv_.notify_one();
}

std::vector<std::string> PreviewHashes::queuedFolders(const std::string& style) {
    std::lock_guard<std::mutex> lock(m_);
    const auto it = dirs_.find(style);
    return it == dirs_.end() ? std::vector<std::string>() : it->second;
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
        std::vector<std::string> dirs;  // a copy: the worker reads nothing the main thread changes
        {
            std::unique_lock<std::mutex> lock(m_);
            cv_.wait(lock, [this] {
                while (!todo_.empty() && done_.count(todo_.front())) todo_.pop_front();
                return stop_ || !todo_.empty();
            });
            if (stop_) return;
            style = todo_.front();
            todo_.pop_front();
            const auto it = dirs_.find(style);
            if (it == dirs_.end()) continue;  // (every queued style has its folders; never walk without them)
            dirs = it->second;
        }
        std::string h = previewjobs::tryRead([&] { return hashFolders(dirs, &stop_); });
        if (stop_) return;  // closing: the destructor's join does not wait for the rest of the walk
        std::lock_guard<std::mutex> lock(m_);
        done_[style] = std::move(h);
    }
}

}  // namespace mvr
