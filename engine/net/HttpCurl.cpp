// Desktop Linux: http and https through the system's own libcurl, so https uses the certificates the distribution keeps up to date.
// The library is opened while the game runs (dlopen) instead of being linked: the same game file then starts on every distribution,
// also on one without libcurl, where plain http still works and https says what is missing.
// Only libcurl's documented, frozen numbers are used (the option and info ids of curl.h never change within libcurl.so.4).
#if defined(__linux__) && !defined(__ANDROID__)
#include <dlfcn.h>

#include <algorithm>
#include <string>

#include "engine/net/Http.h"
#include "engine/net/HttpWire.h"

namespace mvr::net {
namespace {

struct Curl {
    using GlobalInit = int (*)(long);
    using Init = void* (*)();
    using SetOpt = int (*)(void*, int, ...);
    using Perform = int (*)(void*);
    using GetInfo = int (*)(void*, int, ...);
    using Cleanup = void (*)(void*);
    using Append = void* (*)(void*, const char*);
    using FreeList = void (*)(void*);
    using StrError = const char* (*)(int);

    Init init = nullptr;
    SetOpt setopt = nullptr;
    Perform perform = nullptr;
    GetInfo getinfo = nullptr;
    Cleanup cleanup = nullptr;
    Append append = nullptr;
    FreeList freeList = nullptr;
    StrError strerror = nullptr;
    bool ready = false;

    Curl() {
        // The usual name, then Debian/Ubuntu's GnuTLS and NSS variants of the same library.
        for (const char* name : {"libcurl.so.4", "libcurl-gnutls.so.4", "libcurl-nss.so.4", "libcurl.so"}) {
            void* lib = dlopen(name, RTLD_NOW | RTLD_LOCAL);
            if (!lib) continue;
            if (load(lib)) { ready = true; return; }
            dlclose(lib);
        }
    }

