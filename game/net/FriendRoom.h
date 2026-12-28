#pragma once
#include "game/net/PeerHello.h"
#include "game/net/LanRace.h"
#include <memory>
#include <string>
#include <vector>

namespace mvr {

// All gameplay calls are on the simulation thread. ICE and HTTPS run on a worker.
class FriendRoom {
public:
    struct State;
    static constexpr std::array<int,4> defaults{0,1,3,2};
    struct View {
        std::string code, level, digest, error, status;
        int size=0, slot=0, connected=0;
        std::array<PeerPlatform,4> platforms{};
        std::array<int,4> characters=defaults;
        std::array<std::string,4> names{};
        std::array<bool,4> ready{};
        bool linked=false, running=false;
        LanMode mode=LanMode::Coop;
        bool lan=false, watching=false, found=false;
        // Only a missing LAN stage is supplied in memory. No peer supplies a filename.
        std::shared_ptr<const std::vector<uint8_t>> stage;
        unsigned stageFlags=0;
        struct LanHost { uint32_t ip; std::string name, level; bool sharesStage=false; LanMode mode=LanMode::Coop; };
        std::vector<LanHost> hosts;  // open rooms on this network; found = there is at least one
    };
    static constexpr unsigned legacyAbilities=1, classicPhysics=2;  // path-dependent rules, never a path
    static constexpr size_t maxLanStage=16u<<20;  // same limit as a shared level code
    static constexpr uint16_t departed=512;  // race host only, outside the client button mask
    using Frame=std::array<uint16_t,4>;
    FriendRoom();
    ~FriendRoom();
    FriendRoom(const FriendRoom&)=delete;
    void host(std::string url,int size,std::string label,std::string digest);
    void join(std::string url,std::string code);
    void hostLan(int size,std::string label,std::string digest,std::string name,bool loopback=false,
                 std::vector<uint8_t> stage={},unsigned stageFlags=0,LanMode mode=LanMode::Coop);
    void findLan(bool watch,bool loopback=false);
    void acceptLan(int which=0,std::string installedDigest={});  // joins hosts[which]
    View view();
    void ready(const std::string& digest);
    void choose(const std::string& digest,const std::string& name,int hero,bool ready);
    // Enqueue at most one input per tick and return a complete ordered frame when available.
    bool step(uint16_t buttons, Frame& frame, uint32_t check=0);
    unsigned inputDelay() const;  // ticks between a button press and its frame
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
inline void FriendRoom::hostLan(int,std::string,std::string,std::string,bool,std::vector<uint8_t>,unsigned,LanMode) {}
inline void FriendRoom::findLan(bool,bool) {}
inline void FriendRoom::acceptLan(int,std::string) {}
inline FriendRoom::View FriendRoom::view() {
    View v; v.error="This build does not include WebRTC."; return v;
}
inline void FriendRoom::ready(const std::string&) {}
inline void FriendRoom::choose(const std::string&,const std::string&,int,bool) {}
inline bool FriendRoom::step(uint16_t,Frame&,uint32_t) { return false; }
inline unsigned FriendRoom::inputDelay() const { return 0; }
}
#endif
