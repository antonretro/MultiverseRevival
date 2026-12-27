#include "game/lan/Platform.h"
#if MVR_LAN
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#else
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif
#include "game/lan/Session.h"
#include "game/levels/LevelCode.h"
#include <SDL_timer.h>
#include <miniz.h>
#include <algorithm>
#include <cmath>
#include "game/player/Character.h"
#include "game/player/PowerUp.h"
#include <array>
#include <cstring>
#include <random>
#include <string_view>

namespace mvr::lan {
namespace {
constexpr char protocol[] = "MVR-LAN/3";
constexpr char knockout[] = "MVR-ROYALE/1";
constexpr char timed[] = "MVR-CHALLENGE/1";
constexpr char legacy[] = "MVR-LAN/2";
constexpr size_t maxPixels = 960 * 540;
constexpr size_t maxFrame = maxPixels * 2 + 4096;
constexpr size_t maxPacket = kMaxLevelCodeChars + 512;
constexpr uint64_t timeout = 10000;
using Bytes = std::string;
#ifdef _WIN32
using AddrLen = int;
constexpr int sendFlags = 0;
bool pending() { return WSAGetLastError() == WSAEWOULDBLOCK; }
bool nonblocking(SOCKET fd) {
    u_long yes = 1;
    return ioctlsocket(fd, FIONBIO, &yes) == 0;
}
#else
using SOCKET = int;
using AddrLen = socklen_t;
constexpr int INVALID_SOCKET = -1;
#ifdef MSG_NOSIGNAL
constexpr int sendFlags = MSG_NOSIGNAL;
#else
constexpr int sendFlags = 0;
#endif
bool pending() { return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINPROGRESS || errno == EINTR; }
bool nonblocking(SOCKET fd) {
    const int flags = fcntl(fd, F_GETFL);
    return flags >= 0 && fcntl(fd, F_SETFL, flags | O_NONBLOCK) == 0 && fcntl(fd, F_SETFD, FD_CLOEXEC) == 0;
}
#endif

struct Net {
    uint32_t ip, mask; // host byte order
    bool contains(uint32_t addr) const { return (addr & mask) == (ip & mask); }
};

bool privateIp(uint32_t ip) {
    return (ip >> 24) == 10 || (ip >> 20) == 0xac1 || (ip >> 16) == 0xc0a8 ||
           (ip >> 16) == 0xa9fe || ip == INADDR_LOOPBACK;
}

std::vector<Net> networks() {
    std::vector<Net> result{{INADDR_LOOPBACK, 0xffffffffu}};
#ifdef _WIN32
    ULONG size = 16384;
    std::vector<unsigned char> buffer(size);
    auto query = [&] {
        return GetAdaptersAddresses(AF_INET, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER,
                                    nullptr, reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data()), &size);
    };
    ULONG rc = query();
    if (rc == ERROR_BUFFER_OVERFLOW) { buffer.resize(size); rc = query(); }
    if (rc != NO_ERROR) return result;
    for (auto a = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data()); a; a = a->Next) {
        if (a->OperStatus != IfOperStatusUp ||
            (a->IfType != IF_TYPE_IEEE80211 && a->IfType != IF_TYPE_ETHERNET_CSMACD)) continue;
        for (auto u = a->FirstUnicastAddress; u; u = u->Next) {
            if (!u->Address.lpSockaddr || u->Address.lpSockaddr->sa_family != AF_INET) continue;
            uint32_t ip = ntohl(reinterpret_cast<sockaddr_in*>(u->Address.lpSockaddr)->sin_addr.s_addr);
            int prefix = u->OnLinkPrefixLength;
            if (privateIp(ip) && prefix >= 8 && prefix <= 30) result.push_back({ip, ~0u << (32 - prefix)});
        }
    }
#else
    ifaddrs* list = nullptr;
    if (getifaddrs(&list)) return result;
    for (auto* it = list; it; it = it->ifa_next) {
        if (!it->ifa_addr || !it->ifa_netmask || it->ifa_addr->sa_family != AF_INET ||
            !(it->ifa_flags & IFF_UP) || !(it->ifa_flags & IFF_BROADCAST)) continue;
        uint32_t ip = ntohl(reinterpret_cast<sockaddr_in*>(it->ifa_addr)->sin_addr.s_addr);
        uint32_t mask = ntohl(reinterpret_cast<sockaddr_in*>(it->ifa_netmask)->sin_addr.s_addr);
        if (privateIp(ip) && mask >= 0xff000000u && mask <= 0xfffffffcu) result.push_back({ip, mask});
    }
    freeifaddrs(list);
#endif
    return result;
}

sockaddr_in address(uint32_t ip, uint16_t port) {
    sockaddr_in a{};
#ifdef __APPLE__
    a.sin_len = sizeof a;
#endif
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(ip);
    a.sin_port = htons(port);
    return a;
}
void drop(SOCKET& fd) {
    if (fd == INVALID_SOCKET) return;
#ifdef _WIN32
    closesocket(fd);
#else
    ::close(fd);
#endif
    fd = INVALID_SOCKET;
}
SOCKET openSocket(int type, uint16_t port, bool loopbackOnly) {
    SOCKET fd = socket(AF_INET, type, 0);
    if (fd == INVALID_SOCKET) return fd;
    int opt = 1;
    if (type == SOCK_DGRAM) setsockopt(fd, SOL_SOCKET, SO_BROADCAST, reinterpret_cast<char*>(&opt), sizeof opt);
#ifdef _WIN32
    if (port) setsockopt(fd, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<char*>(&opt), sizeof opt);
#else
    if (port && type == SOCK_STREAM) setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof opt);
