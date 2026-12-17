#pragma once
#include <cstddef>
#include <thread>
#include <utility>

namespace mvr::previewjobs {
// Optional work must never prevent the editor from opening. The caller
// checks joinable() and can fall back to the foreground path.
template<class Job>
std::thread launch(Job&& job) noexcept {
    try {
        return std::thread(std::forward<Job>(job));
    } catch (...) {
        return {};
    }
}

// A missing surface or empty fingerprint means the cache cannot be used.
template<class Job>
auto tryRead(Job&& job) noexcept -> decltype(job()) {
    try {
        return job();
    } catch (...) {
        return {};
    }
}

// Bound decoded pixels, independently of compressed file sizes. A single
// oversize sheet must not push every previously warmed sheet out of cache.
constexpr bool fits(std::size_t pitch, std::size_t rows, std::size_t budget) {
    return pitch && rows && pitch <= budget / rows;
}
}  // namespace mvr::previewjobs
