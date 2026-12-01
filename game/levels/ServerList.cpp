#include "game/levels/ServerList.h"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <nlohmann/json.hpp>
#include "engine/net/HttpWire.h"

namespace mvr {
namespace fs = std::filesystem;

std::string normalizeServerUrl(const std::string& text, std::string& error) {
    error.clear();
    std::string t;
    for (char c : text)
        if (static_cast<unsigned char>(c) > ' ') t += c;  // pasted addresses often carry spaces and line breaks
    if (t.empty()) { error = "Type the server's address, like https://levels.example.com"; return {}; }
    if (t.size() > 200) { error = "That address is too long."; return {}; }
    std::string lower = t;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (lower.compare(0, 7, "http://") != 0 && lower.compare(0, 8, "https://") != 0) {
        if (lower.find("://") != std::string::npos) { error = "Only http:// and https:// addresses work."; return {}; }
        t = "https://" + t;
        lower = "https://" + lower;
    }
    if (t.find('@') != std::string::npos) { error = "The address cannot contain a user name or password."; return {}; }
    const net::ParsedUrl u = net::parseUrl(t);
    if (!u.ok) { error = "That does not look like a web address."; return {}; }
    // scheme and host in lower case, then the port if it is not the default, then the path prefix without a trailing slash
    std::string out = u.https ? "https://" : "http://";
    std::string host = u.host;
    std::transform(host.begin(), host.end(), host.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    out += host;
    if (u.port != (u.https ? 443 : 80)) out += ":" + std::to_string(u.port);
    std::string path = u.path;
    const size_t q = path.find_first_of("?#");
    if (q != std::string::npos) path.resize(q);
    while (path.size() > 1 && path.back() == '/') path.pop_back();
    if (path != "/") out += path;
    return out;
}

std::string serverHost(const std::string& url) {
    const net::ParsedUrl u = net::parseUrl(url);
    if (!u.ok) return url;
    return u.host + (u.port != (u.https ? 443 : 80) ? ":" + std::to_string(u.port) : "");
}

bool serverIsSecure(const std::string& url) { return url.compare(0, 8, "https://") == 0; }

std::vector<KnownServer> parseKnownServers(const std::string& text) {
    std::vector<KnownServer> out;
    const nlohmann::json j = nlohmann::json::parse(text, nullptr, false);
    const nlohmann::json* list = nullptr;
    if (j.is_array()) list = &j;
    else if (j.is_object() && j.contains("Servers") && j["Servers"].is_array()) list = &j["Servers"];
    if (!list) return out;
    for (const nlohmann::json& e : *list) {
        if (!e.is_object() || !e.contains("Url") || !e["Url"].is_string()) continue;
        std::string err;
        const std::string url = normalizeServerUrl(e["Url"].get<std::string>(), err);
        if (url.empty()) continue;
        std::string name = e.contains("Name") && e["Name"].is_string() ? e["Name"].get<std::string>() : serverHost(url);
        if (name.size() > 40) name.resize(40);
        out.push_back({name.empty() ? serverHost(url) : name, url});
    }
    return out;
}

static std::string readFile(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

std::vector<KnownServer> loadKnownServers(const std::vector<std::string>& dataDirs, const std::string& userDir) {
    std::vector<KnownServer> all = {{"Anton Retro (official)", kOfficialServer}};
    auto add = [&](const std::vector<KnownServer>& more) {
        for (const KnownServer& s : more) {
            if (all.size() >= 20) return;
            if (std::none_of(all.begin(), all.end(), [&](const KnownServer& k) { return k.url == s.url; })) all.push_back(s);
        }
    };
    std::error_code ec;
    for (const std::string& d : dataDirs) {
        const fs::path p = fs::path(d) / "servers.json";
        if (fs::exists(p, ec)) add(parseKnownServers(readFile(p)));
    }
    if (!userDir.empty()) {
        const fs::path p = fs::path(userDir) / "servers.json";
        if (fs::exists(p, ec)) add(parseKnownServers(readFile(p)));
    }
    return all;
}

std::string parseNeoarcServer(const std::string& text) {
    const nlohmann::json j = nlohmann::json::parse(text, nullptr, false);
    if (!j.is_object() || !j.contains("NeoarcServer") || !j["NeoarcServer"].is_string()) return {};
    std::string err;
    return normalizeServerUrl(j["NeoarcServer"].get<std::string>(), err);
}

std::string loadNeoarcServer(const std::vector<std::string>& dataDirs, const std::string& userDir) {
    std::string url = kNeoarcServer;
    std::error_code ec;
    std::vector<fs::path> files;
    for (const std::string& d : dataDirs) files.push_back(fs::path(d) / "servers.json");
    if (!userDir.empty()) files.push_back(fs::path(userDir) / "servers.json");
    for (const fs::path& p : files)  // later files win: a player's own servers.json over the game's
        if (fs::exists(p, ec))
            if (std::string u = parseNeoarcServer(readFile(p)); !u.empty()) url = u;
    return url;
}

std::string tlsProblemMessage(const std::string& reason) {
    std::string r = reason;
    std::transform(r.begin(), r.end(), r.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    auto has = [&](const char* s) { return r.find(s) != std::string::npos; };
    if (!(has("certificate") || has("tls") || has("ssl") || has("secure") || has("trust anchor") || has("handshake"))) return {};
    if (has("expired") || has("date")) return "The server's security certificate has expired.";
    if (has("name") || has("host") || has("cn invalid")) return "The server's security certificate is for a different address. Check the address.";
    if (has("not trusted") || has("untrusted") || has("authority") || has("trust anchor") || has("invalid ca") || has("self-signed") || has("self signed"))
        return "The server's security certificate is not trusted (self-signed or from an unknown authority).";
    return "Could not set up a secure connection (certificate or TLS problem). Check the address, or ask the server's owner.";
}

}  // namespace mvr