#endif
    auto a = address(loopbackOnly ? INADDR_LOOPBACK : INADDR_ANY, port);
    if (!nonblocking(fd) || bind(fd, reinterpret_cast<sockaddr*>(&a), sizeof a)) drop(fd);
    return fd;
}

std::string clean(std::string_view str, size_t limit) {
    std::string result;
    for (size_t i = 0; i < str.size();) {
        const unsigned char c = str[i];
        const size_t n = c < 128 ? 1 : c < 194 ? 0 : c < 224 ? 2 : c < 240 ? 3 : c < 245 ? 4 : 0;
        if (!n || i + n > str.size() || result.size() + n > limit) break;
        for (size_t j = 1; j < n; ++j)
            if ((str[i+j] & 0xc0) != 0x80) return "Player";
        if (n >= 3) {
            const unsigned char next = str[i+1];
            if ((c == 0xe0 && next < 0xa0) || (c == 0xed && next >= 0xa0) ||
                (c == 0xf0 && next < 0x90) || (c == 0xf4 && next >= 0x90)) return "Player";
        }
        if (c >= 32 && c != 127) result += str.substr(i, n);
        i += n;
    }
    return result.empty() ? "Player" : result;
}
std::string field(std::string_view& data, size_t limit) {
    size_t end = data.find('\n');
    if (end == std::string_view::npos || end > limit) return {};
    std::string value(data.substr(0, end));
    data.remove_prefix(end + 1);
    return value;
}
void append32(Bytes& out, uint32_t value) {
    value = htonl(value);
    out.append(reinterpret_cast<const char*>(&value), 4);
}
uint32_t read32(std::string_view bytes) {
    uint32_t value;
    std::memcpy(&value, bytes.data(), 4);
    return ntohl(value);
}
std::string fingerprint(const std::string& code) {
    return std::to_string(mz_crc32(0, reinterpret_cast<const unsigned char*>(code.data()), code.size())) +
           "-" + std::to_string(code.size());
}
} // namespace

struct Session::State {
    bool started = false, server = false, dialing = false, ready = false, paused = false;
    SOCKET udp = INVALID_SOCKET, listener = INVALID_SOCKET, peer = INVALID_SOCKET;
    std::vector<Net> nets;
    std::vector<Room> rooms;
    uint64_t oldVersionAt = 0;
    uint32_t direct = 0;
    Stage stage;
    bool royale = false, challenge = false;
    const char* version() const { return challenge ? timed : royale ? knockout : protocol; }
    // A Challenge listener owns one ordinary nonblocking transport per guest.
    // Each has separate buffers, timeout and transfer cache. Only the listener
    // assigns slots and owns the route, countdown, life budget and scoreboard.
    State* parent = nullptr;
    int slot = 0;
    std::array<std::unique_ptr<State>, ChallengeRace::capacity> links;
    ChallengeRace series;
    std::array<Presence, ChallengeRace::capacity> poses{};
    uint64_t pingAt = 0;
    uint32_t rtt = 0;
    Royale race;
    Referee referee;
    bool reportedGoal = false;
    Frame latest;
    std::string name, other, id, message, cached, key;
    Bytes incoming, outgoing, audio;
    size_t sent = 0;
    uint64_t lastQuery = 0, lastRead = 0, lastPose = 0, lastSend = 0, lastFrame = 0, transfers = 0;
    Presence localPose, remotePose;
    bool watching = false, peerWatching = false, finishPending = false;
    bool dirty = false;
    uint8_t finished = 0, votes = 0;
    uint32_t round = 0;
    void clearPresence() {
        race = {};
        referee = {};
        reportedGoal = false;
        localPose = remotePose = {};
        watching = peerWatching = finishPending = votePending = false;
        audio.clear();
        latest = {};
        lastPose = 0;
    }
    bool changed = false, votePending = false;
    void resetRound() {
        ++round;
        finished = votes = 0;
        changed = true;
        clearPresence();
    }

