#pragma once
#include <atomic>
#include <chrono>
#include <memory>
#include <string>
#include <thread>
#include "engine/net/Http.h"

namespace mvr {

// Options > "Server": asks <server>/api/health on a worker thread and reports what came back, so a player (or a tester with a
// new Android / Wii U build) can see whether the online layer works on that device. start() returns at once; poll() hands the
// result over once.
struct ProbeResult {
    bool ok = false;
    int ms = 0;
    int status = 0;
    std::string detail;  // "https://levels.antonretro.com  HTTP 200  83 ms" or the reason it failed
};

class OnlineProbe {
public:
    bool busy() const { return state_ && !state_->done; }

    bool start(const std::string& baseUrl) {
        if (busy()) return false;
        auto st = std::make_shared<State>();
        state_ = st;
        std::string url = baseUrl;
        while (!url.empty() && url.back() == '/') url.pop_back();
        std::thread([st, url] {
            const auto t0 = std::chrono::steady_clock::now();
            const net::HttpResponse r = net::httpRequest("GET", url + "/api/health", "", {}, 5000);
            ProbeResult p;
            p.ms = static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
            p.status = r.status;
            p.ok = r.ok() && r.body.find("\"ok\"") != std::string::npos;
            if (r.status == 0) p.detail = url + "  no answer: " + r.error;
            else p.detail = url + "  HTTP " + std::to_string(r.status) + "  " + std::to_string(p.ms) + " ms" + (p.ok ? "" : "  (not the level server?)");
            st->result = p;
            st->done = true;
        }).detach();
        return true;
    }

    bool poll(ProbeResult& out) {
        if (!state_ || !state_->done) return false;
        out = state_->result;
        state_.reset();
        return true;
    }

private:
    struct State {
        std::atomic<bool> done{false};
        ProbeResult result;
    };
    std::shared_ptr<State> state_;
};

}  // namespace mvr
