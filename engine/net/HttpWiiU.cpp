#ifdef __WIIU__
// Wii U HTTP(S): the console's BSD-style sockets (wut) and its own TLS stack, NSSL. The HTTP part is the shared HttpWire.cpp.
//
// NOT TESTED ON HARDWARE (it only builds here). Things to check on a console:
//  * The network must be up (ACConnect). We call it once; if the console is offline the answer is "no answer" and the online
//    code shows its friendly offline text.
//  * NSSL's cipher suites are old. levels.antonretro.com currently serves an ECDSA P-384 Let's Encrypt chain; if the handshake
//    fails on the console, serve an RSA certificate too (certbot --key-type rsa) and test again.
//  * Root CAs: all of the console's built-in commercial roots plus the two ISRG roots in HttpWiiUCerts.h.
#include <nn/ac/ac_c.h>
#include <netdb.h>
#include <nsysnet/nssl.h>
#include <nsysnet/_socket.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#include <algorithm>
#include <cstring>
#include <mutex>
#include "engine/net/HttpWire.h"
#include "engine/net/HttpWiiUCerts.h"

// wut's socket header has no SO_RCVTIMEO / SO_SNDTIMEO; these are the usual BSD values (the console's socket library follows BSD).
// If the console ignores them the request simply has no timeout: it runs on the game's worker thread, so only that one online
// request stays pending.
#ifndef SO_RCVTIMEO
#define SO_RCVTIMEO 0x1006
#endif
#ifndef SO_SNDTIMEO
#define SO_SNDTIMEO 0x1005
#endif

namespace mvr::net {
namespace {

std::mutex gInitMutex;
bool gInitDone = false, gNetUp = false;
NSSLContextHandle gCtx = -1;

// Once per run: sockets, the network connection, NSSL and its root store.
bool initNetwork(std::string& error) {
    std::lock_guard<std::mutex> lock(gInitMutex);
    if (!gInitDone) {
        gInitDone = true;
        socket_lib_init();
        if (NNResult_IsSuccess(ACInitialize())) {
            BOOL connected = FALSE;
            if (NNResult_IsFailure(ACIsApplicationConnected(&connected)) || !connected) ACConnect();
            if (NNResult_IsSuccess(ACIsApplicationConnected(&connected)) && connected) gNetUp = true;
        }
        if (gNetUp && NSSLInit() >= 0) {
            gCtx = NSSLCreateContext(0);
            if (gCtx >= 0) {
                for (int id = NSSL_SERVER_CERT_GROUP_NINTENDO_FIRST; id <= NSSL_SERVER_CERT_GROUP_NINTENDO_LAST; ++id) NSSLAddServerPKI(gCtx, static_cast<NSSLServerCertId>(id));
                for (int id = NSSL_SERVER_CERT_GROUP_COMMERCIAL_FIRST; id <= NSSL_SERVER_CERT_GROUP_COMMERCIAL_LAST; ++id) NSSLAddServerPKI(gCtx, static_cast<NSSLServerCertId>(id));
                NSSLAddServerPKIExternal(gCtx, kRoot_ISRG_Root_X1, sizeof kRoot_ISRG_Root_X1, 0);
                NSSLAddServerPKIExternal(gCtx, kRoot_ISRG_Root_X2, sizeof kRoot_ISRG_Root_X2, 0);
            }
        }
    }
    if (!gNetUp) { error = "the console is not connected to the network"; return false; }
    if (gCtx < 0) { error = "no TLS"; return false; }
    return true;
}

class WiiUTransport : public Transport {
public:
    ~WiiUTransport() override {
        if (conn_ >= 0) NSSLDestroyConnection(conn_);
        if (sock_ >= 0) close(sock_);
    }

    bool connect(const std::string& host, int port, bool tls, int timeoutMs, std::string& error) override {
        if (!initNetwork(error)) return false;
        // getaddrinfo, not gethostbyname: wut's gethostbyname reads h_errno through a pointer that is null in Cemu (a crash
        // at every start with the update check on), and its answer is one shared buffer for all threads.
        sockaddr_in addr{};
        {
            addrinfo hints{};
            hints.ai_family = AF_INET;
            hints.ai_socktype = SOCK_STREAM;
            addrinfo* found = nullptr;
            if (getaddrinfo(host.c_str(), nullptr, &hints, &found) != 0 || !found || !found->ai_addr) {
                if (found) freeaddrinfo(found);
                error = "cannot find the server";
                return false;
            }
            std::memcpy(&addr, found->ai_addr, sizeof addr);
            freeaddrinfo(found);
        }
        sock_ = socket(AF_INET, SOCK_STREAM, 0);
        if (sock_ < 0) { error = "no socket"; return false; }
        nsysnet_timeval tv{timeoutMs / 1000, (timeoutMs % 1000) * 1000};
        setsockopt(sock_, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
        setsockopt(sock_, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
        addr.sin_family = AF_INET;
        addr.sin_port = htons(static_cast<uint16_t>(port));
        if (::connect(sock_, reinterpret_cast<sockaddr*>(&addr), sizeof addr) != 0) { error = "cannot connect"; return false; }
        if (tls) {
            conn_ = NSSLCreateConnection(gCtx, host.c_str(), static_cast<int32_t>(host.size()), 0, sock_, 1);
            if (conn_ < 0) { error = "TLS handshake failed (" + std::to_string(conn_) + ")"; conn_ = -1; return false; }
        }
        return true;
    }

    bool send(const char* data, size_t n) override {
        size_t done = 0;
        while (done < n) {
            const int32_t chunk = static_cast<int32_t>(std::min<size_t>(n - done, 16 * 1024));
            if (conn_ >= 0) {
                int32_t wrote = 0;
                if (NSSLWrite(conn_, data + done, chunk, &wrote) < 0 || wrote <= 0) return false;
                done += static_cast<size_t>(wrote);
            } else {
                const int w = ::send(sock_, data + done, chunk, 0);
                if (w <= 0) return false;
                done += static_cast<size_t>(w);
            }
        }
        return true;
    }

    int recv(char* buf, size_t cap) override {
        if (conn_ >= 0) {
            int32_t got = 0;
            const NSSLError e = NSSLRead(conn_, buf, static_cast<int32_t>(cap), &got);
            if (e == NSSL_ERROR_ZERO_RETURN) return 0;  // the server closed cleanly
            if (e < 0) return -1;
            return got;
        }
        const int r = ::recv(sock_, buf, cap, 0);
        return r < 0 ? -1 : r;
    }

private:
    int sock_ = -1;
    NSSLConnectionHandle conn_ = -1;
};

}  // namespace

HttpResponse httpRequestWiiU(const std::string& method, const std::string& url, const std::string& body,
                             const std::vector<std::pair<std::string, std::string>>& headers, int timeoutMs) {
    WiiUTransport t;
    return requestOverTransport(t, method, url, body, headers, timeoutMs);
}

}  // namespace mvr::net
#endif  // __WIIU__
