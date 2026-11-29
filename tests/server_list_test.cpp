// Server address rules and the server screen (game/levels/ServerList.*, game/states/ServerScreen.*).
// Run: build/mvr_server_list_tests          (the live part needs python and the server folder; skipped without)
// 1. normalizeServerUrl: scheme, case, ports, paths, spaces, junk, credentials.
// 2. servers.json parsing and the known-server list (official first, no duplicates, bad entries skipped, a player's own file).
// 3. TLS / certificate wording.
// 4. The screen: pick, type, paste-style typing, bad address stays open with a reason, Test, Back.
// 5. The online service can be pointed at another server at run time and finds a custom server's levels (real local server).
#define SDL_MAIN_HANDLED
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>
#include "engine/net/Http.h"
#include "game/levels/OnlineStageService.h"
#include "game/levels/ServerList.h"
#include "game/states/ServerScreen.h"

#ifdef _WIN32
#include <windows.h>
#endif

namespace fs = std::filesystem;
using namespace mvr;

static int failures = 0;
static void check(bool ok, const std::string& what) {
    if (!ok) {
        ++failures;
        std::printf("FAIL %s\n", what.c_str());
    }
}

static std::string norm(const std::string& t) {
    std::string err;
    return normalizeServerUrl(t, err);
}

static UiInput press(bool UiInput::*which) {
    UiInput in;
    in.*which = true;
    return in;
}

#ifdef _WIN32
struct ServerProc {
    PROCESS_INFORMATION pi{};
    bool start(const std::string& cmd) {
        STARTUPINFOA si{};
        si.cb = sizeof si;
        si.dwFlags = STARTF_USESHOWWINDOW;
        si.wShowWindow = SW_HIDE;
        std::string c = cmd;
        return CreateProcessA(nullptr, c.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi) != 0;
    }
    ~ServerProc() {
        if (pi.hProcess) {
            TerminateProcess(pi.hProcess, 0);
            WaitForSingleObject(pi.hProcess, 3000);
            CloseHandle(pi.hProcess);
            CloseHandle(pi.hThread);
        }
    }
};
#endif

static fs::path findServerDir() {
    for (fs::path p = fs::current_path(); !p.empty(); p = p.parent_path()) {
        if (fs::exists(p / "server" / "run_server.py")) return p / "server";
        if (p == p.parent_path()) break;
    }
    return {};
}

