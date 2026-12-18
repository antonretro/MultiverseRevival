#ifdef _WIN32
#include <winsock2.h>
using AddressLength = int;
#else
#include <arpa/inet.h>
#include <sys/select.h>
#include <unistd.h>
using SOCKET = int;
using AddressLength = socklen_t;
constexpr int INVALID_SOCKET = -1;
#define closesocket close
#endif
#include <cstdio>
#include <cstdlib>
#include "game/net/PeerInputs.h"
#include "game/net/PeerHello.h"

using namespace mvr;
#define REQUIRE(x) do { if (!(x)) { std::fprintf(stderr, "Failed at line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

struct Endpoint {
    SOCKET fd = socket(AF_INET, SOCK_DGRAM, 0);
    sockaddr_in addr{};
    Endpoint() {
        REQUIRE(fd != INVALID_SOCKET);
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        AddressLength len = sizeof(addr);
        REQUIRE(bind(fd, reinterpret_cast<sockaddr*>(&addr), len) == 0);
        REQUIRE(getsockname(fd, reinterpret_cast<sockaddr*>(&addr), &len) == 0);
    }
    ~Endpoint() { closesocket(fd); }
    void deliver(Endpoint& to, PeerInputs& receiver, const PeerInputs::Packet& p) {
        REQUIRE(sendto(fd, reinterpret_cast<const char*>(p.data()), int(p.size()), 0,
                       reinterpret_cast<const sockaddr*>(&to.addr), sizeof(addr)) == int(p.size()));
        fd_set fds;
        FD_ZERO(&fds);
        FD_SET(to.fd, &fds);
        timeval timeout{1, 0};
        REQUIRE(select(int(to.fd + 1), &fds, nullptr, nullptr, &timeout) == 1);
        uint8_t bytes[64]{};
        int n = recv(to.fd, reinterpret_cast<char*>(bytes), sizeof(bytes), 0);
        REQUIRE(n > 0 && receiver.receive(bytes, n));
    }
};

static PlayerInput controls(int slot, int frame) {
    PlayerInput in;
    in.right = slot == 0 && frame < 90;
    in.left = slot == 1 && frame < 80;
    in.jump = frame % 60 < 9;
    in.spin = slot == 1 && frame == 105;
    return in;
}

static void play() {
    Endpoint sockets[2];
    PeerInputs peers[] = {{false, 213, 987}, {true, 213, 987}};
    auto packet = peers[0].packet();
    REQUIRE(!peers[0].receive(packet.data(), packet.size()));
    REQUIRE(!peers[1].receive(packet.data(), packet.size()-1));
    for (unsigned offset : {0, 2, 6, 10, 14, 18}) {
        auto bad = packet;
        bad[offset] ^= 255;
        REQUIRE(!peers[1].receive(bad.data(), bad.size()));
    }
    Player worlds[2][2];
    for (auto& world : worlds) {
        world[0].spawn(48, 208);
        world[1].spawn(224, 208);
    }
    int queued[2]{}, played[2]{};
    PeerInputs::Packet delayed[2]{};
    constexpr int frames = 360;
    for (int t = 0; t < 600 && (played[0] < frames || played[1] < frames); ++t) {
        for (int s : {0, 1}) {
            if (queued[s] < frames && peers[s].queue(controls(s, queued[s]),queued[s]%11==s)) ++queued[s];
            const auto p = peers[s].packet();
            if ((t+s)%13 == 0) delayed[s] = p;
            if ((t+s)%5 == 0 || (t >= 70 && t < 92)) continue;
            auto send = [&](const auto& msg) { sockets[s].deliver(sockets[1-s], peers[1-s], msg); };
            send(p);
            if ((t+s)%13 == 3 && t >= 3) send(delayed[s]);
            if (t%17 == 0) send(p);
        }
        for (int s : {0, 1}) {
            std::array<PlayerInput, 2> inputs;
            std::array<bool,2> bubbles{};
            while (peers[s].next(inputs,bubbles)) {
                for (int i : {0, 1}) {
                    REQUIRE(bubbles[i]==(played[s]%11==i));
                    const auto expected = controls(i, played[s]);
                    REQUIRE(inputMask(inputs[i]) == inputMask(expected) && inputs[i].spin == expected.spin);
                    worlds[s][i].tick(inputs[i], [](int, int y) {
                        return y >= 13 ? TileCollision::Solid : TileCollision::None;
                    }, 0.33f);
                }
                ++played[s];
            }
        }
    }
    REQUIRE(played[0] == frames && played[1] == frames);
    REQUIRE(worlds[0][0].x() > 48 && worlds[0][1].x() < 224);
    for (int i : {0, 1}) {
        const Player& a = worlds[0][i];
        const Player& b = worlds[1][i];
        REQUIRE(a.x() == b.x() && a.y() == b.y() && a.vx() == b.vx() && a.vy() == b.vy());
    }
    std::puts("PASS: 360 ticks, two loopback UDP peers, identical inputs and final player motion after loss, duplicates and reordering");
}

int main() {
    PeerHello host{0,0x01020304,55,{1},{2},{3},PeerPlatform::Windows};
    auto guest=host;
    guest.slot=1;
    guest.device=PeerPlatform::Android;
    auto wire=guest.packet();
    PeerPlatform remote{};
    REQUIRE(wire[3]==4 && wire[6]==1);
    REQUIRE(host.check(wire.data(),wire.size(),remote)==PeerHello::Ready && remote==PeerPlatform::Android);
    REQUIRE(guest.check(host.packet().data(),wire.size(),remote)==PeerHello::Ready && remote==PeerPlatform::Windows);
    REQUIRE(host.check(wire.data(),wire.size()-1,remote)==PeerHello::BadProtocol && remote==PeerPlatform::Unknown);
    REQUIRE(guest.check(wire.data(),wire.size(),remote)==PeerHello::BadProtocol);
    for (unsigned i=0;i<wire.size();++i) {
        wire[i]^=128;
        REQUIRE(host.check(wire.data(),wire.size(),remote)!=PeerHello::Ready);
        wire[i]^=128;
    }
#ifdef _WIN32
    WSADATA data{};
    REQUIRE(WSAStartup(MAKEWORD(2, 2), &data) == 0);
#endif
    play();
#ifdef _WIN32
    WSACleanup();
#endif
}
