// Update check (game/update/UpdateCheck.*) and the Update screen.
// Run (project root): build/mvr_update_tests         (needs python and the server folder for the live part; skipped without)
// 1. Version order, like the server's (server/mvr_server/version.py): betas before the release, numbers by value.
// 2. Link rules: https, no user info, allow-listed hosts only (look-alike hosts refused).
// 3. Parsing a /version.json reply: good, per-platform links, and every kind of bad file.
// 4. The Checker against a real local server: newer -> reported once; same or older version -> nothing; no notice file (404) ->
//    nothing; junk -> nothing; nobody listening -> nothing, quickly, never a hang.
// 5. The screen: buttons, what each returns, the Wii U form (no browser).
#define SDL_MAIN_HANDLED  // plain main(): no SDL entry point needed
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>
#include "game/states/UpdateScreen.h"
#include "game/update/UpdateCheck.h"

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

static const char* kGood = R"({"Version":"1.0 Beta 4","Build":412,"Date":"2026-11-30","Title":"Classic Adventure",
  "Changes":["NEW GAME is Classic Adventure","3 save slots"],"Page":"https://github.com/anton/mvr/releases/latest",
  "Downloads":{"windows":"https://github.com/anton/mvr/releases/download/b4/MultiverseRevival.exe","android":"https://github.com/anton/mvr/a.apk"}})";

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