    void start(bool loopbackOnly) {
        if (started) return;
#ifdef _WIN32
        WSADATA ws{};
        started = WSAStartup(MAKEWORD(2, 2), &ws) == 0;
#else
        started = true;
#endif
        if (started) nets = loopbackOnly ? std::vector<Net>{{INADDR_LOOPBACK, 0xffffffffu}} : networks();
    }
    ~State() {
        for (auto& link : links) link.reset();
        drop(peer); drop(listener); drop(udp);
#ifdef _WIN32
        if (started) WSACleanup();
#endif
    }
    bool local(const sockaddr_in& remote) const {
        uint32_t ip = ntohl(remote.sin_addr.s_addr);
        return privateIp(ip) && std::any_of(nets.begin(), nets.end(), [ip](Net n) { return n.contains(ip); });
    }
    void disconnect(std::string why) {
        drop(peer);
        ready = dialing = false;
        incoming.clear(); outgoing.clear(); audio.clear(); sent = 0;
        latest = {};
        resetRound();
        lastSend = 0;
        other.clear();
        if (!server) {
            challenge = false;
            series = {};
            poses = {};
            paused = false;
            // Do not offer a closed or previously full room until it replies again.
            rooms.clear();
            lastQuery = 0;
        }
        message = std::move(why);
    }
    void setupPeer() {
        int opt = 1;
#ifdef SO_NOSIGPIPE
        setsockopt(peer, SOL_SOCKET, SO_NOSIGPIPE, &opt, sizeof opt);
#endif
        setsockopt(peer, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<char*>(&opt), sizeof opt);
        lastRead = SDL_GetTicks64();
    }
    void discover(uint64_t now) {
        if (udp == INVALID_SOCKET) return;
        if (!server && peer == INVALID_SOCKET && (!lastQuery || now - lastQuery >= 1000)) {
            lastQuery = now;
            auto query = [&](uint32_t target) {
                auto to = address(target, port);
                sendto(udp, protocol, sizeof(protocol) - 1, 0, reinterpret_cast<sockaddr*>(&to), sizeof to);
                sendto(udp, knockout, sizeof(knockout) - 1, 0, reinterpret_cast<sockaddr*>(&to), sizeof to);
                sendto(udp, timed, sizeof(timed) - 1, 0, reinterpret_cast<sockaddr*>(&to), sizeof to);
                // An old build can answer discovery but cannot play a v3 round.
                if (rooms.empty()) sendto(udp, legacy, sizeof(legacy) - 1, 0, reinterpret_cast<sockaddr*>(&to), sizeof to);
            };
            for (auto net : nets) query(net.ip | ~net.mask);
            if (direct) query(direct);
            std::erase_if(rooms, [now](const Room& r) { return now - r.seen > 3500; });
        }
        for (int i = 0; i < 16; ++i) {
            sockaddr_in from{};
            AddrLen size = sizeof from;
            char data[512];
            int n = recvfrom(udp, data, sizeof data, 0, reinterpret_cast<sockaddr*>(&from), &size);
            if (n <= 0) break;
            if (!local(from)) continue;
            std::string_view b(data, n);
            if (server) {
                if (b != version()) continue;
                const bool lobby = stage.code.empty();
                const std::string ad = std::string(version()) + "\n" + id + "\n" + name + "\n" +
                    (lobby ? "Lobby" : stage.title) + "\n" +
                    (lobby ? "Choosing a level" : paused ? "Paused  /  " + stage.details.substr(0, 106) : stage.details) +
                    "\n" + (challenge ? std::to_string(series.count()) + (series.open() ? "+" : "-") : ready ? "2" : "1");
                sendto(udp, ad.data(), int(ad.size()), 0, reinterpret_cast<sockaddr*>(&from), size);
            } else {
                if (peer != INVALID_SOCKET || from.sin_port != htons(port)) continue;
                const auto version = field(b, 16);
                if (version == legacy) oldVersionAt = now;
                if (version != protocol && version != knockout && version != timed) continue;
                Room room;
                room.royale = version == knockout;
                room.challenge = version == timed;
                room.id = field(b, 32);
                auto host = field(b, 64), title = field(b, 96), details = field(b, 120);
                if (room.id.empty() || host.empty() || title.empty() || details.empty()) continue;
                if (room.challenge) {
                    if (b.size() != 2 || b[0] < '1' || b[0] > '4' || (b[1] != '+' && b[1] != '-')) continue;
                    room.players = b[0]-'0';
                    room.racing = b[1] == '-';
                } else if (b != "1" && b != "2") continue;
                room.host = clean(host, 64); room.title = clean(title, 96); room.details = clean(details, 120);
                room.seen = now;
                room.full = room.challenge ? room.racing || room.players == ChallengeRace::capacity : b == "2";
                char ip[INET_ADDRSTRLEN]{};
                inet_ntop(AF_INET, &from.sin_addr, ip, sizeof ip);
                room.address = ip;
                auto found = std::find_if(rooms.begin(), rooms.end(), [&](const Room& r) { return r.id == room.id; });
                if (found != rooms.end()) {
                    if (room.address != "127.0.0.1" || found->address == room.address) *found = room;
                } else if (rooms.size() < 32) rooms.push_back(room);
            }
        }
    }
    void queue(char type, std::string_view body) {
        append32(outgoing, uint32_t(body.size() + 1));
        outgoing.push_back(type);
        outgoing.append(body);
        lastSend = SDL_GetTicks64();
    }
    // Only pose, ready/finish and replay signals cross the network during normal play.
    // Every gameplay message is scoped to a round so old packets cannot advance a new one.
    void sendPose(const Presence& p, int source = -1) {
        auto coord = [](float x) {
            return uint32_t((std::clamp(std::isfinite(x) ? x : 0.f, -131072.f, 131072.f) + 131072.f) * 16);
        };
        Bytes b;
        append32(b, round);
        append32(b, coord(p.x)); append32(b, coord(p.y));
        append32(b, std::clamp(p.frame, 0, 65535));
        b.push_back(char(p.stage));
        b.push_back(char(p.character));
        b.push_back(char(p.form));
        b.push_back(char(std::clamp(p.height, 1, 255)));
        b.push_back(char(p.left | (p.big << 1) | (p.visible << 2) | (p.paused << 3) | (watching << 4)));
        if (source >= 0) b.push_back(char(source));
        queue(source >= 0 ? 'Z' : 'S', b);
        lastPose = SDL_GetTicks64();
    }
    void raceEvent(char type, int left = 0) {
        const uint64_t now = SDL_GetTicks64();
        if (!royale || finished || !ready || !round || stage.code.empty()) return;
        const int player = server ? 0 : 1;
        if (type == 'Y') {
            if (race.ready & (1 << player)) return;
            if (server) { race.markReady(0, now); changed = true; return; }
        } else {
            if (!race.running(now) || reportedGoal || !race.remaining[player]) return;
            if (type == 'K' && left != race.remaining[player] - 1) return;
            reportedGoal = type == 'G';
            if (server) {
                if (referee.report(race, 0, reportedGoal, left, uint32_t(now - race.start), now)) changed = true;
                return;
            }
            if (type == 'K') race.remaining[1] = uint8_t(left);
        }
        Bytes msg;
        append32(msg, round);
        if (type != 'Y') {
            append32(msg, uint32_t(now - race.start));
            msg.push_back(char(left));
        }
        queue(type, msg);
    }
    void sendStandings(uint64_t now) {
        const auto& game = parent->series;
        Bytes b;
        append32(b, round);
        for (int v : {slot, game.planet, game.difficulty, game.lives, game.timePercent, int(game.start != 0),
                      int(game.complete), int(game.results), game.survivor+1}) b.push_back(char(v));
        append32(b, game.start > now ? uint32_t(game.start - now) : 0);
        for (const auto& p : game.players) {
            b.push_back(char(p.lives));
            b.push_back(char(p.left ? 2 : int(p.ready)));
            append32(b, p.total);
            append32(b, p.split);
            b.push_back(char(p.name.size()));
            b += p.name;
        }
        queue('T', b);
    }
    bool standings(std::string_view b) {
        if (b.size() < 17 || b.size() > 317 || stage.code.empty()) return false;
        const auto next = read32(b), delay = read32(b.substr(13));
        auto byte = [&](int n) { return int(static_cast<uint8_t>(b[n])); };
        ChallengeRace game;
        game.me = byte(4); game.planet = byte(5); game.difficulty = byte(6);
        game.lives = byte(7); game.timePercent = byte(8);
        game.complete = byte(10); game.results = byte(11); game.survivor = byte(12)-1;
        if (!next || game.me < 1 || game.me >= game.capacity || game.planet < 1 || game.planet > game.planets ||
            game.difficulty > 3 || !game.lives || game.lives > 5 || game.timePercent < 50 || game.timePercent > 100 ||
            delay > game.countdownMs || game.survivor >= game.capacity || byte(9)>1 || byte(10)>1 || byte(11)>1) return false;
        if (byte(9)) game.start = round == next && series.start ? series.start : SDL_GetTicks64() + delay;
        b.remove_prefix(17);
        for (auto& p : game.players) {
            if (b.size() < 11 || byte(0) > game.lives || byte(1) > (game.results ? 2 : 1)) return false;
            p.lives = byte(0); p.ready = byte(1) == 1; p.left = byte(1) == 2;
            p.total = read32(b.substr(2)); p.split = read32(b.substr(6));
            const size_t len = byte(10);
            b.remove_prefix(11);
            if (len > 64 || b.size() < len || p.split > p.total || p.total > 259200000) return false;
            if (len) p.name = clean(b.substr(0,len), 64);
            b.remove_prefix(len);
        }
        if (!b.empty() || !game.players[0].present() || !game.players[game.me].present()) return false;
        if (round != next) { poses = {}; clearPresence(); }
        else game.players[game.me].lives = std::min(series.players[game.me].lives, game.players[game.me].lives);
        series = std::move(game);
        round = next;
        return true;
    }
    bool receive(char type, std::string_view body) {
        if (server && !ready) {
            if (type != 'H' || field(body, 16) != version() || field(body, 32) != id) return false;
            cached = field(body, 32);
            if (body.empty() || body.size() > 64) return false;
            other = clean(body, 64);
            if (parent) {
                if (!parent->series.open()) return false;
                parent->series.join(slot, other);
                parent->changed = true;
                round = parent->round;
                changed = true;
            } else resetRound();
            ready = dirty = true;
            message = other + " joined";
            return true;
        }
        if (type == 'P') return ready && body.empty();
        const bool relay = challenge && !server && type == 'Z';
        if (ready && ((relay && body.size() == 22) || (type == 'S' && body.size() == 21 && (!challenge || server)))) {
            if (read32(body) != round) return true;
            auto byte = [&](int i) { return static_cast<uint8_t>(body[i]); };
            const auto x = read32(body.substr(4)), y = read32(body.substr(8)), frame = read32(body.substr(12));
            if (x > 4194304 || y > 4194304 || frame > 65535 || byte(17) >= character::kCount ||
                byte(18) >= int(powerup::Form::Count) || byte(20) > 31) return false;
            if (relay && byte(21) >= series.capacity) return false;
            auto& pose = relay ? poses[byte(21)] : parent ? parent->poses[slot] : remotePose;
            pose = {x / 16.f - 131072.f, y / 16.f - 131072.f, byte(16), byte(17), byte(18), int(frame),
                          byte(19), bool(byte(20) & 1), bool(byte(20) & 2), bool(byte(20) & 4), bool(byte(20) & 8)};
            peerWatching = (byte(20) & 16) && finished == (server ? 2 : 1);
            return true;
        }
        if (challenge && ready && type == 'Q' && body.size() == 4) {
            if (!server) queue('Q', body);
            else if (pingAt && read32(body) == uint32_t(pingAt)) {
                const auto ms = SDL_GetTicks64() - pingAt;
                if (ms <= 100 && (!rtt || ms < rtt)) rtt = uint32_t(ms);
            }
            return true;
        }
        if (parent) {
            if (body.size() != 5 || (type != 'Y' && type != 'K' && type != 'G')) return false;
            if (read32(body) != round) return true;
            auto& game = parent->series;
            auto now = SDL_GetTicks64();
            if (type == 'Y' ? (int(body[4]) == int(game.results) && game.ready(slot, now))
                            : game.report(slot, uint8_t(body[4]), type == 'G', now, rtt))
                parent->changed = true;
            return true;
        }
        if (challenge && type != 'L') return ready && type == 'T' && standings(body);
        if (type == 'A' || type == 'F') {
            if (!ready || body.size() < 4) return false;
            if (!watching || read32(body) != round) return true;
            return receiveMedia(type, body.substr(4));
        }
        if (server) {
            if (royale && (type == 'Y' || type == 'K' || type == 'G')) {
                if (body.size() != (type == 'Y' ? 4u : 9u)) return false;
                if (read32(body) != round || stage.code.empty() || finished) return true;
                const auto now = SDL_GetTicks64();
                if (type == 'Y') {
                    race.markReady(1, now);
                    changed = true;
                } else if (referee.report(race, 1, type == 'G', uint8_t(body[8]), read32(body.substr(4)), now)) {
                    changed = true;
                }
                return true;
            }
            const bool coopFinish = !royale && type == 'D';
            if ((type != 'V' && !coopFinish) || body.size() != 4) return false;
            if (read32(body) != round || stage.code.empty()) return true;
            if (type == 'V' && finished == 3 && !(votes & 2)) {
                votes |= 2;
                changed = true;
            } else if (coopFinish && !(finished & 2)) {
                finished |= 2;
                changed = true;
            }
            return true;
        }
        if (type == 'B') {
            if (body.empty() || body.size() > 64) return false;
            other = clean(body, 64);
            stage = {};
            cached.clear();
            ready = true;
            round = finished = votes = 0;
            clearPresence();
            return true;
        }
        if (type == 'L') {
            if (field(body, 16) != version() || field(body, 32) != id) return false;
            std::string host = field(body, 64), title = field(body, 96), details = field(body, 120), digest = field(body, 32);
            if (title.empty() || host.empty() || details.empty() || digest.empty() || body.size() > kMaxLevelCodeChars) return false;
            if (!body.empty()) {
                if (!body.starts_with("MVR1-") || fingerprint(std::string(body)) != digest) return false;
                // Validate through the existing level-code importer. No remote filename or disk writes.
                auto decoded = decodeLevelCode(body);
                if (!decoded.ok) return false;
                stage.code.assign(body);
                cached = digest;
                ++transfers;
            } else if (cached != digest || stage.code.empty()) return false;
            other = clean(host, 64); stage.title = clean(title, 96); stage.details = clean(details, 120);
            // TCP may split the level and round messages across ticks. Wait
            // for R or T before playing so the new map cannot start on the old vote.
            ready = true;
            round = finished = votes = 0;
            clearPresence();
            message = "Joined " + other;
            return true;
        }
        if (!ready) return false;
        if (type == 'R' && body.size() == (royale ? 15u : 6u)) {
            finished = static_cast<uint8_t>(body[0]);
            votes = static_cast<uint8_t>(body[1]);
            if (finished > 3 || votes > 3 || (finished != 3 && votes)) return false;
            const auto next = read32(body.substr(2));
            if (round != next) clearPresence();
            if (royale) {
                const auto delay = read32(body.substr(11));
                const uint8_t mask = uint8_t(body[6]), a = uint8_t(body[7]), b = uint8_t(body[8]);
                const uint8_t win = uint8_t(body[9]);
                if (!next || mask > 3 || a > Royale::lives || b > Royale::lives || win > 3 ||
                    (finished && finished != 3) || bool(win) != bool(finished) ||
                    uint8_t(body[10]) > 1 || delay > Royale::countdownMs ||
                    (mask != 3 && (delay || win || a != Royale::lives || b != Royale::lives))) return false;
                race.ready = mask;
                race.remaining[0] = a;
                // A simultaneous host report can cross a local death in transit.
                race.remaining[1] = std::min(race.remaining[1], b);
                race.winner = win;
                race.byGoal = body[10] != 0;
                if (mask == 3 && !race.start) race.start = SDL_GetTicks64() + delay;
            }
            round = next;
            if (finished != 3 || (votes & 2)) votePending = false;
            return true;
        }
        return false;
    }
    bool receiveMedia(char type, std::string_view body) {
        if (type == 'A') {
            if (body.empty() || body.size() > 16384 || body.size() % 2) return false;
            if (audio.size() + body.size() > 16384) audio.clear();
            audio.append(body);
            return true;
        }
        if (type != 'F' || body.size() <= 8 || body.size() > maxFrame) return false;
        unsigned w = read32(body), h = read32(body.substr(4));
        if (!w || !h || w > 960 || h > 540) return false;
        latest.pixels.resize(w * h);
        mz_ulong len = w * h * 2;
        if (mz_uncompress(reinterpret_cast<unsigned char*>(latest.pixels.data()), &len,
                          reinterpret_cast<const unsigned char*>(body.data() + 8), body.size() - 8) != MZ_OK ||
            len != w * h * 2) return false;
        latest.w = int(w); latest.h = int(h);
        return true;
    }
    void pumpRoom(uint64_t now) {
        sockaddr_in from{};
        AddrLen len = sizeof from;
        SOCKET fd = accept(listener, reinterpret_cast<sockaddr*>(&from), &len);
        if (fd != INVALID_SOCKET) {
            if (series.open() && local(from) && nonblocking(fd)) {
                for (int i = 1; i < series.capacity; ++i) if (!links[i]) {
                    auto& link = links[i] = std::make_unique<State>();
                    link->parent = this;
                    link->slot = i;
                    link->challenge = link->server = true;
                    link->id = id;
                    link->name = name;
                    link->peer = fd;
                    link->setupPeer();
                    fd = INVALID_SOCKET;
                    break;
                }
            }
            drop(fd);
        }
        // Changes made while reading this tick are broadcast on the next tick
        // to every socket, including guests already visited in this loop.
        const bool broadcast = changed;
        changed = false;
        for (int i = 1; i < series.capacity; ++i) {
            auto& link = links[i];
            if (!link) continue;
            link->changed |= broadcast;
            link->pump();
            if (link->peer == INVALID_SOCKET) {
                if (series.players[i].present()) {
                    series.depart(i, now);
                    poses[i] = {};
                    changed = true;
                }
                link.reset();
            }
        }
        ready = series.count() > 1;
    }
    void pump() {
        const uint64_t now = SDL_GetTicks64();
        discover(now);
        if (server && challenge && !parent) return pumpRoom(now);
        if (server && !parent) {
            sockaddr_in from{};
            AddrLen size = sizeof from;
            SOCKET fd = accept(listener, reinterpret_cast<sockaddr*>(&from), &size);
            if (fd != INVALID_SOCKET) {
                if (peer != INVALID_SOCKET || !local(from) || !nonblocking(fd)) drop(fd);
                else { peer = fd; setupPeer(); }
            }
        }
        if (peer == INVALID_SOCKET) return;
        if (now > lastRead + (ready ? timeout : 5000)) return disconnect("Connection timed out");
        if (dialing) {
#ifdef _WIN32
            fd_set write, fail;
            FD_ZERO(&write); FD_ZERO(&fail);
            FD_SET(peer, &write); FD_SET(peer, &fail);
            timeval zero{};
            if (select(0, nullptr, &write, &fail, &zero) < 0 || FD_ISSET(peer, &fail)) return disconnect("Host unavailable");
            if (!FD_ISSET(peer, &write)) return;
#else
            pollfd fd{peer, POLLOUT, 0};
            const int result = ::poll(&fd, 1, 0);
            if (!result || (result < 0 && errno == EINTR)) return;
            int error = 0;
            socklen_t size = sizeof error;
            if (result < 0 || getsockopt(peer, SOL_SOCKET, SO_ERROR, &error, &size) || error)
                return disconnect("Host unavailable");
#endif
            dialing = false;
            queue('H', std::string(version()) + "\n" + id + "\n" + cached + "\n" + name);
        }
        char chunk[16384];
        for (int i = 0; i < 40; ++i) {
            int n = recv(peer, chunk, sizeof chunk, 0);
            if (n < 0 && pending()) break;
            if (n <= 0) return disconnect("Connection closed");
            incoming.append(chunk, n);
            if (incoming.size() > ((server ? maxFrame + 5 : maxPacket) + 655360)) return disconnect("Message too large");
        }
        size_t pos = 0;
        for (int count = 0; count < 32 && incoming.size() - pos >= 4; ++count) {
            auto p = std::string_view(incoming).substr(pos);
            size_t len = read32(p);
            if (len == 0 || len > (parent ? 160 : server ? maxFrame + 5 : maxPacket)) return disconnect("Invalid packet");
            if (len + 4 > p.size()) break;
            if (!receive(p[4], p.substr(5, len - 1))) return disconnect("Incompatible LAN game");
            lastRead = now;
            pos += len + 4;
        }
        if (pos) incoming.erase(0, pos);
        if (server && royale && referee.settle(race, now)) {
            finished = 3;
            changed = true;
        }
        // Finish partial writes before appending more media. Control updates go first.
        if (ready && !sent) {
            const auto& level = parent ? parent->stage : stage;
            const auto& digest = parent ? parent->key : key;
            if (server && dirty) {
                if (level.code.empty()) {
                    queue('B', name);
                    cached.clear();
                } else {
                    std::string meta = std::string(version()) + "\n" + id + "\n" + name + "\n" + level.title +
                                       "\n" + level.details + "\n" + digest + "\n";
                    if (cached != digest) meta += level.code;
                    queue('L', meta);
                    cached = digest;
                }
                dirty = false;
            }
            if (parent && changed) {
                sendStandings(SDL_GetTicks64());
                changed = false;
            } else if (server && changed) {
                Bytes state{char(finished), char(votes)};
                append32(state, round);
                if (royale) {
                    state.push_back(char(race.ready));
                    state.push_back(char(race.remaining[0]));
                    state.push_back(char(race.remaining[1]));
                    state.push_back(char(race.winner));
                    state.push_back(char(race.byGoal));
                    append32(state, race.countdown(SDL_GetTicks64()));
                }
                queue('R', state);
                changed = false;
            }
            if (!server && (votePending || finishPending)) {
                Bytes r;
                append32(r, round);
                queue(finishPending ? 'D' : 'V', r);
                votePending = finishPending = false;
            }
            if (parent && (!pingAt || now - pingAt >= 1500)) {
                pingAt = now;
                Bytes ping;
                append32(ping, uint32_t(now));
                queue('Q', ping);
            }
            if (!level.code.empty() && round && now - lastPose >= (challenge ? 30u : 15u)) {
                if (parent) {
                    for (int i = 0; i < series.capacity; ++i)
                        if (i != slot && parent->series.players[i].present()) sendPose(parent->poses[i], i);
                } else sendPose(localPose);
            }
            if (now - lastSend >= 1000) queue('P', {});
        }
        while (sent < outgoing.size()) {
            int n = send(peer, outgoing.data() + sent, int(outgoing.size() - sent), sendFlags);
            if (n < 0 && pending()) return;
            if (n <= 0) return disconnect("Connection closed");
            sent += n;
        }
        outgoing.clear();
        sent = 0;
    }
};

