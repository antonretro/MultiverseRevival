#pragma once
// The missing-pack prompt's download (Beta 7, Anthony Dec 14: "if a level requires a specific one then it will be asking
// you to download. It will download it from the server."): fetches packs by id from the signed list on a worker thread
// (PackDownload.h: sha256 checked, resumable) into the first ThemePacks folder. poll() runs on the main thread: it mounts
// each finished pack at once (vfs::mount over the game folder), so a costume is wearable in the level being played.
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace mvr::packs {

class PackFetch {
public:
    // Starts fetching `ids` (and what they need first), unless a fetch is already running (false then).
    bool start(const std::vector<std::string>& ids);
    bool busy() const;
    struct Done {
        bool finished = false;  // the whole fetch ended this poll
        bool ok = false;
        int mounted = 0;        // packs mounted this poll
        std::string message;    // what to tell the player when finished
    };
    Done poll();  // main thread, once a frame
    // "Installing 3 / 20: Costume: Bowser (45%)" while busy, "" otherwise (the Theme Packs screen's footer).
    std::string progressText() const;
    float progress() const;  // 0..1 over the whole fetch (packs done + the current one's share); 0 when idle
    // Ids mounted so far by this fetcher (the Theme Packs screen marks them installed).
    std::vector<std::string> mountedIds() const;

private:
    struct State {
        mutable std::mutex mu;
        bool running = false, finished = false, ok = false;
        std::vector<std::string> readyFiles;  // downloaded, not yet mounted
        std::vector<std::string> mounted;     // ids, once poll() mounted them
        std::string message;
        int done = 0, total = 0, percent = 0;
        std::string current;  // the pack's shown name
    };
    std::shared_ptr<State> st_ = std::make_shared<State>();
};

}  // namespace mvr::packs
