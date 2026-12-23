#include "game/ui/Changelog.h"
#include <SDL.h>
#include <cctype>
#include <filesystem>
#include <nlohmann/json.hpp>
#include "engine/platform/Vfs.h"

namespace fs = std::filesystem;

namespace mvr::changelog {

std::vector<Entry> parse(std::string_view text) {
    std::vector<Entry> out;
    const nlohmann::json j = nlohmann::json::parse(text, nullptr, false);
    if (!j.is_object() || !j.contains("Versions") || !j["Versions"].is_array()) return out;
    for (const auto& v : j["Versions"]) {
        if (!v.is_object() || !v.contains("Version") || !v["Version"].is_string()) continue;
        Entry e;
        e.version = v["Version"].get<std::string>();
        if (v.contains("Date") && v["Date"].is_string()) e.date = v["Date"].get<std::string>();
        if (v.contains("Title") && v["Title"].is_string()) e.title = v["Title"].get<std::string>();
        if (v.contains("Changes") && v["Changes"].is_array())
            for (const auto& c : v["Changes"])
                if (c.is_string()) e.changes.push_back(c.get<std::string>());
        out.push_back(std::move(e));
    }
    return out;
}

std::vector<std::string> searchDirs() {
    std::vector<std::string> dirs;
    if (const std::string base = vfs::baseDir(); !base.empty()) {
        dirs.push_back((fs::path(base) / "Ours").string());
        dirs.push_back((fs::path(base) / ".." / "data" / "ours").string());
    }
    dirs.push_back((fs::path("data") / "ours").string());
    return dirs;
}

std::vector<Entry> load(const std::vector<std::string>& dirs) {
    for (const std::string& d : dirs) {
        std::string text;
        if (vfs::readText(fs::path(d) / "changelog.json", text)) {
            auto e = parse(text);
            if (!e.empty()) return e;
        }
    }
    return {};
}

namespace {
// "1.0 Beta 4" -> {1, 0, 0, beta 4}; a final release counts as beta 1000000.
struct Key {
    int major = 0, minor = 0, patch = 0, beta = 1000000, revision = 0;
};
Key keyOf(std::string_view s) {
    Key k;
    int part[3] = {0, 0, 0};
    size_t i = 0;
    for (int n = 0; n < 3 && i < s.size(); ++n) {
        int v = 0;
        bool any = false;
        while (i < s.size() && std::isdigit(static_cast<unsigned char>(s[i]))) { v = v * 10 + (s[i] - '0'); ++i; any = true; }
        if (!any) break;
        part[n] = v;
        if (i < s.size() && s[i] == '.') ++i;
        else break;
    }
    k.major = part[0];
    k.minor = part[1];
    k.patch = part[2];
    std::string low;
    for (char c : s) low += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (const size_t b = low.find("beta"); b != std::string::npos) {
        size_t p = b + 4;
        while (p < low.size() && low[p] == ' ') ++p;
        int v = 0;
        bool any = false;
        while (p < low.size() && std::isdigit(static_cast<unsigned char>(low[p]))) { v = v * 10 + (low[p] - '0'); ++p; any = true; }
        k.beta = any ? v : 1;  // "1.0 Beta" is Beta 1
        if (any && p < low.size() && low[p] == '.')  // "1.0 Beta 9.2": the 2
            for (++p; p < low.size() && std::isdigit(static_cast<unsigned char>(low[p])); ++p) k.revision = k.revision * 10 + (low[p] - '0');
    }
    return k;
}
}  // namespace

int compareVersions(std::string_view a, std::string_view b) {
    const Key x = keyOf(a), y = keyOf(b);
    const int xa[5] = {x.major, x.minor, x.patch, x.beta, x.revision}, ya[5] = {y.major, y.minor, y.patch, y.beta, y.revision};
    for (int i = 0; i < 5; ++i)
        if (xa[i] != ya[i]) return xa[i] < ya[i] ? -1 : 1;
    return 0;
}

Show decide(const std::string& lastSeen, bool hadConfig, const std::string& current) {
    if (lastSeen.empty()) return hadConfig ? Show::WhatsNew : Show::Welcome;
    return compareVersions(lastSeen, current) < 0 ? Show::WhatsNew : Show::None;
}

std::vector<Entry> since(const std::vector<Entry>& all, const std::string& lastSeen, const std::string& current) {
    std::vector<Entry> out;
    for (const Entry& e : all)
        if ((lastSeen.empty() || compareVersions(e.version, lastSeen) > 0) && compareVersions(e.version, current) <= 0) out.push_back(e);
    return out;
}

std::vector<std::string> toLines(const std::vector<Entry>& entries, size_t width) {
    std::vector<std::string> lines;
    for (size_t i = 0; i < entries.size(); ++i) {
        const Entry& e = entries[i];
        if (i > 0) lines.emplace_back();
        std::string head = e.version;
        if (!e.title.empty()) head += " - " + e.title;
        if (!e.date.empty()) head += " (" + e.date + ")";
        lines.push_back(head);
        for (const std::string& c : e.changes) {  // word wrap: "- " on the first line, "  " after
            std::string line = "-";
            size_t at = 0;
            while (at < c.size()) {
                const size_t sp = c.find(' ', at);
                const std::string word = c.substr(at, sp == std::string::npos ? std::string::npos : sp - at);
                at = sp == std::string::npos ? c.size() : sp + 1;
                if (word.empty()) continue;
                if (line.size() > 2 && line.size() + 1 + word.size() > width) {
                    lines.push_back(line);
                    line = " ";
                }
                line += " " + word;
            }
            lines.push_back(line);
        }
    }
    return lines;
}

}  // namespace mvr::changelog
