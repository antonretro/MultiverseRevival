// Theme picker pictures (b6-themespeed): the fingerprints of the styles' files (Editor::styleHash), made on one worker
// thread. A fingerprint walks a style's whole folder in every data folder (hundreds of files); on the UI thread those walks
// held the first pictures back for about a second when the picker opened and made stepping through the styles stutter.
// The picker now shows a style's saved pictures at once and checks them when its fingerprint is ready.
#pragma once
#include <atomic>
#include <condition_variable>
#include <deque>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace mvr {

class PreviewHashes {
public:
    PreviewHashes() = default;
    ~PreviewHashes();
    PreviewHashes(const PreviewHashes&) = delete;
    PreviewHashes& operator=(const PreviewHashes&) = delete;

    // The fingerprint of a style's files, as it is stored in ThemePreviews/<Style>/hash.txt (names and sizes of its files,
    // per data folder). Slow: a folder walk.
    static std::string compute(const std::vector<std::string>& roots, const std::string& style);

    bool started() const { return started_; }
    // Starts the worker once: the styles in this order.
    void start(std::vector<std::string> roots, std::vector<std::string> styles);
    // Moves a style to the front of the worker's list (a picture of it is waiting).
    void want(const std::string& style);
    // The style's fingerprint when the worker has made it.
    bool ready(const std::string& style, std::string& out);

private:
    void run();
    std::vector<std::string> roots_;
    std::mutex m_;
    std::condition_variable cv_;
    std::deque<std::string> todo_;
    std::map<std::string, std::string> done_;
    std::atomic<bool> stop_{false};
    bool started_ = false;
    std::thread thread_;
};

}  // namespace mvr