static bool runChecker(const std::string& base, const std::string& current, update::Info& info, int timeoutMs = 2000) {
    update::Checker c;
    if (!c.start(base, current, timeoutMs)) return false;
    for (int i = 0; i < 100 && c.busy(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(50));
    return c.poll(info);
}

static UiInput press(bool UiInput::*which) {
    UiInput in;
    in.*which = true;
    return in;
}

int main() {
    using update::compareVersions;
    // 1. order
    for (const char* invalid : {"1.0 Beta 9.", "1.0 Beta .1", "1.0 Beta 9.1.2", "1.0 Beta 9.1234567"})
        check(compareVersions(invalid, "1.0 Beta 8") == 0, invalid);
    {
        const char* order[] = {"1.0 Beta", "1.0 Beta 2", "1.0 Beta 3", "1.0 Beta 9", "1.0 Beta 9.1", "1.0 Beta 9.2", "1.0 Beta 9.10", "1.0 Beta 10", "1.0", "1.0.1", "1.1 Beta", "1.1", "2.0"};
        const int n = static_cast<int>(sizeof order / sizeof *order);
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j) check(compareVersions(order[i], order[j]) == (i > j) - (i < j), std::string(order[i]) + " vs " + order[j]);
        check(compareVersions("v1.0 beta 3", "1.0 Beta 3") == 0 && compareVersions("1.0 B3", "1.0 Beta 3") == 0, "case and spelling");
        check(compareVersions("soon", "1.0") == 0 && compareVersions("1.0", "") == 0 && compareVersions("1.0 Gamma 1", "1.0") == 0, "not a version: never newer");
        check(compareVersions("1.0 Beta 3", "1.0 Beta 3") == 0, "equal");
    }
    // 2. links
    for (const char* ok : {"https://github.com/a/b", "https://objects.githubusercontent.com/x", "https://drive.google.com/file/d/1/view",
                           "https://www.mediafire.com/file/x", "https://levels.antonretro.com/", "https://GitHub.com/a"})
        check(update::allowedUrl(ok), std::string("allowed: ") + ok);
    for (const char* bad : {"http://github.com/a", "https://evilgithub.com/a", "https://github.com.evil.com/a", "https://github.com@evil.com/", "https://u:p@github.com/",
                            "ftp://github.com/a", "", "https:///x", "javascript:alert(1)", "https://evil.example.com/github.com", "https://github.com:99999/",
                            "https://git hub.com/", "file:///c:/x"})
        check(!update::allowedUrl(bad), std::string("refused: ") + bad);
    check(!update::allowedUrl("https://github.com/" + std::string(500, 'a')), "overlong link refused");
    // 3. parsing
    {
        update::Info i;
        check(update::parse(kGood, i) && i.version == "1.0 Beta 4" && i.build == 412 && i.date == "2026-11-30" && i.title == "Classic Adventure" &&
                  i.changes.size() == 2 && i.page.find("releases/latest") != std::string::npos && !i.windows.empty() && !i.android.empty() && i.wiiu.empty(),
              "good file");
        check(update::isNewer(i, "1.0 Beta 3") && !update::isNewer(i, "1.0 Beta 4") && !update::isNewer(i, "1.0"), "newer than Beta 3 only");
        check(update::linkFor(i, "windows") == i.windows && update::linkFor(i, "android") == i.android && update::linkFor(i, "wiiu") == i.page &&
                  update::linkFor(i, "other") == i.page, "per-platform link, else the page");
        update::Info only;
        check(update::parse(R"({"Version":"1.1","Page":"https://github.com/x/y"})", only) && only.changes.empty() && update::linkFor(only, "windows") == only.page, "page only");
        const char* bad[] = {"", "not json", "[]", "{}", R"({"Version":5})", R"({"Version":"soon","Page":"https://github.com/x"})", R"({"Version":"1.1"})",
                             R"({"Version":"1.1","Page":"http://github.com/x"})", R"({"Version":"1.1","Page":"https://evil.example.com/x"})",
                             R"({"Version":"1.1","Page":"https://github.com/x","Downloads":{"windows":"https://evil.example.com/a.exe"}})",
                             R"({"Version":"1.1","Page":"https://github.com/x","Downloads":[]})", R"({"Version":"1.1","Page":"https://github.com/x","Changes":"one"})",
                             R"({"Version":"1.1","Page":"https://github.com/x","Changes":[1]})", R"({"Version":"1.1","Page":"https://github.com/x","Build":"4"})",
                             R"({"Version":"1.1","Page":"https://github.com/x","Title":5})", R"j({"Version":"1.1","Page":"javascript:alert(1)"})j"};
        for (const char* b : bad) {
            update::Info x;
            check(!update::parse(b, x), std::string("bad file refused: ") + b);
        }
        std::string many = R"({"Version":"1.1","Page":"https://github.com/x","Changes":[)";
        for (int k = 0; k < 13; ++k) many += std::string(k ? "," : "") + "\"x\"";
        many += "]}";
        update::Info x;
        check(!update::parse(many, x), "13 change lines refused");
        check(!update::parse(R"j({"Version":"1.1","Page":"https://github.com/x","Changes":[")j" + std::string(91, 'x') + R"j("]})j", x), "a 91-character line refused");
        check(std::string(update::platformName()) == "windows" || std::string(update::platformName()) == "other" || std::string(update::platformName()) == "android" ||
                  std::string(update::platformName()) == "wiiu", "platform name");
    }
    // 5. the screen
    {
        update::Info i;
        update::parse(kGood, i);
        UpdateScreen s;
        s.open(i, i.windows, true);
        check(s.menu().items.size() == 3 && s.menu().items[0].label == "Open download page" && s.menu().items[1].label == "Later", "three buttons");
        check(s.update(press(&UiInput::confirm)) == UpdateScreen::Action::OpenLink, "confirm opens the page");
        check(s.update(press(&UiInput::down)) == UpdateScreen::Action::None && s.update(press(&UiInput::confirm)) == UpdateScreen::Action::Back, "Later goes back");
        s.update(press(&UiInput::down));
        check(s.update(press(&UiInput::confirm)) == UpdateScreen::Action::TurnOff, "Turn off update checks");
        s.open(i, i.windows, true);
        check(s.update(press(&UiInput::cancel)) == UpdateScreen::Action::Back, "cancel goes back");
        s.open(i, i.page, false);  // the Wii U: no browser
        check(s.menu().items.size() == 2 && s.menu().items[0].label == "Later", "no browser: Later and Turn off only (leaving is the shared Back)");
        check(s.update(press(&UiInput::confirm)) == UpdateScreen::Action::Back, "Later closes it");
        s.open(i, "", true);  // no link at all behaves like no browser
        check(s.menu().items.size() == 2, "no link: no open button");
    }

#ifdef _WIN32
    // 4. live
    {
        const auto t0 = std::chrono::steady_clock::now();
        update::Info x;
        check(!runChecker("http://127.0.0.1:1", "1.0 Beta 3", x, 1500), "nobody listening: nothing, quietly");
        check(std::chrono::steady_clock::now() - t0 < std::chrono::seconds(8), "nobody listening: quick");
    }
    const fs::path serverDir = findServerDir();
    if (serverDir.empty()) { std::printf("update tests: no server folder found, live part skipped\n"); return failures ? 1 : 0; }
    const fs::path tmp = fs::temp_directory_path() / "mvr_update_test";
    std::error_code ec;
    fs::remove_all(tmp, ec);
    fs::create_directories(tmp);
    const int port = 18600 + static_cast<int>(GetCurrentProcessId() % 200);
    ServerProc server;
    if (!server.start("python -I \"" + (serverDir / "run.py").string() + "\" --port " + std::to_string(port) + " --db \"" + (tmp / "t.db").string() + "\"")) {
        std::printf("update tests: could not start python, live part skipped\n");
        return failures ? 1 : 0;
    }
    const std::string base = "http://127.0.0.1:" + std::to_string(port);
    update::Info up;
    for (int i = 0; i < 60; ++i) {  // wait for the server (no notice yet: the checker finds nothing, which is also the first check)
        if (!runChecker(base, "1.0 Beta 3", up, 500) && i > 3) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }
    const fs::path vfile = tmp / "version.json";
    check(!runChecker(base, "1.0 Beta 3", up), "no notice file: nothing");
    auto write = [&](const std::string& text) {
        {
            std::ofstream f(vfile, std::ios::binary | std::ios::trunc);
            f << text;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(150));  // the server re-reads the file when its time changes
    };
    write(kGood);
    update::Info found;
    check(runChecker(base, "1.0 Beta 3", found) && found.version == "1.0 Beta 4" && found.changes.size() == 2 && !found.windows.empty(), "a newer version is reported with its notes");
    check(!runChecker(base, "1.0 Beta 4", found), "the same version: nothing");
    check(!runChecker(base, "1.0 Beta 5", found), "an older notice: nothing");
    check(!runChecker(base, "1.0", found), "the final release is newer than Beta 4: nothing");
    write("{not json");
    check(!runChecker(base, "1.0 Beta 3", found), "junk: nothing");
    write(R"({"Version":"1.0 Beta 9","Page":"https://evil.example.com/x"})");
    check(!runChecker(base, "1.0 Beta 3", found), "a notice with a link that is not allowed: nothing");
    write(R"({"Version":"1.0 Beta 10","Page":"https://github.com/anton/mvr/releases/latest"})");
    check(runChecker(base, "1.0 Beta 3", found) && found.version == "1.0 Beta 10", "Beta 10 is newer than Beta 3");
    update::Checker twice;
    check(twice.start(base, "1.0 Beta 3", 2000) && !twice.start(base, "1.0 Beta 3", 2000), "one check at a time");
    for (int i = 0; i < 100 && twice.busy(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(50));
    update::Info once;
    check(twice.poll(once) && !twice.poll(once), "a result is handed over once");
#endif
    std::printf(failures ? "update tests: %d FAILED\n" : "update tests passed\n", failures);
    return failures ? 1 : 0;
}
