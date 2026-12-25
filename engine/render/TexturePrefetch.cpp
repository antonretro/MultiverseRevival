#include "engine/render/TexturePrefetch.h"
#include "engine/render/PreviewJobs.h"
#include <SDL.h>
#include <algorithm>
#include <array>
#include <cctype>
#include <memory>
#include <set>
#include <condition_variable>
#include <deque>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include "engine/platform/Vfs.h"

namespace mvr::prefetch {
namespace {
#ifdef __ANDROID__
constexpr size_t kMaxBytes = 24u << 20;
constexpr int kWorkers = 1;  // one transient sheet alongside the retained pixels
#else
constexpr size_t kMaxBytes = 96u << 20;
constexpr int kWorkers = 2;
#endif

struct Entry {
    enum State { Queued, Running, Done } state = Queued;
    SDL_Surface* surface = nullptr;
    size_t bytes = 0;
    uint64_t order = 0;
    std::filesystem::path path;  // as asked for (the key is lower-cased on Windows)
    bool added = false;          // asked for by add() (a picker picture's warm-up): request() leaves it alone, forget() drops it
    bool orphan = false;         // forgotten while decoding: freed as soon as the decode ends
};

class Pool {
public:
    Pool() {
        for (auto& t : threads_) {
            t = previewjobs::launch([this] { work(); });
            if (!t.joinable()) break;  // keep any worker already running
        }
    }
    ~Pool() {
        {
            std::lock_guard<std::mutex> lock(m_);
            quit_ = true;
        }
        cv_.notify_all();
        for (auto& t : threads_) if (t.joinable()) t.join();
        for (auto& [k, e] : map_)
            if (e.surface) SDL_FreeSurface(e.surface);
    }
    static std::string keyOf(const std::filesystem::path& p) {
        std::string k = p.lexically_normal().generic_string();
        std::replace(k.begin(), k.end(), '\\', '/');  // MinGW's generic_string() keeps backslashes (see Vfs keyText)
#ifdef _WIN32
        for (char& c : k) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));  // case-insensitive file names
#endif
        return k;
    }

    void request(const std::vector<std::filesystem::path>& files) {
        if (!threads_.front().joinable()) return;
        std::lock_guard<std::mutex> lock(m_);
        std::deque<std::string> keep;  // add()'s files stay queued (b6-pickerperf)
        for (const std::string& k : queue_) {  // an older request's files that never started
            auto it = map_.find(k);
            if (it != map_.end() && it->second.added) keep.push_back(k);
            else map_.erase(k);
        }
        queue_ = std::move(keep);
        std::set<std::string> wanted;
        for (const auto& f : files) wanted.insert(keyOf(f));
        for (auto it = map_.begin(); it != map_.end();)  // decoded for an older request and never taken (a card only hovered)
            if (it->second.state == Entry::Done && !it->second.added && !wanted.count(it->first)) {
                if (it->second.surface) SDL_FreeSurface(it->second.surface);
                bytes_ -= it->second.bytes;
                it = map_.erase(it);
            } else {
                ++it;
            }
        for (const auto& f : files) {
            const std::string k = keyOf(f);
            if (auto e = map_.find(k); e != map_.end()) {
                e->second.added = false;  // the switch wants it too: forget() no longer drops it
                e->second.orphan = false;
                continue;
            }
            map_[k].order = ++counter_;
            map_[k].path = f;
            queue_.push_back(k);
            ++stats_.requested;
        }
        cv_.notify_all();
    }

    void add(const std::vector<std::filesystem::path>& files) {
        if (!threads_.front().joinable()) return;
        std::lock_guard<std::mutex> lock(m_);
        for (const auto& f : files) {
            const std::string k = keyOf(f);
            if (auto e = map_.find(k); e != map_.end()) {
                e->second.orphan = false;  // wanted again while its decode runs
                continue;
            }
            map_[k].order = ++counter_;
            map_[k].path = f;
            map_[k].added = true;
            queue_.push_back(k);
            ++stats_.requested;
        }
        cv_.notify_all();
    }

    int pending(const std::vector<std::filesystem::path>& files) {
        std::lock_guard<std::mutex> lock(m_);
        int n = 0;
        for (const auto& f : files) {
            auto it = map_.find(keyOf(f));
            if (it != map_.end() && it->second.state != Entry::Done) ++n;
        }
        return n;
    }

    void forget(const std::vector<std::filesystem::path>& files) {
        std::lock_guard<std::mutex> lock(m_);
        for (const auto& f : files) {
            const std::string k = keyOf(f);
            auto it = map_.find(k);
            if (it == map_.end() || !it->second.added) continue;
            if (it->second.state == Entry::Running) { it->second.orphan = true; continue; }
            if (it->second.state == Entry::Queued) {
                for (auto q = queue_.begin(); q != queue_.end(); ++q)
                    if (*q == k) { queue_.erase(q); break; }
            } else if (it->second.surface) {
                SDL_FreeSurface(it->second.surface);
                bytes_ -= it->second.bytes;
            }
            map_.erase(it);
        }
    }