Session::Session(bool loopback)
    : loopbackOnly(loopback || SDL_getenv("MVR_LAN_LOOPBACK_ONLY") != nullptr), s(std::make_unique<State>()) {}
Session::~Session() = default;
void Session::close() { s = std::make_unique<State>(); }
bool Session::host(std::string name, bool royale) {
    close();
    s->start(loopbackOnly);
    s->listener = openSocket(SOCK_STREAM, port, loopbackOnly);
    s->udp = openSocket(SOCK_DGRAM, port, loopbackOnly);
    if (s->udp == INVALID_SOCKET || s->listener == INVALID_SOCKET || listen(s->listener, ChallengeRace::capacity)) {
        close();
        s->message = "Cannot open LAN port 41761";
        return false;
    }
    s->server = true;
    s->royale = royale;
    s->name = clean(name, 64);
    s->id = std::to_string(std::random_device{}()) + std::to_string(std::random_device{}());
    s->message = "Hosting enabled";
    return true;
}
bool Session::hostChallenge(std::string name, int difficulty, int lives, int timePercent) {
    if (difficulty < 0 || difficulty > 3 || lives < 1 || lives > 5 || timePercent < 50 || timePercent > 100) return false;
    if (!host(std::move(name))) return false;
    s->challenge = true;
    s->series.difficulty = difficulty;
    s->series.lives = lives;
    s->series.timePercent = timePercent;
    s->series.join(0, s->name);
    return true;
}
bool Session::challenge() const { return s->challenge; }
const ChallengeRace& Session::series() const { return s->series; }
Presence Session::runnerPose(int i) const {
    if (i < 0 || i >= s->series.capacity) return {};
    const auto& p = s->series.players[i];
    return p.present() && p.lives && !p.split ? s->poses[i] : Presence{};
}
void Session::challengeReady() {
    if (!challenge() || !playing()) return;
    if (hosting()) {
        if (s->series.ready(0, SDL_GetTicks64())) s->changed = true;
    } else if (!s->series.players[s->series.me].ready && (!s->series.start || s->series.results)) {
        Bytes b; append32(b, s->round); b.push_back(char(s->series.results));
        s->queue('Y', b);
    }
}
void Session::challengeReport(int lives, bool goal) {
    auto& game = s->series;
    auto& me = game.players[game.me];
    const auto now = SDL_GetTicks64();
    if (!challenge() || !playing() || !game.running(now) || s->reportedGoal || !me.lives ||
        (goal ? lives != me.lives : lives != me.lives - 1)) return;
    if (hosting()) {
        if (game.report(0, lives, goal, now)) s->changed = true;
    } else {
        Bytes b; append32(b, s->round); b.push_back(char(lives));
        s->queue(goal ? 'G' : 'K', b);
        me.lives = lives;
    }
    s->reportedGoal = goal;
}
void Session::challengeAdvance(Stage stage, bool replay) {
    if (!challenge() || !hosting()) return;
    auto& game = s->series;
    if (replay ? !game.results || !game.allReady() : (!game.complete || game.results)) return;
    game.prepare(replay);
    publish(std::move(stage));
}
bool Session::browse() {
    if (s->server) return false;
    s->start(loopbackOnly);
    if (s->udp == INVALID_SOCKET) s->udp = openSocket(SOCK_DGRAM, 0, loopbackOnly);
    if (s->udp == INVALID_SOCKET) { s->message = "LAN discovery unavailable"; return false; }
    s->lastQuery = 0;
    return true;
}
bool Session::findAddress(const std::string& ip) {
    if (!browse() || joining()) return false;
    sockaddr_in target = address(0, port);
    if (inet_pton(AF_INET, ip.c_str(), &target.sin_addr) != 1 || !s->local(target)) return false;
    s->direct = ntohl(target.sin_addr.s_addr);
    s->lastQuery = 0;
    return true;
}

