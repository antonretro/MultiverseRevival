// HTTP layer checks (engine/net): the platform-independent client code that the Wii U backend (and any socket backend) shares, and
// the plain-socket backend against a real local server. WinHTTP, the Android bridge and the Wii U TLS stack are not run here.
// Run (project root): build/mvr_http_tests          (the server folder is found by walking up from the current folder)
// 1. parseUrl / buildRequest: ports, paths, header-injection guard.
// 2. ResponseParser fed byte by byte: Content-Length, chunked, close-delimited, 204, oversize, garbage, cut-short replies.
// 3. requestOverTransport with a scripted fake transport: ok, connect failure, send failure, timeout, bad reply.
// 4. The socket backend and WinHTTP give the same answers from the real server (health, a 400, a POST), and nothing listening
//    gives a quick status 0 error; https on the socket backend is refused.
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>
#include "engine/net/Http.h"
#include "engine/net/HttpWire.h"

#ifdef _WIN32
#include <windows.h>
#endif

namespace fs = std::filesystem;
using namespace mvr::net;

static int failures = 0;
static void check(bool ok, const std::string& what) {
    if (!ok) {
        ++failures;
        std::printf("FAIL %s\n", what.c_str());
    }
}

// ---- scripted transport ----
struct FakeTransport : Transport {
    std::string reply;       // what recv() hands out, in pieces of `piece` bytes
    size_t piece = 7, at = 0;
    bool connectOk = true, sendOk = true, timeoutAtEnd = false;
    std::string sent, host;
    int port = 0;
    bool tlsAsked = false;
    bool connect(const std::string& h, int p, bool tls, int, std::string& error) override {
        host = h; port = p; tlsAsked = tls;
        if (!connectOk) error = "refused";
        return connectOk;
    }
    bool send(const char* d, size_t n) override { sent.append(d, n); return sendOk; }
    int recv(char* buf, size_t cap) override {
        if (at >= reply.size()) return timeoutAtEnd ? -1 : 0;
        const size_t n = std::min({piece, cap, reply.size() - at});
        std::memcpy(buf, reply.data() + at, n);
        at += n;
        return static_cast<int>(n);
    }
};

static HttpResponse run(const std::string& reply, size_t piece = 7, bool timeoutAtEnd = false, const std::string& method = "GET") {
    FakeTransport t;
    t.reply = reply;
    t.piece = piece;
    t.timeoutAtEnd = timeoutAtEnd;
    return requestOverTransport(t, method, "http://example.test/api/x?y=1", method == "GET" ? "" : "{\"a\":1}", {{"X-Test", "1"}}, 1000);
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
        if (fs::exists(p / "server" / "run.py")) return p / "server";
        if (p == p.parent_path()) break;
    }
    return {};
}

