#pragma once
#include <string>
#include <vector>

namespace mvr {

// Which level server the ONLINE tab, uploads and the update check talk to (docs/online_platforms.md, server/SELF_HOSTING.md).
// The official server is the default; players can pick a community server from a short list or type any address.
struct KnownServer {
    std::string name, url;
};

constexpr const char* kOfficialServer = "https://levels.antonretro.com";

// A typed address as the game stores it: "levels.example.com" -> "https://levels.example.com", "http://192.168.1.5:8080/" ->
// "http://192.168.1.5:8080". Only http and https; no user name or password; no spaces; any path prefix is kept (a server behind a
// reverse proxy at /mvr), query and fragment are dropped. Returns "" and fills `error` (a sentence for the player) when it cannot be one.
std::string normalizeServerUrl(const std::string& text, std::string& error);

// "levels.antonretro.com" (or host:port) of a stored address, for showing.
std::string serverHost(const std::string& url);

// True for https. Plain http is allowed (a server on the home network) but the screens say it is not encrypted.
bool serverIsSecure(const std::string& url);

// The known servers, official first: built-in, then every "servers.json" found in `dataDirs` (the game's Ours folder), then
// `userDir`/servers.json (a player's own additions). Format: {"Servers": [{"Name": "My Community", "Url": "https://levels.example.com"}]}
// (a bare array works too). Bad entries are skipped; duplicates by address are dropped; at most 20 servers.
std::vector<KnownServer> loadKnownServers(const std::vector<std::string>& dataDirs, const std::string& userDir);
std::vector<KnownServer> parseKnownServers(const std::string& jsonText);

// neoarc's level server (Demo 2.1's stage list, docs/neoarc_server.md): the address Demo 2.1 has built in (confirmed,
// static init 0x00437200), overridable without an update by "NeoarcServer": "<url>" in any servers.json above (later wins).
constexpr const char* kNeoarcServer = "http://146.56.38.22:20000";
std::string loadNeoarcServer(const std::vector<std::string>& dataDirs, const std::string& userDir);
std::string parseNeoarcServer(const std::string& jsonText);  // "" when the file has no usable "NeoarcServer"

// A sentence for the player for a failed request whose low-level `reason` mentions TLS / certificates ("" when it is not one).
std::string tlsProblemMessage(const std::string& reason);

}  // namespace mvr
