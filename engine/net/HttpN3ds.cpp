#ifdef __3DS__
// 3DS HTTP(S): the console's own http:C service (httpc) and its TLS stack. Ours.
//
// NOT TESTED ON HARDWARE yet (Azahar only). Notes for a console test:
//  * The 3DS TLS stack is old: levels.antonretro.com serves an RSA certificate for old consoles, which it can verify with the
//    ISRG Root X1 we add (HttpWiiUCerts.h; the console's own store has no ISRG roots).
//  * Any failure is status 0 with `error` set. A TLS failure says so plainly ("secure connection failed"), and the online
//    screens show their offline text.
#include <3ds.h>
#include <algorithm>
#include <cstring>
#include <mutex>
#include "engine/net/Http.h"
#include "engine/net/HttpWiiUCerts.h"

namespace mvr::net {
namespace {

std::mutex gMutex;  // httpc contexts are cheap, but keep one request at a time (the service has few sessions)
bool gInit = false, gUp = false;

bool initOnce() {
    if (!gInit) {
        gInit = true;
        acInit();
        gUp = R_SUCCEEDED(httpcInit(0x1000));
    }
    return gUp;
}

HTTPC_RequestMethod methodOf(const std::string& m) {
    if (m == "POST") return HTTPC_METHOD_POST;
    if (m == "PUT") return HTTPC_METHOD_PUT;
    if (m == "DELETE") return HTTPC_METHOD_DELETE;
    if (m == "HEAD") return HTTPC_METHOD_HEAD;
    return HTTPC_METHOD_GET;
}

std::string describe(Result rc, bool https) {
    char hex[16];
    std::snprintf(hex, sizeof hex, "%08lX", static_cast<unsigned long>(rc));
    // httpc reports TLS trouble from module 'ssl' / http errors around the handshake (0xD8A0A0xx).
    if (https && (R_MODULE(rc) == RM_SSL || (rc & 0xFFFFFF00u) == 0xD8A0A000u))
        return std::string("secure connection failed (TLS, ") + hex + ")";
    if (R_DESCRIPTION(rc) == RD_TIMEOUT) return std::string("no answer (timeout, ") + hex + ")";
    return std::string("no answer (") + hex + ")";
}

}  // namespace

HttpResponse httpRequest(const std::string& method, const std::string& url, const std::string& body,
                         const std::vector<std::pair<std::string, std::string>>& headers, int timeoutMs) {
    HttpResponse res;
    std::lock_guard<std::mutex> lock(gMutex);
    if (!initOnce()) {
        res.error = "no network service";
        return res;
    }
    u32 wifi = 0;
    if (R_FAILED(ACU_GetWifiStatus(&wifi)) || wifi == 0) {
        res.error = "offline (no Wi-Fi)";
        return res;
    }
    std::string where = url;
    for (int hop = 0; hop < 4; ++hop) {
        const bool https = where.rfind("https://", 0) == 0;
        httpcContext ctx;
        Result rc = httpcOpenContext(&ctx, methodOf(method), where.c_str(), 1);
        if (R_FAILED(rc)) { res.error = describe(rc, https); return res; }
        httpcSetKeepAlive(&ctx, HTTPC_KEEPALIVE_DISABLED);
        if (https) {
            httpcAddTrustedRootCA(&ctx, kRoot_ISRG_Root_X1, sizeof kRoot_ISRG_Root_X1);
            httpcAddTrustedRootCA(&ctx, kRoot_ISRG_Root_X2, sizeof kRoot_ISRG_Root_X2);
            httpcAddDefaultCert(&ctx, SSLC_DefaultRootCert_DigiCert_EV);
            httpcAddDefaultCert(&ctx, SSLC_DefaultRootCert_CyberTrust);
        }
        httpcAddRequestHeaderField(&ctx, "User-Agent", "MultiverseRevival/1.0 (3DS)");
        httpcAddRequestHeaderField(&ctx, "Connection", "close");
        for (const auto& h : headers) httpcAddRequestHeaderField(&ctx, h.first.c_str(), h.second.c_str());
        if (!body.empty())
            httpcAddPostDataRaw(&ctx, reinterpret_cast<const u32*>(body.data()), static_cast<u32>(body.size()));
        rc = httpcBeginRequest(&ctx);
        u32 status = 0;
        if (R_SUCCEEDED(rc))
            rc = httpcGetResponseStatusCodeTimeout(&ctx, &status, static_cast<u64>(std::max(timeoutMs, 1000)) * 1000000ull);
        if (R_FAILED(rc)) {
            res.error = describe(rc, https);
            httpcCloseContext(&ctx);
            return res;
        }
        if (status >= 300 && status < 400) {
            std::string loc(1024, '\0');
            if (R_SUCCEEDED(httpcGetResponseHeader(&ctx, "Location", loc.data(), static_cast<u32>(loc.size() - 1))) && loc[0]) {
                httpcCloseContext(&ctx);
                where = loc.c_str();
                continue;
            }
        }
        res.status = static_cast<int>(status);
        // Heap buffer: 3DS std::thread stacks are small, so a 16 KB stack array overflows and crashes on hardware.
        std::vector<u8> buf(4096);
        for (;;) {
            u32 got = 0;
            rc = httpcDownloadData(&ctx, buf.data(), static_cast<u32>(buf.size()), &got);
            if (res.body.size() + got > kMaxBody) {
                res.status = 0;
                res.error = "reply too big";
                res.body.clear();
                break;
            }
            res.body.append(reinterpret_cast<const char*>(buf.data()), got);
            if (rc != static_cast<Result>(HTTPC_RESULTCODE_DOWNLOADPENDING)) {
                if (R_FAILED(rc)) {
                    res.status = 0;
                    res.error = describe(rc, https);
                    res.body.clear();
                }
                break;
            }
        }
        httpcCloseContext(&ctx);
        return res;
    }
    res.error = "too many redirects";
    return res;
}

}  // namespace mvr::net
#endif
