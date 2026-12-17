#pragma once
#include <future>
#include <utility>

namespace mvr::preview {
// Card caching is optional. A platform out of worker threads must still be able
// to display the picker. Never put an invalid future in the polling queues.
template<class Work>
auto start(Work&& work) noexcept -> std::future<decltype(work())> {
    try {
        return std::async(std::launch::async, std::forward<Work>(work));
    } catch (...) {
        return {};
    }
}

// Both the decode and encode paths already handle null / zero as an unavailable
// cache entry. Apply the same rule on exceptions, including during menu teardown.
template<class T>
T finish(std::future<T>& job) noexcept {
    if (!job.valid()) return {};
    try {
        return job.get();
    } catch (...) {
        return {};
    }
}
} // namespace mvr::preview
