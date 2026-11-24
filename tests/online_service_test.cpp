// Online level service checks against a REAL local server (server/run.py, Python stdlib, started here on a free-ish port).
// Run (project root): build/mvr_online_tests            (the server folder is found by walking up from the current folder)
// 1. Nothing listening: fetchList fails fast with the friendly "server offline" text (never a hang).
// 2. Server up: empty list, upload a level code, list shows it, download writes a loadable file, like counts once per
//    install, report is accepted, a bad code and an unknown stage give readable errors, hide removes it from the list.
// 3. A second install key can like the same level again.
// Skipped (exit 0, says so) where there is no Python or no server folder, so a bare checkout still passes.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>
#include "engine/assets/Codec.h"
#include "engine/assets/Level.h"
#include "engine/assets/LevelWriter.h"
#include "engine/net/Http.h"
#include "game/levels/LevelCode.h"
#include "game/levels/OnlineStageService.h"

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

static fs::path findServerDir() {
    for (fs::path p = fs::current_path(); !p.empty(); p = p.parent_path()) {
        if (fs::exists(p / "server" / "run.py")) return p / "server";
        if (p == p.parent_path()) break;
    }
    return {};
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

static std::string makeCode(const std::string& title) {
    Level lv;
    lv.title = title;
    lv.creator = "Online Test";
    lv.gameTheme = "SMB3";
    lv.theme = "Overworld";
    lv.widthTiles = 16;
    lv.heightTiles = 16;
    lv.tiles.assign(256, 0);
    for (int x = 0; x < 16; ++x) lv.tiles[15 * 16 + x] = 1;
    lv.raw = {{"Title", title}, {"Creator", "Online Test"}, {"GameTheme", "SMB3"}, {"Theme", "Overworld"}};
    return encodeLevelCode(encodeBJson(levelToJson(lv)), 2);
}

int main() {
    // 1. Offline behaviour needs no server.
    {
        OnlineStageService dead("http://127.0.0.1:1", "test-key-0000000000000000", 1500);
        std::vector<StageMeta> list;
        std::string error;
        const auto t0 = std::chrono::steady_clock::now();
        check(!dead.fetchList(list, error), "offline fetch fails");
        check(error == OnlineStageService::offlineMessage(), "offline text: " + error);
        check(std::chrono::steady_clock::now() - t0 < std::chrono::seconds(8), "offline fetch does not hang");
        std::string msg;
        check(!dead.upload("MVR2-AAAA", msg) && msg == OnlineStageService::offlineMessage(), "offline upload text");
    }
    // parseList on its own
    {
        std::vector<StageMeta> l;
        check(OnlineStageService::parseList(R"({"levels":[{"id":7,"title":"A","creator":"B","game_theme":"SMB3","theme":"Castle","likes":2,"downloads":3,"created":1700000000.5},{"nope":1}]})", l) &&
                  l.size() == 1 && l[0].id == "7" && l[0].likes == 2 && l[0].downloads == 3 && l[0].style == "SMB3" && l[0].updatedId == 7,
              "parseList");
        check(!OnlineStageService::parseList("<html>", l), "parseList rejects junk");
    }

#ifdef _WIN32
    const fs::path serverDir = findServerDir();
    if (serverDir.empty()) { std::printf("online tests: no server folder found, live part skipped\n"); return failures ? 1 : 0; }
    const fs::path tmp = fs::temp_directory_path() / "mvr_online_test";
    std::error_code ec;
    fs::remove_all(tmp, ec);
    fs::create_directories(tmp);
    const int port = 18700 + static_cast<int>(GetCurrentProcessId() % 200);
    const std::string cmd = "python -I \"" + (serverDir / "run.py").string() + "\" --port " + std::to_string(port) + " --db \"" + (tmp / "t.db").string() + "\"";
    ServerProc server;
    if (!server.start(cmd)) { std::printf("online tests: could not start python, live part skipped\n"); return failures ? 1 : 0; }
    const std::string base = "http://127.0.0.1:" + std::to_string(port);
    bool up = false;
    for (int i = 0; i < 50 && !up; ++i) {
        up = net::httpRequest("GET", base + "/api/health", "", {}, 500).ok();
        if (!up) std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }
    if (!up) { std::printf("online tests: server did not start (python missing?), live part skipped\n"); return failures ? 1 : 0; }

    OnlineStageService svc(base, "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", 3000);
    OnlineStageService other(base, "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb", 3000);
    std::vector<StageMeta> list;
    std::string error, msg;
    check(svc.fetchList(list, error) && list.empty(), "empty list: " + error);

    check(!svc.upload("MVR2-notacode", msg) && !msg.empty() && msg.find("offline") == std::string::npos, "bad code message: " + msg);
    const std::string code = makeCode("Online Test Level");
    check(!code.empty(), "made a level code");
    check(svc.upload(code, msg) && msg.find("Uploaded") != std::string::npos, "upload: " + msg);
    check(svc.upload(code, msg) && msg.find("already") != std::string::npos, "same code again: " + msg);

    check(svc.fetchList(list, error) && list.size() == 1, "list has the level: " + error);
    if (list.size() == 1) {
        const StageMeta s = list[0];
        check(s.title == "Online Test Level" && s.creator == "Online Test" && s.style == "SMB3" && s.theme == "Overworld", "meta fields");
        const std::string dl = (tmp / "dl").string();
        std::string path;
        check(svc.download(s, dl, path, error) && fs::exists(path), "download: " + error);
        check(path == downloadedPath(dl, s), "download path");
        try {
            const Level lv = loadLevel(path);
            check(lv.title == "Online Test Level" && lv.widthTiles == 16, "downloaded file loads");
        } catch (const std::exception& ex) {
            check(false, std::string("downloaded file loads: ") + ex.what());
        }
        int likes = 0;
        check(svc.like(s, likes, error) && likes == 1, "like 1");
        check(svc.like(s, likes, error) && likes == 1, "same install liking again does not count");
        check(other.like(s, likes, error) && likes == 2, "another install likes");
        check(svc.report(s, "test report", error), "report: " + error);
        double rating = 0;
        check(!svc.rate(s, 5, rating, error) && !error.empty(), "rate says it is not available");

        StageMeta ghost = s;
        ghost.id = "99999";
        check(!svc.download(ghost, dl, path, error) && !error.empty(), "unknown stage download error");
        check(!svc.like(ghost, likes, error) && !error.empty(), "unknown stage like error");
        check(!svc.report(ghost, "x", error) && !error.empty(), "unknown stage report error");

        // Moderator hides it (admin CLI, same database) -> it leaves the list.
        const std::string adm = "python -I \"" + (serverDir / "admin.py").string() + "\" --db \"" + (tmp / "t.db").string() + "\" hide " + s.id + " > NUL";
        check(std::system(adm.c_str()) == 0, "admin hide runs");
        check(svc.fetchList(list, error) && list.empty(), "hidden level leaves the list");
    }
#else
    std::printf("online tests: live part is Windows-only (WinHTTP client), skipped\n");
#endif
    std::printf(failures ? "online tests: %d FAILED\n" : "online tests passed\n", failures);
    return failures ? 1 : 0;
}