std::string Session::localAddresses() const {
    std::string result;
    for (auto net : s->nets) {
        if (net.ip == INADDR_LOOPBACK) continue;
        auto addr = address(net.ip, 0);
        char ip[INET_ADDRSTRLEN]{};
        if (!inet_ntop(AF_INET, &addr.sin_addr, ip, sizeof ip)) continue;
        if (!result.empty()) result += "  /  ";
        result += ip;
    }
    return result;
}
bool Session::oldVersionSeen() const { return s->oldVersionAt && SDL_GetTicks64() - s->oldVersionAt < 4000; }

bool Session::join(const Room& room, std::string name) {
    if (s->server || room.full || s->peer != INVALID_SOCKET || room.id.empty() || room.id.size() > 32) return false;
    s->start(loopbackOnly);
    sockaddr_in remote = address(0, port);
    if (inet_pton(AF_INET, room.address.c_str(), &remote.sin_addr) != 1 || !s->local(remote)) return false;
    s->peer = openSocket(SOCK_STREAM, 0, loopbackOnly);
    if (s->peer == INVALID_SOCKET) return false;
    s->setupPeer();
    if (connect(s->peer, reinterpret_cast<sockaddr*>(&remote), sizeof remote) && !pending()) {
        s->disconnect("Connection failed");
        return false;
    }
    s->royale = room.royale;
    s->challenge = room.challenge;
    s->series = {};
    s->poses = {};
    s->id = room.id;
    s->name = clean(name, 64);
    s->round = 0;
    s->dialing = true;
    s->message = "Joining " + room.host;
    return true;
}
void Session::kick() { s->disconnect("Disconnected"); }
void Session::publish(Stage stage) {
    if (!s->server || !stage.code.starts_with("MVR1-") || stage.code.size() > kMaxLevelCodeChars) return;
    stage.title = clean(stage.title, 96);
    stage.details = clean(stage.details, 120);
    s->stage = std::move(stage);
    s->resetRound();
    s->key = fingerprint(s->stage.code);
    if (challenge()) {
        s->poses = {};
        for (auto& link : s->links) if (link) {
            link->round = s->round;
            link->dirty = link->changed = true;
        }
    }
    s->dirty = true;
    pause(false);
}
void Session::lobby() {
    if (!s->server || s->stage.code.empty()) return;
    s->stage = {};
    s->key.clear();
    s->dirty = true;
    s->resetRound();
}
void Session::pause(bool paused) { s->paused = paused; }
void Session::updatePresence(Presence pose, bool watching) {
    s->localPose = pose;
    if (s->challenge) s->poses[s->series.me] = pose;
    s->watching = watching && playing() && s->finished == (hosting() ? 1 : 2);
    if (!s->watching) { s->audio.clear(); s->latest.w = 0; }
}
Presence Session::peerPose() const { return s->remotePose; }
uint32_t Session::round() const { return s->round; }
bool Session::royale() const { return s->royale; }
const Royale& Session::race() const { return s->race; }
void Session::readyToRace() { s->raceEvent('Y'); }
void Session::loseLife(int remaining) { s->raceEvent('K', remaining); }
void Session::finish() {
    if (!playing()) return;
    if (s->royale) { s->raceEvent('G'); return; }
    if (hosting()) {
        if (!(s->finished & 1)) { s->finished |= 1; s->changed = true; }
    } else if (!(s->finished & 2)) s->finishPending = true;
}
void Session::restart() { if (replayReady()) s->resetRound(); }
bool Session::streaming() const { return playing() && s->peerWatching && s->finished == (hosting() ? 2 : 1); }
bool Session::watching() const { return s->watching; }
uint8_t Session::finished() const { return s->finished; }
uint8_t Session::votes() const { return s->votes; }
void Session::replay() {
    if (!playing() || s->finished != 3) return;
    if (s->server) {
        s->votes |= 1;
        s->changed = true;
    } else if (!(s->votes & 2)) s->votePending = true;
}
bool Session::replayReady() const { return s->server && playing() && s->finished == 3 && s->votes == 3; }
void Session::poll() { s->pump(); }
bool Session::wantsFrame() const {
    return streaming() && !s->dirty && s->outgoing.empty() &&
           SDL_GetTicks64() - s->lastFrame >= 29;
}
void Session::sendFrame(const Frame& frame) {
    if (!wantsFrame() || frame.w <= 0 || frame.w > 960 || frame.h <= 0 || frame.h > 540 ||
        frame.pixels.size() != size_t(frame.w * frame.h)) return;
    Bytes b;
    append32(b, frame.w); append32(b, frame.h);
    mz_ulong len = mz_compressBound(frame.pixels.size() * 2);
    b.resize(len + 8);
    if (mz_compress2(reinterpret_cast<unsigned char*>(b.data() + 8), &len,
                     reinterpret_cast<const unsigned char*>(frame.pixels.data()), frame.pixels.size() * 2, 1) == MZ_OK &&
        len + 8 <= maxFrame) {
        b.resize(len + 8);
        Bytes stamp;
        append32(stamp, s->round);
        s->queue('F', stamp + b);
        s->lastFrame = SDL_GetTicks64();
    }
}
bool Session::takeFrame(Frame& frame) {
    if (!s->latest.w) return false;
    std::swap(frame, s->latest);
    s->latest.w = 0;
    return true;
}
void Session::sendAudio(std::string_view pcm) {
    // If TCP is already behind, drop this chunk instead of building a playback backlog.
    if (streaming() && !s->sent && s->outgoing.size() <= maxFrame + 9 &&
        !pcm.empty() && pcm.size() <= 16384 && !(pcm.size() % 2)) {
        Bytes packet;
        append32(packet, s->round);
        packet.append(pcm);
        s->queue('A', packet);
    }
}
std::string Session::takeAudio() {
    std::string pcm;
    pcm.swap(s->audio);
    return pcm;
}
bool Session::hosting() const { return s->server; }
bool Session::connected() const { return s->ready; }
bool Session::joining() const { return !s->server && s->peer != INVALID_SOCKET; }
bool Session::playing() const { return (s->ready || (s->challenge && s->server)) && !s->stage.code.empty() && s->round != 0; }
const std::vector<Room>& Session::rooms() const { return s->rooms; }
const std::string& Session::peerName() const { return s->other; }
const std::string& Session::status() const { return s->message; }
const Stage& Session::stage() const { return s->stage; }
uint64_t Session::downloads() const { return s->transfers; }

} // namespace mvr::lan
#endif
