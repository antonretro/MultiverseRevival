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
    // per data folder). Slow: a folder walk. Main thread only (asks the StyleCatalog).
    static std::string compute(const std::vector<std::string>& roots, const std::string& style);
    // The folders compute walks for a style. Main thread only: it reads the StyleCatalog's pack list, which every new
    // LevelViewer rebuilds (setDataDirs) on the main thread.
    static std::vector<std::string> folders(const std::vector<std::string>& roots, const std::string& style);
    // The fingerprint of those folders. Any thread (no StyleCatalog). `stop` is checked between folders.
    static std::string hashFolders(const std::vector<std::string>& dirs, const std::atomic<bool>* stop = nullptr);

    bool started() const { return started_; }
    // Starts the worker once: the styles in this order. Their folders are worked out here (main thread); the worker only
    // gets copies of the folder names. (3DS: no thread, want() makes the fingerprint at once - the files are in the
    // pak's index in RAM there, and 3DS thread stacks are small.)
    void start(std::vector<std::string> roots, std::vector<std::string> styles);
    // Moves a style to the front of the worker's list (a picture of it is waiting). Main thread.
    void want(const std::string& style);
    // The style's fingerprint when the worker has made it.
    bool ready(const std::string& style, std::string& out);
    // Tests: the folder names handed to the worker for a style (empty when it has none yet).
    std::vector<std::string> queuedFolders(const std::string& style);

private:
    void run();
    std::vector<std::string> roots_;  // main thread only
    std::mutex m_;
    std::condition_variable cv_;
    std::deque<std::string> todo_;
    std::map<std::string, std::vector<std::string>> dirs_;  // style -> its folders (plain copies, made on the main thread)
    std::map<std::string, std::string> done_;
    std::atomic<bool> stop_{false};
    bool started_ = false;
    std::thread thread_;
};

}  // namespace mvr