int main() {
    // 1. addresses
    check(norm("levels.example.com") == "https://levels.example.com", "bare host gets https");
    check(norm("  https://Levels.Example.COM/  ") == "https://levels.example.com", "case, spaces and the trailing slash");
    check(norm("http://192.168.1.5:8080/") == "http://192.168.1.5:8080", "LAN address with a port");
    check(norm("https://levels.example.com:443") == "https://levels.example.com", "the default port is dropped");
    check(norm("https://example.com:8443/mvr/") == "https://example.com:8443/mvr", "a path prefix is kept");
    check(norm("https://example.com/mvr?x=1#frag") == "https://example.com/mvr", "query and fragment are dropped");
    check(norm("https://exa mple.com\n") == "https://example.com", "pasted spaces and line breaks vanish");
    check(norm("http://localhost:8080") == "http://localhost:8080", "localhost");
    for (const char* bad : {"", "   ", "ftp://example.com", "javascript:alert(1)", "https://user:pw@example.com", "https://", "http://:80", "https://example.com:99999",
                            "file:///c:/x"})
        check(norm(bad).empty(), std::string("refused: '") + bad + "'");
    std::string err;
    check(normalizeServerUrl("ftp://x.test", err).empty() && err.find("http") != std::string::npos, "the refusal says why: " + err);
    check(normalizeServerUrl("https://" + std::string(300, 'a') + ".com", err).empty() && err.find("long") != std::string::npos, "too long: " + err);
    check(serverHost("https://levels.antonretro.com") == "levels.antonretro.com" && serverHost("http://10.0.0.2:8080/x") == "10.0.0.2:8080", "serverHost");
    check(serverIsSecure("https://x.test") && !serverIsSecure("http://x.test"), "serverIsSecure");

    // 2. lists
    {
        const auto l = parseKnownServers(R"({"Servers":[{"Name":"Community","Url":"levels.example.com"},{"Name":"Bad","Url":"ftp://x"},{"Url":"https://b.test/"},{"Name":"No url"},5]})");
        check(l.size() == 2 && l[0].name == "Community" && l[0].url == "https://levels.example.com" && l[1].url == "https://b.test" && l[1].name == "b.test", "servers.json entries");
        check(parseKnownServers(R"([{"Name":"Bare array","Url":"https://c.test"}])").size() == 1, "a bare array works");
        check(parseKnownServers("junk").empty() && parseKnownServers("{}").empty(), "junk gives nothing");
        const fs::path tmp = fs::temp_directory_path() / "mvr_server_list_test";
        std::error_code ec;
        fs::remove_all(tmp, ec);
        fs::create_directories(tmp / "ours");
        fs::create_directories(tmp / "user");
        std::ofstream(tmp / "ours" / "servers.json") << R"({"Servers":[{"Name":"Official again","Url":"https://levels.antonretro.com"},{"Name":"Community","Url":"https://levels.example.com"}]})";
        std::ofstream(tmp / "user" / "servers.json") << R"({"Servers":[{"Name":"Mine","Url":"http://192.168.1.5:8080"},{"Name":"Community dup","Url":"https://LEVELS.example.com/"}]})";
        const auto all = loadKnownServers({(tmp / "ours").string(), (tmp / "missing").string()}, (tmp / "user").string());
        check(all.size() == 3 && all[0].url == kOfficialServer && all[0].name == "Anton Retro (official)", "the official server is first and not repeated");
        check(all[1].name == "Community" && all[2].url == "http://192.168.1.5:8080", "pack list, then the player's own, duplicates dropped");
        check(loadKnownServers({}, "").size() == 1, "just the official one without files");
    }

    // 3. TLS wording
    check(tlsProblemMessage("certificate has expired (date invalid)").find("expired") != std::string::npos, "expired");
    check(tlsProblemMessage("certificate name does not match the address (CN invalid)").find("different address") != std::string::npos, "wrong name");
    check(tlsProblemMessage("certificate not trusted (invalid CA)").find("not trusted") != std::string::npos, "not trusted");
    check(tlsProblemMessage("TLS handshake failed (-2621470)").find("secure connection") != std::string::npos, "generic handshake");
    check(tlsProblemMessage("SSLHandshakeException: Trust anchor for certification path not found.").find("not trusted") != std::string::npos, "Android trust anchor");
    check(tlsProblemMessage("no answer (timeout)").empty() && tlsProblemMessage("cannot connect").empty() && tlsProblemMessage("").empty(), "plain network failures are not TLS problems");

    // 4. the screen
    {
        ServerScreen s;
        s.open({{"Official", "https://a.test"}, {"Community", "https://b.test"}}, "https://a.test");
        check(s.menu().items.size() == 5 && s.menu().items[0].label == "* Official" && s.menu().items[1].label == "  Community", "rows: servers, custom, test, back; * marks the one in use");
        check(s.update(press(&UiInput::down)) == ServerScreen::Action::None && s.update(press(&UiInput::confirm)) == ServerScreen::Action::Use && s.chosen() == "https://b.test", "picking a known server");
        s.setCurrent("https://b.test");
        check(s.menu().items[1].label == "* Community", "the star moves");
        s.update(press(&UiInput::down));  // Custom address...
        check(s.update(press(&UiInput::confirm)) == ServerScreen::Action::None && s.editing(), "Custom address opens the box");
        s.typeText("my server");
        check(s.draft() == "myserver", "spaces are dropped while typing");
        s.backspace();
        s.typeText("\xE2\x82\xAC.example.com");
        check(s.draft() == "myserve.example.com", "only printable ASCII is typed");
        check(s.submitEdit() == ServerScreen::Action::Use && s.chosen() == "https://myserve.example.com" && !s.editing(), "a typed address is used, normalised");
        s.setCurrent(s.chosen());
        check(s.menu().items.size() == 6 && s.menu().items[2].label == "* myserve.example.com", "a typed address that is not in the list gets its own row");
        s.update(press(&UiInput::down));
        check(s.menu().focus() == 3, "focus on Custom address");
        s.update(press(&UiInput::confirm));
        s.typeText("ftp://bad");
        check(s.submitEdit() == ServerScreen::Action::None && s.editing(), "a bad address keeps the box open");
        s.cancelEdit();
        check(!s.editing(), "Esc closes the box");
        s.update(press(&UiInput::down));
        check(s.update(press(&UiInput::confirm)) == ServerScreen::Action::Test, "Test connection");
        s.update(press(&UiInput::down));
        check(s.update(press(&UiInput::confirm)) == ServerScreen::Action::Back, "Back");
        s.open({{"Official", "https://a.test"}}, "https://a.test");
        check(s.update(press(&UiInput::cancel)) == ServerScreen::Action::Back, "cancel goes back");
    }

#ifdef _WIN32
    // 5. a custom server at run time
    const fs::path serverDir = findServerDir();
    if (serverDir.empty()) { std::printf("server list tests: no server folder found, live part skipped\n"); return failures ? 1 : 0; }
    const fs::path tmp = fs::temp_directory_path() / "mvr_server_list_live";
    std::error_code ec;
    fs::remove_all(tmp, ec);
    const int port = 18500 + static_cast<int>(GetCurrentProcessId() % 200);
    ServerProc server;
    if (!server.start("python -I \"" + (serverDir / "run_server.py").string() + "\" --data \"" + (tmp / "data").string() + "\" --port " + std::to_string(port))) {
        std::printf("server list tests: could not start python, live part skipped\n");
        return failures ? 1 : 0;
    }
    const std::string base = "http://127.0.0.1:" + std::to_string(port);
    bool up = false;
    for (int i = 0; i < 50 && !up; ++i) {
        up = net::httpRequest("GET", base + "/api/health", "", {}, 500).ok();
        if (!up) std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }
    if (!up) { std::printf("server list tests: the self-hosted server did not start, live part skipped\n"); return failures ? 1 : 0; }
    OnlineStageService svc("http://127.0.0.1:1", "kkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkk", 1500);  // starts on a dead address ...
    std::vector<StageMeta> list;
    std::string error;
    check(!svc.fetchList(list, error) && error == OnlineStageService::offlineMessage(), "the dead server is offline");
    svc.setBase(base + "/");                                                              // ... and is pointed at a real one
    check(svc.base() == base && svc.fetchList(list, error) && list.empty(), "after setBase the custom server answers (empty list): " + error);
    svc.setBase("https://127.0.0.1:" + std::to_string(port));                               // https on a plain-http port: a TLS failure, not "offline"
    check(!svc.fetchList(list, error) && error != OnlineStageService::offlineMessage(), "an https address on an http server is reported as a secure-connection problem: " + error);
#else
    std::printf("server list tests: live part is Windows-only, skipped\n");
#endif
    std::printf(failures ? "server list tests: %d FAILED\n" : "server list tests passed\n", failures);
    return failures ? 1 : 0;
}
