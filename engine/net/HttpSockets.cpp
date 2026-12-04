#include "engine/net/HttpWire.h"

#if !defined(__WIIU__) && !defined(__WII__)  // the Wii has no BSD sockets (Http.cpp answers "not available"); the Wii U uses HttpWiiU.cpp (its own socket and TLS library)
#include <algorithm>
#include <chrono>
#include <cstring>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET sock_t;
static const sock_t kBad = INVALID_SOCKET;
static void closeSock(sock_t s) { closesocket(s); }
static void setNonBlocking(sock_t s, bool on) { u_long m = on ? 1 : 0; ioctlsocket(s, FIONBIO, &m); }
static bool inProgress() { const int e = WSAGetLastError(); return e == WSAEWOULDBLOCK || e == WSAEINPROGRESS; }
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#include <cerrno>
typedef int sock_t;
static const sock_t kBad = -1;
static void closeSock(sock_t s) { close(s); }
static void setNonBlocking(sock_t s, bool on) { const int f = fcntl(s, F_GETFL, 0); fcntl(s, F_SETFL, on ? (f | O_NONBLOCK) : (f & ~O_NONBLOCK)); }
static bool inProgress() { return errno == EINPROGRESS || errno == EWOULDBLOCK; }
#endif

namespace mvr::net {
namespace {

using Clock = std::chrono::steady_clock;

// Plain TCP (no TLS). Every wait is capped, and the whole request has one deadline (3x the per-step timeout) so a server that
// trickles bytes cannot hold a worker thread forever.
class PlainSocket : public Transport {
public:
    ~PlainSocket() override { if (s_ != kBad) closeSock(s_); }

    bool connect(const std::string& host, int port, bool tls, int timeoutMs, std::string& error) override {
        if (tls) { error = "https is not available in this build"; return false; }
        timeoutMs_ = timeoutMs;
        deadline_ = Clock::now() + std::chrono::milliseconds(timeoutMs * 3);
#ifdef _WIN32
        static bool started = false;
        if (!started) { WSADATA d; if (WSAStartup(MAKEWORD(2, 2), &d) != 0) { error = "no network stack"; return false; } started = true; }
#endif
        addrinfo hints{};
        hints.ai_family = AF_UNSPEC;
        hints.ai_socktype = SOCK_STREAM;
        addrinfo* list = nullptr;
        if (getaddrinfo(host.c_str(), std::to_string(port).c_str(), &hints, &list) != 0 || !list) { error = "cannot find the server"; return false; }
        for (addrinfo* a = list; a && s_ == kBad; a = a->ai_next) {
            sock_t s = ::socket(a->ai_family, a->ai_socktype, a->ai_protocol);
            if (s == kBad) continue;
            setNonBlocking(s, true);
            int rc = ::connect(s, a->ai_addr, static_cast<int>(a->ai_addrlen));
            if (rc != 0 && !inProgress()) { closeSock(s); continue; }
            if (rc != 0 && !wait(s, true)) { closeSock(s); continue; }
            int soErr = 0;
            socklen_t len = sizeof soErr;
            getsockopt(s, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&soErr), &len);
            if (soErr != 0) { closeSock(s); continue; }
            s_ = s;
        }
        freeaddrinfo(list);
        if (s_ == kBad) { error = "cannot connect"; return false; }
        return true;
    }

    bool send(const char* data, size_t n) override {
        size_t done = 0;
        while (done < n) {
            if (!wait(s_, true)) return false;
            const int w = ::send(s_, data + done, static_cast<int>(n - done), 0);
            if (w < 0) { if (inProgress()) continue; return false; }
            done += static_cast<size_t>(w);
        }
        return true;
    }

    int recv(char* buf, size_t cap) override {
        for (;;) {
            if (!wait(s_, false)) return -1;
            const int r = ::recv(s_, buf, static_cast<int>(cap), 0);
            if (r >= 0) return r;
            if (!inProgress()) return -1;
        }
    }

private:
    // Waits until the socket is ready (write: connected / writable; read: data), up to the step timeout and the deadline.
    bool wait(sock_t s, bool forWrite) {
        const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline_ - Clock::now()).count();
        if (left <= 0) return false;
        const long ms = static_cast<long>(std::min<long long>(left, timeoutMs_));
        fd_set set;
        FD_ZERO(&set);
        FD_SET(s, &set);
        timeval tv{};  // field types differ per platform (macOS: tv_usec is int)
        tv.tv_sec = static_cast<decltype(tv.tv_sec)>(ms / 1000);
        tv.tv_usec = static_cast<decltype(tv.tv_usec)>((ms % 1000) * 1000);
        const int rc = ::select(static_cast<int>(s) + 1, forWrite ? nullptr : &set, forWrite ? &set : nullptr, nullptr, &tv);
        return rc > 0;
    }
    sock_t s_ = kBad;
    int timeoutMs_ = 5000;
    Clock::time_point deadline_;
};

}  // namespace

HttpResponse httpRequestSockets(const std::string& method, const std::string& url, const std::string& body,
                                const std::vector<std::pair<std::string, std::string>>& headers, int timeoutMs) {
    PlainSocket t;
    return requestOverTransport(t, method, url, body, headers, timeoutMs);
}

}  // namespace mvr::net

#endif  // !__WIIU__ && !__WII__
