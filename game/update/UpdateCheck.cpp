#include "game/update/UpdateCheck.h"
#include <algorithm>
#include <cctype>
#include <thread>
#include <nlohmann/json.hpp>
#include "engine/net/Http.h"
#include "engine/net/HttpWire.h"

namespace mvr::update {

namespace {

struct Key {
    bool ok = false;
    long nums[3] = {0, 0, 0};
    int kind = 1;  // 0 = beta of that number, 1 = the final release
    long beta = 0, revision = 0;
};

Key keyOf(std::string_view v) {
    Key k;
    std::string s(v);
    size_t i = 0;
    auto skip = [&] { while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) ++i; };
    skip();
    if (i < s.size() && (s[i] == 'v' || s[i] == 'V')) ++i;
    int n = 0;
    while (i < s.size() && std::isdigit(static_cast<unsigned char>(s[i]))) {
        if (n >= 3) return k;
        long x = 0;
        int digits = 0;
        while (i < s.size() && std::isdigit(static_cast<unsigned char>(s[i]))) { x = x * 10 + (s[i++] - '0'); if (++digits > 6) return k; }
        k.nums[n++] = x;
        if (i < s.size() && s[i] == '.' && i + 1 < s.size() && std::isdigit(static_cast<unsigned char>(s[i + 1]))) ++i;
    }
    if (n == 0) return k;
    skip();
    if (i < s.size()) {
        std::string word;
        while (i < s.size() && std::isalpha(static_cast<unsigned char>(s[i]))) word += static_cast<char>(std::tolower(static_cast<unsigned char>(s[i++])));
        if (word != "beta" && word != "b") return k;
        k.kind = 0;
        skip();
        long b = 0;
        int digits = 0;
        while (i < s.size() && std::isdigit(static_cast<unsigned char>(s[i]))) { b = b * 10 + (s[i++] - '0'); if (++digits > 6) return k; }
        k.beta = b;
        if (digits && i < s.size() && s[i] == '.') {
            ++i;
            int places = 0;
            while (i < s.size() && std::isdigit(static_cast<unsigned char>(s[i]))) {
                if (++places > 6) return k;
                k.revision = k.revision * 10 + (s[i++] - '0');
            }
            if (!places) return k;
        }
        skip();
        if (i < s.size()) return k;
    }
    k.ok = true;
    return k;
}

constexpr const char* kHosts[] = {"github.com", "githubusercontent.com", "drive.google.com", "mediafire.com", "antonretro.com",
                                  "anthonymicallef.ca", "itch.io", "gamejolt.com", "archive.org"};

}  // namespace

int compareVersions(std::string_view a, std::string_view b) {
    const Key ka = keyOf(a), kb = keyOf(b);
    if (!ka.ok || !kb.ok) return 0;
    for (int i = 0; i < 3; ++i)
        if (ka.nums[i] != kb.nums[i]) return ka.nums[i] < kb.nums[i] ? -1 : 1;
    if (ka.kind != kb.kind) return ka.kind < kb.kind ? -1 : 1;
    if (ka.beta != kb.beta) return ka.beta < kb.beta ? -1 : 1;
    if (ka.revision != kb.revision) return ka.revision < kb.revision ? -1 : 1;
    return 0;
}

bool allowedUrl(std::string_view url) {
    if (url.size() > 400 || url.compare(0, 8, "https://") != 0) return false;
    const net::ParsedUrl u = net::parseUrl(std::string(url));  // rejects user info, spaces, bad ports
    if (!u.ok || !u.https) return false;
    std::string h = u.host;
    std::transform(h.begin(), h.end(), h.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    for (const char* a : kHosts) {
        const std::string allowed = a;
        if (h == allowed) return true;
        if (h.size() > allowed.size() && h.compare(h.size() - allowed.size() - 1, std::string::npos, "." + allowed) == 0) return true;
    }
    return false;
}

bool parse(std::string_view text, Info& out) {
    using nlohmann::json;
    const json j = json::parse(text, nullptr, false);
    if (!j.is_object() || !j.contains("Version") || !j["Version"].is_string()) return false;
    Info in;
    in.version = j["Version"].get<std::string>();
    if (in.version.empty() || in.version.size() > 40 || !keyOf(in.version).ok) return false;
    auto str = [&](const char* key, std::string& dst, size_t max) {
        if (!j.contains(key)) return true;
        if (!j[key].is_string() || j[key].get<std::string>().size() > max) return false;
        dst = j[key].get<std::string>();
        return true;
    };
    if (!str("Date", in.date, 20) || !str("Title", in.title, 60)) return false;
    if (j.contains("Build")) {
        if (!j["Build"].is_number_integer()) return false;
        in.build = j["Build"].get<int>();
    }
    if (j.contains("Changes")) {
        if (!j["Changes"].is_array() || j["Changes"].size() > 12) return false;
        for (const json& c : j["Changes"]) {
            if (!c.is_string() || c.get<std::string>().size() > 90) return false;
            in.changes.push_back(c.get<std::string>());
        }
    }
    if (j.contains("Page") && j["Page"].is_string() && !j["Page"].get<std::string>().empty()) {
        in.page = j["Page"].get<std::string>();
        if (!allowedUrl(in.page)) return false;
    }
    if (j.contains("Downloads")) {
        if (!j["Downloads"].is_object()) return false;
        for (const auto& [k, v] : j["Downloads"].items()) {
            if (!v.is_string() || !allowedUrl(v.get<std::string>())) return false;
            if (k == "windows") in.windows = v.get<std::string>();
            else if (k == "android") in.android = v.get<std::string>();
            else if (k == "wiiu") in.wiiu = v.get<std::string>();
        }
    }
    if (in.page.empty() && in.windows.empty() && in.android.empty() && in.wiiu.empty()) return false;
    out = std::move(in);
    return true;
}

const char* platformName() {
#if defined(_WIN32)
    return "windows";
#elif defined(__ANDROID__)
    return "android";
#elif defined(__WIIU__)
    return "wiiu";
#elif defined(__WII__)
    return "wii";
#else
    return "other";
#endif
}

std::string linkFor(const Info& info, std::string_view platform) {
    if (platform == "windows" && !info.windows.empty()) return info.windows;
    if (platform == "android" && !info.android.empty()) return info.android;
    if (platform == "wiiu" && !info.wiiu.empty()) return info.wiiu;
    return info.page;
}

bool isNewer(const Info& info, std::string_view current) { return compareVersions(info.version, current) > 0; }

bool Checker::start(const std::string& baseUrl, const std::string& currentVersion, int timeoutMs) {
    if (busy()) return false;
    auto st = std::make_shared<State>();
    state_ = st;
    std::string url = baseUrl;
    while (!url.empty() && url.back() == '/') url.pop_back();
    std::thread([st, url, currentVersion, timeoutMs] {
        try {
            const net::HttpResponse r = net::httpRequest("GET", url + "/version.json", "", {}, timeoutMs);
            Info info;
            if (r.ok() && parse(r.body, info) && isNewer(info, currentVersion)) {
                st->info = std::move(info);
                st->found = true;
            }
        } catch (...) {
        }
        st->done = true;
    }).detach();
    return true;
}

bool Checker::poll(Info& out) {
    if (!state_ || !state_->done) return false;
    const bool found = state_->found;
    if (found) out = state_->info;
    state_.reset();
    return found;
}

}  // namespace mvr::update
