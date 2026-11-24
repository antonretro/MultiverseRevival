#pragma once
#include <atomic>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace mvr::update {

// The update check: at startup the game asks <server>/version.json (a tiny file; the downloads themselves live on GitHub Releases,
// Drive, MediaFire ...) on a worker thread with a short timeout, and fails silently. Format and rules: docs/server_api.md
// "The update notice". The entry shape ("Version", "Date", "Title", "Changes") is the one of data/ours/changelog.json.
struct Info {
    std::string version, date, title;
    std::vector<std::string> changes;
    std::string page;       // the download page
    std::string windows, android, wiiu;  // optional per-platform links
    int build = 0;
};

// Version order: "1.0 Beta" < "1.0 Beta 2" < "1.0 Beta 10" < "1.0" < "1.0.1" < "1.1 Beta" < "1.1". -1 / 0 / 1; 0 also when a string
// is not a version (nothing then counts as newer).
int compareVersions(std::string_view a, std::string_view b);

// https only, no user info, a host on the allow list (or a subdomain of one). Same list as server/mvr_server/version.py.
bool allowedUrl(std::string_view url);

// Parses a /version.json reply. False when it is not valid (bad JSON, bad version, a link that is not allowed, too many or too long lines).
bool parse(std::string_view json, Info& out);

// "windows", "android", "wiiu" or "other": the key of this build in the file's Downloads.
const char* platformName();

// The link to open for this build: its own download, else the release page. "" when there is none.
std::string linkFor(const Info& info, std::string_view platform);

// True when `info` is a version newer than `current` (e.g. MVR_VERSION).
bool isNewer(const Info& info, std::string_view current);

// One check on a worker thread. start() returns at once. poll() gives true once, with `out`, only when a NEWER version was found;
// any failure (offline, timeout, junk, not newer) just ends quietly and poll() stays false.
class Checker {
public:
    bool busy() const { return state_ && !state_->done; }
    bool start(const std::string& baseUrl, const std::string& currentVersion, int timeoutMs = 3000);
    bool poll(Info& out);

private:
    struct State {
        std::atomic<bool> done{false};
        bool found = false;
        Info info;
    };
    std::shared_ptr<State> state_;
};

}  // namespace mvr::update
