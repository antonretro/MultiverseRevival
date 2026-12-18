// A minimal physics peer for mixed Windows / Android checks. No assets or save data.
#include "game/net/FriendRoom.h"
#include "game/levels/ClearReplay.h"
#include <chrono>
#include <iostream>
#include <thread>
#include <cstdlib>
#ifdef MVR_ROOM_STANDALONE
#include "engine/net/HttpWire.h"
namespace mvr::net {
// The adb native executable has no Java VM. Use the engine's socket client only for localhost.
HttpResponse httpRequest(const std::string& method,const std::string& url,const std::string& body,
                         const std::vector<std::pair<std::string,std::string>>& headers,int timeout) {
    if(!url.starts_with("http://127.0.0.1:")) return {};
    return httpRequestSockets(method,url,body,headers,timeout);
}
}
#endif

using namespace mvr;
using namespace std::chrono_literals;
int main(int argc,char** argv) {
    if(argc!=4) return 2;
    const int count=std::atoi(argv[2]);
    if(count<2 || count>4) return 2;
    FriendRoom room;
    const std::string digest(64,'b');
    if(std::string(argv[3])=="host") room.host(argv[1],count,"Motion",digest);
    else room.join(argv[1],argv[3]);
    auto deadline=std::chrono::steady_clock::now()+65s;
    bool printed=false;
    FriendRoom::View v;
    for(;;) {
        v=room.view();
        if(!v.error.empty()) {std::cerr<<v.error<<std::endl;return 3;}
        if(!printed && !v.code.empty()) {std::cout<<v.code<<std::endl;printed=true;}
        if(v.linked) {
            if(v.digest!=digest || v.level!="Motion" || v.size!=count) return 4;
            room.ready(digest);
        }
        if(v.running) break;
        if(std::chrono::steady_clock::now()>deadline) return 5;
        std::this_thread::sleep_for(15ms);
    }
    std::array<Player,4> players;
    for(int i=0;i<count;++i) {
        std::cout<<"P"<<i+1<<" "<<platformLabel(v.platforms[i])<<std::endl;
        players[i].spawn(48.f+i*24,208);
    }
    uint32_t hash=2166136261u;
    int jumps=0;
    for(int t=0;t<360;) {
        FriendRoom::Frame controls{};
        uint16_t mask=(t<190?2:1) | ((t+v.slot*13)%72<9?32:0) | (t<90?16:0);
        if(room.step(mask,controls,hash)) {
            for(int i=0;i<count;++i) {
                auto& p=players[i];
                p.tick(inputFromMask(uint8_t(controls[i])),[](int,int y){
                    return y>=13?TileCollision::Solid:TileCollision::None;
                },.33f);
                if(p.y()<205) ++jumps;
                for(int x:{int(std::lround(p.x()*16)),int(std::lround(p.y()*16)),int(controls[i])})
                    hash=(hash^uint32_t(x))*16777619u;
            }
            ++t;
        }
        auto state=room.view();
        if(!state.error.empty()) {std::cerr<<state.error<<std::endl;return 6;}
        std::this_thread::sleep_for(16ms);
    }
    if(!jumps) return 7;
    std::cout<<"PASS "<<v.slot<<" "<<hash<<std::endl;
    std::this_thread::sleep_for(1s);
}
