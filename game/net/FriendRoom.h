#pragma once
#include "game/net/PeerHello.h"
#include <memory>
#include <string>

namespace mvr {

// All gameplay calls are on the simulation thread. ICE and HTTPS run on a worker.
class FriendRoom {
public:
    struct State;
    struct View {
        std::string code, level, digest, error, status;
        int size=0, slot=0, connected=0;
        std::array<PeerPlatform,4> platforms{};
        bool linked=false, running=false;
    };
    using Frame=std::array<uint16_t,4>;
    FriendRoom();
    ~FriendRoom();
    FriendRoom(const FriendRoom&)=delete;
    void host(std::string url,int size,std::string label,std::string digest);
    void join(std::string url,std::string code);
    View view();
    void ready(const std::string& digest);
    // Enqueue at most one input per tick and return a complete ordered frame when available.
    bool step(uint16_t buttons, Frame& frame, uint32_t check=0);
private:
    std::shared_ptr<State> state;
};
} // namespace mvr
#ifndef MVR_FRIEND_ROOMS
namespace mvr {
inline FriendRoom::FriendRoom()=default;
inline FriendRoom::~FriendRoom()=default;
inline void FriendRoom::host(std::string,int,std::string,std::string) {}
inline void FriendRoom::join(std::string,std::string) {}
inline FriendRoom::View FriendRoom::view() {
    View v; v.error="This build does not include WebRTC."; return v;
}
inline void FriendRoom::ready(const std::string&) {}
inline bool FriendRoom::step(uint16_t,Frame&,uint32_t) { return false; }
}
#endif
