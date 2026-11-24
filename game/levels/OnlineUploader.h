#pragma once
#include <atomic>
#include <memory>
#include <string>
#include <thread>
#include "game/levels/OnlineLevelStore.h"
#include "game/levels/StageService.h"

namespace mvr {

// Uploads (or updates) one level on a worker thread: the editor's "Upload level online". start() returns at once; poll() each
// frame gives the player-facing result when it is ready. The thread is detached and only touches shared state it co-owns, so
// quitting the game mid-upload is safe. The upload needs a clear proof and keeps the edit key (see runUpload).
class OnlineUploader {
public:
    OnlineUploader(std::shared_ptr<IStageService> service, std::shared_ptr<OnlineLevelStore> store)
        : svc_(std::move(service)), store_(std::move(store)) {}

    bool busy() const { return state_ && !state_->done; }

    // False (and nothing started) when an upload is already running. `levelKey` = the level's file name ("My level.sfmb_map").
    bool start(const std::string& levelKey, const std::string& code, const std::string& thumbnailFile = "") {
        if (busy() || !svc_ || !store_) return false;
        auto st = std::make_shared<State>();
        state_ = st;
        std::shared_ptr<IStageService> svc = svc_;
        std::shared_ptr<OnlineLevelStore> store = store_;
        std::thread([st, svc, store, levelKey, code, thumbnailFile] {
            try {
                UploadResult r;
                runUpload(*svc, *store, levelKey, code, r, thumbnailFile);
                st->message = r.message;
                st->shareCode = r.shareCode;
            } catch (...) {
                st->message = "Something went wrong talking to the server.";
            }
            st->done = true;
        }).detach();
        return true;
    }

    // True once, with the message (and the share code when there is one), when a started upload has finished.
    bool poll(std::string& message, std::string* shareCode = nullptr) {
        if (!state_ || !state_->done) return false;
        message = state_->message;
        if (shareCode) *shareCode = state_->shareCode;
        state_.reset();
        return true;
    }

private:
    struct State {
        std::atomic<bool> done{false};
        std::string message, shareCode;
    };
    std::shared_ptr<IStageService> svc_;
    std::shared_ptr<OnlineLevelStore> store_;
    std::shared_ptr<State> state_;
};

}  // namespace mvr
