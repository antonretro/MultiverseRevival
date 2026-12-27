// A minimal physics peer for mixed Windows / Android checks. No assets or save data.
#include "game/net/FriendRoom.h"
#include "game/packs/PackCrypto.h"
#include "game/net/CharacterPicker.h"
#include "game/player/Character.h"
#include "game/levels/ClearReplay.h"
#include <algorithm>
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
    if(argc!=4 && argc!=5) return 2;
    const int count=std::atoi(argv[2]);
    if(count<2 || count>4) return 2;
    FriendRoom room;
    std::string digest(64,'b');
    const bool lan=std::string(argv[1])=="loopback";
    const bool watch=std::string(argv[3])=="watch";
    const std::string trouble=lan && argc==5?argv[4]:"";
    const bool transfer=trouble=="transfer" || trouble=="installed" || trouble=="stale" || trouble=="corrupt";
    std::vector<uint8_t> stage;
    if(transfer) {
        stage.resize(512*1024+37); // binary, multiple sends and a partial final chunk
        for(size_t i=0;i<stage.size();++i) stage[i]=uint8_t(i);
        packs::Sha256 sha;
        sha.update(stage.data(),stage.size());
        digest=sha.hex();
        if(trouble=="corrupt") stage.back()^=1;
    }
    if(lan && std::string(argv[3])=="host")
        room.hostLan(count,"Motion",digest,"Tester",true,stage,FriendRoom::classicPhysics);
    else if(lan) room.findLan(watch,true);
    else if(std::string(argv[3])=="host") room.host(argv[1],count,"Motion",digest);
    else room.join(argv[1],argv[3]);
    auto deadline=std::chrono::steady_clock::now()+65s;
    bool printed=false;
    const std::vector<int> roster{0,1,3,2};
    const int expected[]={1,0,2,3};
    auto name=[](int i){return "Peer"+std::to_string(i+1);};
    enum { Initial, Waiting, Changed, Locked } phase=Initial;
    int hero=0;
    FriendRoom::View v;
    for(;;) {
        v=room.view();
        if(v.found) {
            if(v.hosts[0].name!="Tester" || v.hosts[0].level!="Motion") {std::cerr<<"Wrong host card"<<std::endl;return 10;}
            if(v.hosts[0].sharesStage!=transfer) return 11;
            room.acceptLan(0,trouble=="installed"?digest:trouble=="stale"?std::string(64,'c'):"");
        }
        if(!v.error.empty()) {std::cerr<<v.error<<std::endl;return 3;}
        if(!printed && !v.code.empty()) {std::cout<<v.code<<std::endl;printed=true;}
        if(v.linked) {
            if(v.digest!=digest || v.level!="Motion" || v.size!=count) return 4;
            const bool needs=transfer && (watch || v.slot!=0) && trouble!="installed";
            if(bool(v.stage)!=needs || (needs && (*v.stage!=stage || v.stageFlags!=FriendRoom::classicPhysics))) return 12;
            const int me=v.slot;
            auto publish=[&](bool ready){room.choose(digest,name(me),hero,ready);};
            bool joined=true, matched=true, guestsReady=true;
            for(int i=0;i<count;++i) {
                joined &= v.names[i]==name(i);
                matched &= v.characters[i]==expected[i];
                if(i) guestsReady &= v.ready[i];
            }
            if(v.running) {
                if(v.watching!=watch || (!watch && phase!=Locked) || !joined || !matched || !guestsReady || !v.ready[0]) return 8;
                break;
            }
            if(watch) {
                if(phase==Initial) {
                    room.ready(digest);
                    std::cout<<"WATCHING"<<std::endl;
                    phase=Waiting;
                }
                if(std::chrono::steady_clock::now()>deadline) return 5;
                std::this_thread::sleep_for(15ms);
                continue;
            }
            // The host changes first, then waits for all guests to confirm.
            if(phase==Initial) {
                hero=FriendRoom::defaults[me];
                publish(false);
                phase=Waiting;
            } else if(phase==Waiting && joined && (!me || v.characters[0]==expected[0])) {
                characterInput(roster,hero,v.ready[me],me%2?-1:1,false,[](int){return true;},publish);
                if(hero!=expected[me]) return 9;
                phase=Changed;
            } else if(phase==Changed && joined && matched && (me || guestsReady)) {
                characterInput(roster,hero,v.ready[me],0,true,[](int){return true;},publish);
                phase=Locked;
            }
        }
        if(std::chrono::steady_clock::now()>deadline) return 5;
        std::this_thread::sleep_for(15ms);
    }
    std::array<Player,4> players;
    for(int i=0;i<count;++i) {
        std::cout<<"P"<<i+1<<" "<<platformLabel(v.platforms[i])<<" "
                 <<character::kNames[FriendRoom::defaults[i]]<<" -> "
                 <<character::kNames[v.characters[i]]<<" ready"<<std::endl;
        players[i].spawn(48.f+i*24,208);
    }
    uint32_t hash=2166136261u;
    int jumps=0;
    // "hiccup": everybody freezes for 200 ms once, the guest a second time. "slow": the host runs at 45 FPS.
    // The guests' controls must not stay late in either case.
    const bool hiccup=trouble=="hiccup" || trouble=="slow", slowHost=trouble=="slow" && !v.slot && !watch;
    const int ticks=hiccup?1000:360;
    unsigned worst=0;
    for(int t=0,nap=0;t<ticks;) {
        if(trouble=="hiccup" && !watch && ((t==300 && nap==0) || (t==600 && nap==1 && v.slot))) { ++nap; std::this_thread::sleep_for(200ms); }
        if(t>300) worst=std::max(worst,room.inputDelay());
        FriendRoom::Frame controls{};
        uint16_t mask=(t<190?2:1) | ((t+v.slot*13)%72<9?32:0) | (t<90?16:0);
        if(room.step(watch?511:mask,controls,hash)) {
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
        std::this_thread::sleep_for(slowHost?22ms:16ms);
    }
    if(!jumps) return 7;
    if(hiccup && !watch) {
        std::cerr<<"slot "<<v.slot<<" delay "<<worst<<" -> "<<room.inputDelay()<<std::endl;
        if(room.inputDelay()>4 || worst>8) return 11;
    }
    std::cout<<"PASS "<<(watch?-1:v.slot)<<" "<<hash<<std::endl;
    std::this_thread::sleep_for(1s);
}