int main(int argc, char** argv) {
    // --fetch METHOD URL [BODY]: one real request through this platform's backend, for tests/https_check.py
    if (argc >= 4 && std::string(argv[1]) == "--fetch") {
        const HttpResponse r = httpRequest(argv[2], argv[3], argc > 4 ? argv[4] : "", {{"X-Test", "1"}}, 4000);
        std::printf("%d|%zu|%s|%s\n", r.status, r.body.size(), r.error.c_str(), r.body.substr(0, 200).c_str());
        return 0;
    }
    // 1. URLs and request text
    {
        ParsedUrl u = parseUrl("https://levels.antonretro.com/api/levels?limit=5#x");
        check(u.ok && u.https && u.port == 443 && u.host == "levels.antonretro.com" && u.path == "/api/levels?limit=5", "https url");
        u = parseUrl("http://127.0.0.1:8080");
        check(u.ok && !u.https && u.port == 8080 && u.host == "127.0.0.1" && u.path == "/", "http url with port, no path");
        u = parseUrl("http://h.test?q=1");
        check(u.ok && u.path == "/?q=1", "query without a path");
        for (const char* bad : {"", "ftp://x/", "levels.antonretro.com", "http://", "http://:80/", "http://a b/", "http://u:p@h/", "http://h:99999/", "http://h:abc/", "http://h\\x/", "https:/h"})
            check(!parseUrl(bad).ok, std::string("rejects ") + bad);
        const std::string req = buildRequest("POST", parseUrl("http://h.test:81/p"), "{}", {{"X-Device-Key", "abc"}, {"Bad\r\nName", "v"}, {"X-Evil", "v\r\nInjected: 1"}, {"Host", "evil"}, {"Content-Length", "999"}});
        check(req.find("POST /p HTTP/1.1\r\n") == 0, "request line");
        check(req.find("Host: h.test:81\r\n") != std::string::npos && req.find("evil") == std::string::npos, "host header is ours");
        check(req.find("X-Device-Key: abc\r\n") != std::string::npos, "custom header sent");
        check(req.find("Injected") == std::string::npos && req.find("Bad") == std::string::npos, "header injection dropped");
        check(req.find("Content-Length: 2\r\n") != std::string::npos && req.find("999") == std::string::npos, "content length is ours");
        check(req.size() >= 2 && req.substr(req.size() - 2) == "{}" && req.find("\r\n\r\n{}") != std::string::npos, "body after the blank line");
        check(buildRequest("GET", parseUrl("https://h.test/"), "", {}).find("Content-Length") == std::string::npos, "no length on a bodiless GET");
    }
    // 2. replies, one byte at a time and in bigger pieces
    for (size_t piece : {size_t(1), size_t(3), size_t(8192)}) {
        const std::string tag = " (piece " + std::to_string(piece) + ")";
        HttpResponse r = run("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: 11\r\n\r\n{\"ok\":true}", piece);
        check(r.status == 200 && r.body == "{\"ok\":true}" && r.ok(), "content-length reply" + tag);
        r = run("HTTP/1.1 201 Created\r\ncontent-LENGTH: 3\r\nX-A: b\r\n\r\nabcEXTRA", piece);
        check(r.status == 201 && r.body == "abc", "extra bytes after the length are ignored, header case does not matter" + tag);
        r = run("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n5\r\nhello\r\n6;ext=1\r\n world\r\n0\r\nTrailer: x\r\n\r\n", piece);
        check(r.status == 200 && r.body == "hello world", "chunked reply" + tag + " got '" + r.body + "'");
        r = run("HTTP/1.1 200 OK\r\nConnection: close\r\n\r\nuntil close", piece);
        check(r.status == 200 && r.body == "until close", "close-delimited reply" + tag);
        r = run("HTTP/1.1 204 No Content\r\n\r\n", piece);
        check(r.status == 204 && r.body.empty(), "204" + tag);
        r = run("HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\n\r\n", piece);
        check(r.status == 404 && r.body.empty() && !r.ok(), "empty 404" + tag);
        r = run("HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\nab", piece);
        check(r.status == 0 && !r.error.empty(), "cut-short body is an error" + tag);
        r = run("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n5\r\nhel", piece);
        check(r.status == 0, "cut-short chunk is an error" + tag);
    }
    {
        check(run("<html>not http</html>\r\n\r\n").status == 0, "not an HTTP reply");
        check(run("HTTP/1.1 999 Nope\r\nContent-Length: 0\r\n\r\n").status == 0, "bad status");
        check(run("HTTP/1.1 200 OK\r\nContent-Length: 99999999999\r\n\r\n").status == 0, "huge content length refused");
        check(run("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\nZZ\r\nx\r\n").status == 0, "bad chunk size");
        check(run("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n3\r\nabcXX0\r\n\r\n").status == 0, "bad chunk end");
        check(run("").status == 0, "an empty reply");
        check(run("HTTP/1.1 200 OK\r\nContent-Length: 4\r\n\r\nab", 1000, true).status == 0, "timeout while reading");
        const HttpResponse r = run("HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\nok", 7, false, "POST");
        check(r.status == 200, "POST reply");
        std::string head(70000, 'a');
        check(run("HTTP/1.1 200 OK\r\nX: " + head).status == 0, "endless header refused");
        FakeTransport t;
        t.reply = "HTTP/1.1 200 OK\r\nContent-Length: 0\r\n\r\n";
        requestOverTransport(t, "POST", "https://levels.antonretro.com/api/levels", "{}", {}, 1000);
        check(t.host == "levels.antonretro.com" && t.port == 443 && t.tlsAsked, "https asks the transport for TLS on 443");
        check(t.sent.find("POST /api/levels HTTP/1.1\r\nHost: levels.antonretro.com\r\n") == 0, "request sent through the transport");
        FakeTransport bad;
        bad.connectOk = false;
        HttpResponse r2 = requestOverTransport(bad, "GET", "http://h.test/", "", {}, 1000);
        check(r2.status == 0 && r2.error == "refused", "connect failure keeps its reason");
        FakeTransport nosend;
        nosend.sendOk = false;
        check(requestOverTransport(nosend, "GET", "http://h.test/", "", {}, 1000).status == 0, "send failure");
        check(requestOverTransport(nosend, "GET", "nonsense", "", {}, 1000).error == "bad URL", "bad URL");
    }

#ifdef _WIN32
    // 4. the socket backend against the real server, compared with WinHTTP
    {
        const auto t0 = std::chrono::steady_clock::now();
        const HttpResponse dead = httpRequestSockets("GET", "http://127.0.0.1:1/api/health", "", {}, 1500);
        check(dead.status == 0 && !dead.error.empty(), "nothing listening: status 0 with a reason (" + dead.error + ")");
        check(std::chrono::steady_clock::now() - t0 < std::chrono::seconds(8), "nothing listening: quick");
        check(httpRequestSockets("GET", "https://127.0.0.1:1/", "", {}, 1500).status == 0, "https is refused on the socket backend");
        check(httpRequestSockets("GET", "http://no-such-host.invalid/", "", {}, 1500).status == 0, "unknown host");
    }
    const fs::path serverDir = findServerDir();
    if (serverDir.empty()) { std::printf("http tests: no server folder found, live part skipped\n"); return failures ? 1 : 0; }
    const fs::path tmp = fs::temp_directory_path() / "mvr_http_test";
    std::error_code ec;
    fs::remove_all(tmp, ec);
    fs::create_directories(tmp);
    const int port = 18400 + static_cast<int>(GetCurrentProcessId() % 200);
    ServerProc server;
    if (!server.start("python -I \"" + (serverDir / "run.py").string() + "\" --port " + std::to_string(port) + " --db \"" + (tmp / "t.db").string() + "\"")) {
        std::printf("http tests: could not start python, live part skipped\n");
        return failures ? 1 : 0;
    }
    const std::string base = "http://127.0.0.1:" + std::to_string(port);
    bool up = false;
    for (int i = 0; i < 50 && !up; ++i) {
        up = httpRequest("GET", base + "/api/health", "", {}, 500).ok();
        if (!up) std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }
    if (!up) { std::printf("http tests: server did not start, live part skipped\n"); return failures ? 1 : 0; }
    struct Case { const char* method; const char* path; std::string body; };
    const Case cases[] = {{"GET", "/api/health", ""}, {"GET", "/api/levels?limit=5", ""}, {"GET", "/api/levels/999", ""},
                          {"POST", "/api/levels", "{\"code\":\"nope\"}"}, {"GET", "/", ""}, {"GET", "/static/placeholder.svg", ""}};
    for (const Case& c : cases) {
        const HttpResponse a = httpRequest(c.method, base + c.path, c.body, {{"Content-Type", "application/json"}, {"X-Device-Key", "k"}}, 3000);
        const HttpResponse b = httpRequestSockets(c.method, base + c.path, c.body, {{"Content-Type", "application/json"}, {"X-Device-Key", "k"}}, 3000);
        check(a.status != 0 && a.status == b.status && a.body == b.body,
              std::string("socket backend == WinHTTP for ") + c.method + " " + c.path + " (" + std::to_string(a.status) + " vs " + std::to_string(b.status) + ")");
    }
    const HttpResponse health = httpRequestSockets("GET", base + "/api/health", "", {}, 3000);
    check(health.ok() && health.body.find("\"ok\"") != std::string::npos, "health over sockets: " + health.body);
#else
    std::printf("http tests: live part is Windows-only, skipped\n");
#endif
    std::printf(failures ? "http tests: %d FAILED\n" : "http tests passed\n", failures);
    return failures ? 1 : 0;
}
