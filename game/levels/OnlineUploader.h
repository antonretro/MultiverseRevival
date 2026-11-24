#pragma once
#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include "game/levels/StageService.h"

namespace mvr {

// Uploads one level code on a worker thread (the editor's "Upload level online"). start() returns at once; poll() each
// frame gives the player-facing result when it is ready. The thread is detached and only touches its own shared state,
// so quitting the game mid-upload is safe.
class OnlineUploader {
public:
    explicit OnlineUploader(std::shared_ptr<IStageService> service) : svc_(std::move(service)) {}

    bool busy() const { return state_ && !state_->done; }

    // False (and nothing started) when an upload is already running.
    bool start(const std::string& code) {
        if (busy() || !svc_) return false;
        auto st = std::make_shared<State>();
        state_ = st;
        std::shared_ptr<IStageService> svc = svc_;
        std::thread([st, svc, code] {
            try {
                svc->upload(code, st->message);
            } catch (...) {
                st->message = "Something went wrong talking to the server.";
            }
            st->done = true;
        }).detach();
        return true;
    }

    // True once, with the message, when a started upload has finished.
    bool poll(std::string& message) {
        if (!state_ || !state_->done) return false;
        message = state_->message;
        state_.reset();
        return true;
    }

private:
    struct State {
        std::atomic<bool> done{false};
        std::string message;
    };
    std::shared_ptr<IStageService> svc_;
    std::shared_ptr<State> state_;
};

}  // namespace mvr
