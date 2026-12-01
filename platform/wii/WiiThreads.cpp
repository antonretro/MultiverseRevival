// Wii: std::thread::detach() (ours, platform glue).
// devkitPPC's pthread_detach (newlib libsysbase) calls __syscall_thread_detach, which libogc does not provide, so every
// std::thread(...).detach() ended the game (std::terminate) the moment it ran: seen in Dolphin at the update check, and
// the online probe / upload, the levels hub and the editor's theme previews detach threads too.
// Here a detached thread is handed to one reaper thread that joins it, so its stack is freed when it ends, the same
// result as detach on other systems.
#ifdef __WII__
#include <pthread.h>
#include <condition_variable>
#include <deque>
#include <mutex>

namespace {
std::mutex& lock() { static std::mutex m; return m; }
std::condition_variable& wake() { static std::condition_variable c; return c; }
std::deque<pthread_t>& queue() { static std::deque<pthread_t> q; return q; }

void* reaper(void*) {
    for (;;) {
        pthread_t t;
        {
            std::unique_lock<std::mutex> l(lock());
            wake().wait(l, [] { return !queue().empty(); });
            t = queue().front();
            queue().pop_front();
        }
        pthread_join(t, nullptr);  // waits for that thread to end, then its stack goes back
    }
    return nullptr;
}
}  // namespace

extern "C" int __syscall_thread_detach(pthread_t thread) {
    static bool started = false;
    {
        std::lock_guard<std::mutex> l(lock());
        if (!started) {
            pthread_t r;
            if (pthread_create(&r, nullptr, reaper, nullptr) != 0) return 0;  // no reaper: the thread just isn't freed
            started = true;
        }
        queue().push_back(thread);
    }
    wake().notify_one();
    return 0;
}
#endif