    bool load(void* lib) {
        const auto globalInit = reinterpret_cast<GlobalInit>(dlsym(lib, "curl_global_init"));
        init = reinterpret_cast<Init>(dlsym(lib, "curl_easy_init"));
        setopt = reinterpret_cast<SetOpt>(dlsym(lib, "curl_easy_setopt"));
        perform = reinterpret_cast<Perform>(dlsym(lib, "curl_easy_perform"));
        getinfo = reinterpret_cast<GetInfo>(dlsym(lib, "curl_easy_getinfo"));
        cleanup = reinterpret_cast<Cleanup>(dlsym(lib, "curl_easy_cleanup"));
        append = reinterpret_cast<Append>(dlsym(lib, "curl_slist_append"));
        freeList = reinterpret_cast<FreeList>(dlsym(lib, "curl_slist_free_all"));
        strerror = reinterpret_cast<StrError>(dlsym(lib, "curl_easy_strerror"));
        return globalInit && init && setopt && perform && getinfo && cleanup && append && freeList && strerror &&
               globalInit(3L /* CURL_GLOBAL_DEFAULT */) == 0;
    }
};

// Opened once, on the first request (a function-local static is safe when two worker threads ask at the same time).
const Curl& curl() {
    static const Curl c;
    return c;
}

enum : int {
    kOptPost = 47, kOptFollow = 52, kOptMaxRedirs = 68, kOptNoSignal = 99, kOptLowSpeedLimit = 19, kOptLowSpeedTime = 20,
    kOptConnectTimeoutMs = 156, kOptProtocols = 181, kOptRedirProtocols = 182,
    kOptWriteData = 10001, kOptUrl = 10002, kOptErrorBuffer = 10010, kOptPostFields = 10015, kOptUserAgent = 10018,
    kOptHttpHeader = 10023, kOptCustomRequest = 10036, kOptWriteFunction = 20011, kOptPostFieldSize = 60,
    kInfoResponseCode = 0x200002,
};
constexpr long kProtoHttp = 1, kProtoHttps = 2;

struct Sink {
    std::string body;
    bool tooBig = false;
};

size_t onBody(char* data, size_t size, size_t count, void* user) {
    Sink& s = *static_cast<Sink*>(user);
    const size_t n = size * count;
    if (s.body.size() + n > kMaxBody) { s.tooBig = true; return 0; }  // a short count makes libcurl stop
    s.body.append(data, n);
    return n;
}

// The same words as the Windows code, so the online screens (game/levels/ServerList.cpp tlsProblemMessage) can tell a certificate
// problem from being offline.
std::string reason(const Curl& c, int code, const char* detail) {
    const std::string more = detail && *detail ? detail : c.strerror(code);
    switch (code) {
        case 5: case 6: return "cannot find the server (name not resolved)";
        case 7: return "cannot connect";
        case 28: return "no answer (timeout)";
        case 35: return "secure connection failed (TLS): " + more;
        case 51: case 60: return "certificate problem: " + more;
        case 77: return "certificate list of this computer cannot be read (TLS)";
        default: return "no answer (" + more + ")";
    }
}

bool clean(const std::string& s) { return s.find_first_of("\r\n") == std::string::npos; }

bool sameName(const std::string& a, const char* b) {
    const std::string other = b;
    return a.size() == other.size() && std::equal(a.begin(), a.end(), other.begin(), [](char x, char y) {
        return (x >= 'A' && x <= 'Z' ? x + 32 : x) == (y >= 'A' && y <= 'Z' ? y + 32 : y);
    });
}

}  // namespace

HttpResponse httpRequest(const std::string& method, const std::string& url, const std::string& body,
                         const std::vector<std::pair<std::string, std::string>>& headers, int timeoutMs) {
    HttpResponse res;
    const ParsedUrl parsed = parseUrl(url);
    if (!parsed.ok) { res.error = "bad URL"; return res; }
    if (body.size() > kMaxBody) { res.error = "request too big"; return res; }
    const Curl& c = curl();
    if (!c.ready) {
        if (!parsed.https) return httpRequestSockets(method, url, body, headers, timeoutMs);
        res.error = "libcurl is missing on this computer (install the package libcurl4 or curl)";
        return res;
    }
    void* h = c.init();
    if (!h) { res.error = "no network stack"; return res; }

    void* list = nullptr;
    const auto add = [&](const std::string& line) { if (void* next = c.append(list, line.c_str())) list = next; };
    bool hasType = false;
    for (const auto& [name, value] : headers) {
        if (name.empty() || !clean(name) || !clean(value) || sameName(name, "Host") || sameName(name, "Content-Length")) continue;
        hasType = hasType || sameName(name, "Content-Type");
        add(name + ": " + value);
    }
    if (!body.empty() || method == "POST") {
        add("Expect:");                       // send the body at once, like the other platforms
        if (!hasType) add("Content-Type:");   // libcurl would call it a web form
    }

    Sink sink;
    char detail[256] = {};  // CURL_ERROR_SIZE
    const long wait = std::max(1, timeoutMs);
    c.setopt(h, kOptUrl, url.c_str());
    c.setopt(h, kOptErrorBuffer, detail);
    c.setopt(h, kOptNoSignal, 1L);  // requests run on worker threads
    c.setopt(h, kOptUserAgent, "MultiverseRevival/1.0");
    // Like the other platforms the limit is per step, not for the whole reply: a big theme on a slow line may take longer, a
    // server that goes quiet may not.
    c.setopt(h, kOptConnectTimeoutMs, wait);
    c.setopt(h, kOptLowSpeedLimit, 1L);
    c.setopt(h, kOptLowSpeedTime, (wait + 999) / 1000);
    c.setopt(h, kOptProtocols, kProtoHttp | kProtoHttps);
    c.setopt(h, kOptRedirProtocols, parsed.https ? kProtoHttps : (kProtoHttp | kProtoHttps));  // never from https down to http
    c.setopt(h, kOptFollow, 1L);
    c.setopt(h, kOptMaxRedirs, 5L);
    c.setopt(h, kOptWriteFunction, &onBody);
    c.setopt(h, kOptWriteData, static_cast<void*>(&sink));
    if (list) c.setopt(h, kOptHttpHeader, list);
    if (!body.empty() || method == "POST") {
        c.setopt(h, kOptPost, 1L);
        c.setopt(h, kOptPostFieldSize, static_cast<long>(body.size()));
        c.setopt(h, kOptPostFields, body.c_str());
    }
    if (method != "GET" && method != "POST") c.setopt(h, kOptCustomRequest, method.c_str());
    else if (method == "GET" && !body.empty()) c.setopt(h, kOptCustomRequest, "GET");

    const int code = c.perform(h);
    if (code == 0) {
        long status = 0;
        c.getinfo(h, kInfoResponseCode, &status);
        res.status = static_cast<int>(status);
        res.body = std::move(sink.body);
    } else {
        res.error = sink.tooBig ? "reply too big" : reason(c, code, detail);
    }
    c.cleanup(h);
    if (list) c.freeList(list);
    return res;
}

}  // namespace mvr::net
#endif
