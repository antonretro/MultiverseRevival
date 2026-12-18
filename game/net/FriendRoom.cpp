// Console builders enumerate every game .cpp. They use the offline stubs in the header.
#ifdef MVR_FRIEND_ROOMS
#include "game/net/FriendRoom.h"
#include "engine/net/Http.h"
#include <rtc/rtc.hpp>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <deque>
#include <mutex>
#include <thread>

namespace mvr {
using namespace std::chrono_literals;
using Json=nlohmann::json;
using Clock=std::chrono::steady_clock;
namespace {
struct Issue { std::string what; };
void require(bool ok,const char* reason="Incompatible multiplayer data.") {
    if (!ok) throw Issue{reason};
}
struct Link {
    std::shared_ptr<rtc::PeerConnection> pc;
    std::shared_ptr<rtc::DataChannel> dc;
    void create(const std::string& stun) {
        static std::once_flag init;
        std::call_once(init,[]{rtc::SetThreadPoolSize(4);});
        rtc::Configuration cfg;
        cfg.disableAutoNegotiation=true;
        cfg.maxMessageSize=8192;
        if (!stun.empty()) cfg.iceServers.emplace_back(stun);
        if (const char* url=std::getenv("MVR_TURN");url && *url) cfg.iceServers.emplace_back(url);
        if (const char* only=std::getenv("MVR_RELAY_ONLY");only && *only=='1')
            cfg.iceTransportPolicy=rtc::TransportPolicy::Relay;
        pc=std::make_shared<rtc::PeerConnection>(cfg);
        rtc::DataChannelInit options;
        options.negotiated=true;
        options.id=0;
        dc=pc->createDataChannel("mvr-coop-1",options);
    }
    void send(const std::string& msg) {
        require(dc && dc->isOpen() && dc->bufferedAmount()<65536,"Friend disconnected.");
        dc->send(reinterpret_cast<const rtc::byte*>(msg.data()),msg.size());
    }
    std::string read() {
        require(dc && dc->isOpen(),"Friend disconnected.");
        auto m=dc->receive();
        if (!m) return {};
        auto* s=std::get_if<rtc::binary>(&*m);
        require(s && !s->empty() && s->size()<=4096);
        return std::string(reinterpret_cast<const char*>(s->data()),s->size());
    }
};
void put(std::string& b,uint32_t n) {
    for (int i=0;i<4;++i) b.push_back(char(n>>(8*i)));
}
uint32_t get(const std::string& b,size_t at) {
    require(at+4<=b.size());
    uint32_t n=0;
    for (int i=0;i<4;++i) n|=uint32_t(uint8_t(b[at+i]))<<(8*i);
    return n;
}
PeerPlatform platform(int n) {
    require(n>=0 && n<=int(PeerPlatform::Switch));
    return PeerPlatform(n);
}
}
struct FriendRoom::State {
    std::mutex lock;
    std::atomic<bool> cancel{false},finished{false};
    View data;
    std::array<Link,4> links;
    std::string url;
    std::string localDigest;
    bool sent=false;
    Clock::time_point last=Clock::now();
    struct Input { uint16_t buttons; uint32_t check; };
    std::deque<Input> pending;
    std::array<uint32_t,16> checks{};
    std::array<std::string,4> received{};
    uint32_t frame=0;
    void fail(const std::string& s) {
        std::lock_guard guard(lock);
        if(data.error.empty()) data.error=s;
    }
    Json exchange(const std::string& path,const Json& body) {
        auto r=net::httpRequest("POST",url+"/api/rooms/"+path,body.dump(),{{"Content-Type","application/json"}},6000);
        if (r.status==429) throw Issue{"Too many attempts. Try again in a minute."};
        if (r.status==404) throw Issue{path=="create"?"This server has friend rooms disabled.":"Room full, expired or unavailable."};
        require(r.ok() && r.body.size()<131072,"Cannot reach room server. Check Options > Server.");
        auto j=Json::parse(r.body);
        require(j.is_object());
        return j;
    }
    void wait(Clock::time_point deadline) {
        require(!cancel,"Cancelled.");
        require(Clock::now()<deadline,"Connection timed out. Check your network or relay.");
        std::this_thread::sleep_for(20ms);
    }
    std::string gather(Link& link) {
        const auto end=Clock::now()+20s;
        while (link.pc->gatheringState()!=rtc::PeerConnection::GatheringState::Complete) wait(end);
        auto desc=link.pc->localDescription();
        require(desc.has_value(),"No connection candidates.");
        return std::string(*desc);
    }
    void connect(bool hosting) {
        Json auth;
        try {
            while (!url.empty() && url.back()=='/') url.pop_back();
            require(url.starts_with("https://") || url.starts_with("http://127.0.0.1:") ||
                    url.starts_with("http://localhost:"),"Friend rooms require HTTPS or localhost.");
            const auto health=net::httpRequest("GET",url+"/api/health","",{},6000);
            require(health.ok() && health.body.size()<8192,"Cannot reach room server. Check Options > Server.");
            const auto config=Json::parse(health.body);
            require(config.value("friendRooms",0)==2,"This server needs the four-player rooms update.");
            std::string stun=config.value("stun","");
            if(const char* overrideUrl=std::getenv("MVR_STUN")) stun=overrideUrl;
            require(stun.empty() || (stun.starts_with("stun:") && stun.size()<=264 &&
                stun.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.:-")==std::string::npos),
                "Invalid STUN address.");
            const auto until=Clock::now()+175s;
            if (hosting) {
                require(data.size>=2 && data.size<=4 && data.digest.size()==64);
                for(int i=1;i<data.size;++i) {
                    links[i].create(stun);
                    links[i].pc->setLocalDescription(rtc::Description::Type::Offer);
                }
                Json offers=Json::array();
                for(int i=1;i<data.size;++i) offers.push_back(gather(links[i]));
                require(!cancel);
                auto room=exchange("create",{{"offers",offers}});
                auth={{"code",room.at("code")},{"token",room.at("token")}};
                {
                    std::lock_guard guard(lock);
                    data.code=room.at("code").get<std::string>();
                    require(data.code.size()==10);
                    data.status="Share this code with your friends";
                }
                auto next=Clock::now()+1s;
                int answers=0;
                while(answers<data.size-1) {
                    while(Clock::now()<next) wait(until);
                    auto all=exchange("poll",auth).at("answers");
                    require(all.is_array() && int(all.size())==data.size-1);
                    for(int i=1;i<data.size;++i) {
                        auto& pc=links[i].pc;
                        const auto s=all.at(i-1).get<std::string>();
                        if(s.empty() || pc->remoteDescription()) continue;
                        pc->setRemoteDescription(rtc::Description(s,"answer"));
                        ++answers;
                    }
                    { std::lock_guard guard(lock); data.connected=answers+1; }
                    next=Clock::now()+3s;
                }
            } else {
                auto guest=exchange("join",{{"code",data.code}});
                {
                    std::lock_guard guard(lock);
                    data.slot=guest.at("slot").get<int>();
                    data.size=guest.at("players").get<int>();
                    require(data.size>=2 && data.size<=4 && data.slot>0 && data.slot<data.size);
                }
                auto& link=links[0];
                link.create(stun);
                link.pc->setRemoteDescription(rtc::Description(guest.at("description").get<std::string>(),"offer"));
                link.pc->setLocalDescription(rtc::Description::Type::Answer);
                exchange("answer",{{"code",data.code},{"token",guest.at("token")},{"description",gather(link)}});
            }
            { std::lock_guard guard(lock); data.status="Connecting to friends..."; }
            for(auto& l:links) if(l.dc) while(!l.dc->isOpen()) {
                require(l.pc->state()!=rtc::PeerConnection::State::Failed,"Direct connection failed. Try a relay.");
                wait(until);
            }
            if(hosting) {
                const auto msg=Json{{"version",2},{"level",data.level},{"digest",data.digest},{"size",data.size}}.dump();
                for(int i=1;i<data.size;++i) links[i].send(msg);
            } else {
                std::string s;
                while((s=links[0].read()).empty()) wait(until);
                auto j=Json::parse(s);
                require(j.at("version")==2 && j.at("size")==data.size);
                std::lock_guard guard(lock);
                data.level=j.at("level").get<std::string>();
                data.digest=j.at("digest").get<std::string>();
                require(data.level.size()<=512 && data.digest.size()==64);
            }
            if (hosting) try { exchange("close",auth); } catch(...) {}
            { std::lock_guard guard(lock);
              data.linked=true; data.connected=data.size;
              data.status="Checking stage and players...";
              data.platforms[data.slot]=localPlatform();
              last=Clock::now(); }
        } catch(const Issue& e) { fail(e.what); }
          catch(...) { fail("Could not establish the peer connection."); }
        if(hosting && !auth.is_null() && !data.linked) try { exchange("close",auth); } catch(...) {}
        finished=true;
    }
    static std::string nameFor(std::string s,int slot) {
        std::erase_if(s,[](unsigned char c){return c<32 || c==127;});
        if(s.empty() || s.size()>64) return "Player "+std::to_string(slot+1);
        return s;
    }
    Json entry(int i) const {
        return Json::array({data.names[i],int(data.platforms[i]),data.characters[i],data.ready[i]});
    }
    void receiveEntry(int i,const Json& e) {
        require(e.is_array() && e.size()==4);
        const int hero=e.at(2).get<int>();
        require((hero>=0 && hero<=4) || (hero>=10000 && hero<=11999));
        data.names[i]=nameFor(e.at(0).get<std::string>(),i);
        data.platforms[i]=platform(e.at(1).get<int>());
        data.characters[i]=hero;
        data.ready[i]=e.at(3).get<bool>();
    }
    void lobby() {
        if(!data.linked || data.running || !data.error.empty()) return;
        require(Clock::now()-last<180s,"Character selection timed out.");
        if(localDigest.empty()) return;
        if(data.slot) {
            if(!sent) {
                links[0].send(Json{{"stage",localDigest},{"pick",entry(data.slot)}}.dump());
                sent=true;
            }
            const auto s=links[0].read();
            if(s.empty()) return;
            const auto j=Json::parse(s);
            require(j.at("stage")==localDigest,"Different stage or game settings.");
            const auto& list=j.at("players");
            require(int(list.size())==data.size);
            for(int i=0;i<data.size;++i) if(i!=data.slot && !list[i].is_null()) receiveEntry(i,list[i]);
            if(!j.at("start").get<bool>()) return;
            require(data.ready[data.slot] && list[data.slot]==entry(data.slot));
        } else {
            bool changed=!sent, all=data.ready[0];
            for(int i=1;i<data.size;++i) {
                if(!data.ready[i]) {
                    const auto s=links[i].read();
                    if(!s.empty()) {
                        auto j=Json::parse(s);
                        require(j.at("stage")==localDigest,"Different stage or game settings.");
                        receiveEntry(i,j.at("pick"));
                        changed=true;
                    }
                }
                all=all && data.ready[i];
            }
            if(!changed) return;
            Json list=Json::array();
            for(int i=0;i<data.size;++i) list.push_back(data.names[i].empty()?Json(nullptr):entry(i));
            const auto msg=Json{{"stage",localDigest},{"players",list},{"start",all}}.dump();
            for(int i=1;i<data.size;++i) links[i].send(msg);
            sent=true;
            if(!all) return;
        }
        data.running=true;
        data.status="Ready";
        last=Clock::now();
    }
    bool tick(uint16_t buttons,Frame& out,uint32_t check) {
        require(Clock::now()-last<12s,"A friend stopped responding.");
        // A small bounded pipeline absorbs round trip time. No prediction or skipped ticks.
        for(auto& l:links) if(l.dc) require(l.dc->isOpen(),"Friend disconnected.");
        checks[frame%checks.size()]=check;
        if(pending.size()<10) {
            // Compare the same past frame even if each device queued a different number of inputs.
            const auto target=frame+uint32_t(pending.size());
            check=target<10 ? 0 : checks[(target-10)%checks.size()];
            if(data.slot) {
                std::string s;
                put(s,frame+uint32_t(pending.size()));
                put(s,buttons);
                put(s,check);
                links[0].send(s);
            }
            pending.push_back({buttons,check});
        }
        const auto local=pending.front();
        out={};
        if(data.slot) {
            const auto s=links[0].read();
            if(s.empty()) return false;
            require(s.size()==8u+4u*data.size && get(s,0)==frame);
            require(get(s,4)==local.check,"Game state diverged. Rejoin the room.");
            for(int i=0;i<data.size;++i) {
                auto mask=get(s,8+4*i);
                require(mask<=511);
                out[i]=uint16_t(mask);
            }
            require(out[data.slot]==local.buttons);
        } else {
            out[0]=local.buttons;
            for(int i=1;i<data.size;++i) {
                auto& s=received[i];
                if(s.empty()) s=links[i].read();
                if(s.empty()) return false;
                require(s.size()==12 && get(s,0)==frame && get(s,4)<=511);
                require(get(s,8)==local.check,"Game state diverged. Rejoin the room.");
                out[i]=uint16_t(get(s,4));
            }
            std::string s;
            put(s,frame); put(s,local.check);
            for(int i=0;i<data.size;++i) put(s,out[i]);
            for(int i=1;i<data.size;++i) { links[i].send(s); received[i].clear(); }
        }
        ++frame;
        pending.pop_front();
        last=Clock::now();
        return true;
    }
};

FriendRoom::FriendRoom(): state(std::make_shared<State>()) {}
FriendRoom::~FriendRoom() { state->cancel=true; }
void FriendRoom::host(std::string url,int size,std::string label,std::string digest) {
    state->url=std::move(url);
    auto& v=state->data;
    v.level=std::move(label); v.digest=std::move(digest);
    v.size=size; v.connected=1; v.status="Creating a private room...";
    std::thread([s=state]{s->connect(true);}).detach();
}
void FriendRoom::join(std::string url,std::string code) {
    state->url=std::move(url);
    state->data.code=std::move(code);
    state->data.status="Joining room...";
    std::thread([s=state]{s->connect(false);}).detach();
}
FriendRoom::View FriendRoom::view() {
    std::lock_guard guard(state->lock);
    auto& v=state->data;
    if(state->finished) try { state->lobby(); }
    catch(const Issue& e) { v.error=e.what; }
    catch(...) { v.error="Incompatible room."; }
    return v;
}
void FriendRoom::choose(const std::string& digest,const std::string& name,int hero,bool ready) {
    std::lock_guard guard(state->lock);
    auto& data=state->data;
    if(!data.linked || data.running || data.ready[data.slot]) return;
    state->localDigest=digest;
    data.names[data.slot]=State::nameFor(name,data.slot);
    data.characters[data.slot]=hero;
    data.ready[data.slot]=ready;
    state->sent=false;
}
void FriendRoom::ready(const std::string& digest) {
    const int slot=view().slot;
    choose(digest,"",defaults[slot],true);
}
bool FriendRoom::step(uint16_t buttons,Frame& out,uint32_t check) {
    auto& v=state->data;
    if(!state->finished || !v.running || !v.error.empty()) return false;
    try { return state->tick(buttons,out,check); }
    catch(const Issue& e) { v.error=e.what; }
    catch(...) { v.error="Connection interrupted."; }
    return false;
}
} // namespace mvr
#endif // MVR_FRIEND_ROOMS
