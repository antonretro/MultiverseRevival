// One process per player. tests/room_clients.py coordinates the real local HTTP server.
#include "game/net/Rematch.h"
#include "game/net/FriendRoom.h"
#define SDL_MAIN_HANDLED
#include "game/net/LocalCoop.h"
#include "game/levels/ClearReplay.h"
#include <SDL_image.h>
#include <chrono>
#include <iostream>
#include <thread>
#include <cstdlib>
using namespace mvr;
using namespace std::chrono_literals;

int main(int argc,char** argv) {
    if(argc!=4 && argc!=5) return 2;
    // One participant abstaining must never count as a unanimous restart.
    Rematch timeout;
    for (int i=1;i<=3600;++i) {
        auto result=timeout.advance({1,0,0,0},2);
        if (result!=(i==3600 ? Rematch::Expired : Rematch::Waiting)) return 16;
    }
    int count=std::atoi(argv[2]);
    const std::string digest(64,'a');
    SDL_SetMainReady();
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    auto* window=SDL_CreateWindow("Co-op test",0,0,416,240,SDL_WINDOW_HIDDEN);
    auto* renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_SOFTWARE|SDL_RENDERER_TARGETTEXTURE);
    if(!renderer || !std::getenv("MVR_ROOM_DATA")) return 10;
    LevelViewer world(renderer,{std::getenv("MVR_ROOM_DATA")},true);
    world.newLevel("Shared world");
    world.startPlaytest(100,208);
    LocalCoop team;
    team.start(world,count);
    FriendRoom room;
    if(std::string(argv[3])=="host") room.host(argv[1],count,"Test/1",digest);
    else room.join(argv[1],argv[3]);
    bool printed=false;
    int picks=0;
    FriendRoom::View v;
    auto end=std::chrono::steady_clock::now()+45s;
    for(;;) {
        v=room.view();
        if(!v.error.empty()) { std::cerr<<v.error<<std::endl;return 3; }
        if(!printed && !v.code.empty()) { std::cout<<v.code<<std::endl; printed=true; }
        if(v.linked) {
            if(v.size!=count || v.level!="Test/1" || v.digest!=digest) return 4;
            if(picks==0) room.choose(digest,"Guest"+std::to_string(v.slot),0,false);
            if(picks==3) room.choose(digest,"Guest"+std::to_string(v.slot),v.slot==0?1:v.slot==1?0:FriendRoom::defaults[v.slot],true);
            ++picks;
        }
        if(v.running) break;
        if(std::chrono::steady_clock::now()>end) return 5;
        std::this_thread::sleep_for(10ms);
    }
    for(int i=0;i<count;++i)
        if(v.platforms[i]!=localPlatform() || !v.ready[i] || v.names[i]!="Guest"+std::to_string(i) ||
           v.characters[i]!=(i==0?1:i==1?0:FriendRoom::defaults[i])) return 6;
    team.choose(v.characters);
    FriendRoom::Frame frame{};
    unsigned hash=0;
    bool rescued=false;
    for(int i=0;i<240;) {
        const uint16_t local=(i<50?2:0) | (i>10 && i<20?32:0) | (i>=80 && i<94 && v.slot==count-1?256:0);
        if(room.step(local,frame,team.check(world))) {
            std::array<PlayerInput,4> inputs{};
            std::array<bool,4> bubbles{};
            for(int j=0;j<count;++j) {
                inputs[j]=inputFromMask(uint8_t(frame[j]));
                bubbles[j]=(frame[j]&256)!=0;
                hash=hash*31+frame[j];
            }
            if(team.advance(world,inputs,bubbles)!=LocalCoop::Playing) return 7;
            if(team.bubbled(count-1)) rescued=true;
            hash=hash*31+team.check(world);
            if(i%50==0) {team.render(world);team.draw(world,renderer);}
            ++i;
        }
        if(auto s=room.view();!s.error.empty()){ std::cerr<<s.error<<std::endl;return 8; }
        std::this_thread::sleep_for(6ms);
    }
    if(!rescued || team.inBubble()!=-1 || world.playerX()<=100) return 11;
    if (argc==5) {
        // End one peer deliberately during an active game, then require a
        // bounded error from the other peer instead of waiting indefinitely.
        if (std::atoi(argv[4])==v.slot) {
            std::cout<<"DROP "<<v.slot<<std::endl;
            return 0;
        }
        auto deadline=std::chrono::steady_clock::now()+18s;
        while (std::chrono::steady_clock::now()<deadline) {
            room.step(0,frame,team.check(world));
            auto reason=room.view().error;
            if (!reason.empty()) {
                std::cout<<"RECOVER "<<reason<<std::endl;
                return 0;
            }
            std::this_thread::sleep_for(10ms);
        }
        return 17;
    }
    Rematch vote;
    for (;;) {
        if (vote.ticks >= unsigned(12 + v.slot*4)) vote.submitted = true;
        if (room.step(vote.input(false),frame,team.check(world))) {
            const auto status = vote.advance(frame,count);
            if (status == Rematch::Expired || (vote.drain && vote.ticks <= unsigned(12+(count-1)*4))) return 12;
            if (status == Rematch::Restart) break;
        }
        if (!room.view().error.empty()) return 13;
        std::this_thread::sleep_for(3ms);
    }
    world.newLevel("Shared world");
    world.startPlaytest(100,208);
    team.start(world,count);
    team.choose(v.characters);
    for (int i=0;i<30;) {
        if (room.step(0,frame,team.check(world))) {
            if (frame != FriendRoom::Frame{}) return 14;
            hash=hash*31+team.check(world);
            ++i;
        }
        if (!room.view().error.empty()) return 15;
        std::this_thread::sleep_for(3ms);
    }
    std::cout<<"PASS "<<v.slot<<" "<<hash<<std::endl;
    std::this_thread::sleep_for(500ms);
}