    // share: a picker picture is being drawn (ShareScope). A file a switch request() asked for is copied, not taken, so
    // Apply still finds it decoded (review of 200bb342); add()ed files are taken as usual.
    SDL_Surface* take(const std::filesystem::path& file, bool share = false) {
        const std::string k = keyOf(file);
        std::unique_lock<std::mutex> lock(m_);
        auto it = map_.find(k);
        if (it == map_.end()) return nullptr;
        if (it->second.state == Entry::Queued) {  // not started: the caller is faster loading it itself
            if (share && !it->second.added) return nullptr;  // (the switch still wants it decoded)
            for (auto q = queue_.begin(); q != queue_.end(); ++q)
                if (*q == k) { queue_.erase(q); break; }
            map_.erase(it);
            ++stats_.queuedMisses;
            return nullptr;
        }
        done_.wait(lock, [&] { auto f = map_.find(k); return f == map_.end() || f->second.state == Entry::Done; });
        it = map_.find(k);
        if (it == map_.end()) return nullptr;
        if (share && !it->second.added) {
            SDL_Surface* copy = it->second.surface ? SDL_DuplicateSurface(it->second.surface) : nullptr;
            if (copy) ++stats_.hits;
            return copy;
        }
        SDL_Surface* s = it->second.surface;
        bytes_ -= it->second.bytes;
        map_.erase(it);
        if (s) ++stats_.hits;
        return s;
    }

    Stats stats() {
        std::lock_guard<std::mutex> lock(m_);
        return stats_;
    }

private:
    void work() {
        for (;;) {
            std::string k;
            std::filesystem::path path;
            {
                std::unique_lock<std::mutex> lock(m_);
                cv_.wait(lock, [&] { return quit_ || !queue_.empty(); });
                if (quit_) return;
                k = std::move(queue_.front());
                queue_.pop_front();
                auto it = map_.find(k);
                if (it == map_.end()) continue;
                it->second.state = Entry::Running;
                path = std::move(it->second.path);
            }
            SDL_Surface* s = previewjobs::tryRead([&] { return vfs::loadSurface(path); });
            if (s && !previewjobs::fits(s->pitch, s->h, kMaxBytes)) {
                SDL_FreeSurface(s);
                s = nullptr;  // foreground load still works
            }
            {
                std::lock_guard<std::mutex> lock(m_);
                auto it = map_.find(k);
                if (it == map_.end() || it->second.orphan) {
                    if (s) SDL_FreeSurface(s);
                    if (it != map_.end()) map_.erase(it);
                } else {
                    it->second.state = Entry::Done;
                    it->second.surface = s;
                    it->second.bytes = s ? static_cast<size_t>(s->pitch) * s->h : 0;
                    bytes_ += it->second.bytes;
                    trim();
                }
            }
            done_.notify_all();
        }
    }
    // Over the cap: the oldest decoded pictures nobody took go.
    void trim() {
        while (bytes_ > kMaxBytes) {
            // Picker warm-ups (add()) go before a switch's files, so they never push out what Apply is about to use.
            auto oldest = map_.end();
            for (int pass = 0; pass < 2 && oldest == map_.end(); ++pass)
                for (auto it = map_.begin(); it != map_.end(); ++it)
                    if (it->second.state == Entry::Done && it->second.surface && (pass == 1 || it->second.added) &&
                        (oldest == map_.end() || it->second.order < oldest->second.order)) oldest = it;
            if (oldest == map_.end()) return;
            SDL_FreeSurface(oldest->second.surface);
            bytes_ -= oldest->second.bytes;
            map_.erase(oldest);
        }
    }

    std::mutex m_;
    std::condition_variable cv_, done_;
    std::map<std::string, Entry> map_;
    std::deque<std::string> queue_;
    std::array<std::thread, kWorkers> threads_;
    size_t bytes_ = 0;
    uint64_t counter_ = 0;
    bool quit_ = false;
    Stats stats_;
};

int gShareDepth = 0;  // ShareScope (UI thread only)

std::unique_ptr<Pool>& poolRef() {
    static std::unique_ptr<Pool> p;
    return p;
}
Pool& pool() {
    auto& p = poolRef();
    if (!p) p = std::make_unique<Pool>();
    return *p;
}
}  // namespace

void request(const std::vector<std::filesystem::path>& files) {
#if !defined(__3DS__) && !defined(__EMSCRIPTEN__)
    pool().request(files);
#else
    (void)files;
#endif
}
SDL_Surface* take(const std::filesystem::path& file) {
#if !defined(__3DS__) && !defined(__EMSCRIPTEN__)
    // Nothing was ever requested: nothing to take. Do not create the pool (two worker threads) just to answer "no": every
    // TextureCache::get() asks first, so programs that never preview a style (tests, a plain level) used to start the workers
    // and leave them running into exit, where they were joined during static destruction after SDL_Quit. That is the
    // intermittent access violation after "ALL PASSED" in mvr_costume_tests / mvr_hud_style_tests (about 1 run in 25).
    auto& p = poolRef();
    return p ? p->take(file, gShareDepth > 0) : nullptr;
#else
    (void)file;
    return nullptr;
#endif
}
ShareScope::ShareScope() { ++gShareDepth; }
ShareScope::~ShareScope() { --gShareDepth; }
void add(const std::vector<std::filesystem::path>& files) {
#if !defined(__3DS__) && !defined(__EMSCRIPTEN__)
    if (!files.empty()) pool().add(files);
#else
    (void)files;
#endif
}
int pending(const std::vector<std::filesystem::path>& files) {
    auto& p = poolRef();
    return p ? p->pending(files) : 0;
}
void forget(const std::vector<std::filesystem::path>& files) {
    if (auto& p = poolRef()) p->forget(files);
}
void shutdown() { poolRef().reset(); }
Stats stats() {
    auto& p = poolRef();
    return p ? p->stats() : Stats{};
}

}  // namespace mvr::prefetch
