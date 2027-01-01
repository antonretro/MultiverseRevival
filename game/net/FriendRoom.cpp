// Console builders enumerate every game .cpp. They use the offline stubs in the header.
#ifdef MVR_FRIEND_ROOMS
#include "game/net/LanChannel.h"
#include "game/net/FriendRoom.h"
#include "game/packs/PackCrypto.h"
#include "engine/net/Http.h"
#include <rtc/rtc.hpp>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <deque>
#include <map>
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
    std::unique_ptr<lan::Channel> channel;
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
        if(channel) return channel->write(msg);
        require(dc && dc->isOpen() && dc->bufferedAmount()<65536,"Friend disconnected.");
        dc->send(reinterpret_cast<const rtc::byte*>(msg.data()),msg.size());
    }
    std::string read() {
        if(channel) return channel->read();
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
    std::array<std::deque<std::string>,4> received{};  // host: inputs that arrived, oldest first
    uint32_t frame=0;
    // The guest's queue is its input delay, so it is only as long as the trip to the host needs. The host says how
    // each guest's inputs arrive (see tick()): a slow or busy device alone never makes the controls late.
    static constexpr uint32_t lateHint=15, unknownHint=14;
    std::array<bool,4> late{};
    unsigned grow=3, sinceChange=0;
    uint32_t spare=unknownHint;
    void hint(uint32_t h) {
        if(++sinceChange<=10) return;  // the last change has not come back yet
        if(h==lateHint) { grow=1; sinceChange=0; spare=unknownHint; return; }
        spare=std::min(spare,h);
        if(sinceChange<30) return;
        if(spare>=2 && spare<unknownHint) giveBack=true;
        sinceChange=spare>=2 && spare<unknownHint?0:10;
        spare=unknownHint;
    }
    bool giveBack=false, waiting=false;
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
    void wait(Clock::time_point deadline,const char* late="Connection timed out. Check your network or relay.") {
        require(!cancel,"Cancelled.");
        require(Clock::now()<deadline,late);
        std::this_thread::sleep_for(20ms);
    }
    std::string gather(Link& link) {
        const auto end=Clock::now()+20s;
        while (link.pc->gatheringState()!=rtc::PeerConnection::GatheringState::Complete) wait(end);
        auto desc=link.pc->localDescription();
        require(desc.has_value(),"No connection candidates.");
        return std::string(*desc);
    }
    std::vector<std::unique_ptr<lan::Channel>> viewers;
    std::atomic<uint32_t> accepted{0};  // the address of the room the player picked
    std::string hostName, installedDigest;
    bool requestStage=false;
    static std::string greeting(LanMode mode,bool watch) {
        std::string role=watch?"MVR-LAN2-watch":"MVR-LAN2-play";
        if(mode!=LanMode::Coop) role+="/race1/"+std::to_string(int(mode));
        return role;
    }
    std::vector<uint8_t> hostedStage;

    // A slow download must not block discovery, other joins or the game thread. Reserve
    // a slot only until the client acknowledges the verified bytes or the deadline passes.
    struct Download {
        std::unique_ptr<lan::Channel> channel;
        int slot;  // 0 for spectators
        size_t offset=0;
        Clock::time_point deadline=Clock::now()+30s;
        bool complete(const std::vector<uint8_t>& bytes) {
            auto& ch=*channel;
            ch.flush();
            for(int i=0;i<32 && offset<bytes.size() && ch.outgoing.size()<32768;++i) {
                const size_t n=std::min<size_t>(4096,bytes.size()-offset);
                ch.write(std::string(reinterpret_cast<const char*>(bytes.data()+offset),n));
                offset+=n;
            }
            if(offset!=bytes.size() || !ch.outgoing.empty()) return false;
            const auto reply=ch.read();
            if(reply.empty()) return false;
            lan::check(reply=="stage-ok");
            return true;
        }
    };
    void share(const std::string& packet) {
        // Viewers have no input path and never participate in the simulation barrier.
        std::erase_if(viewers,[&](auto& ch){
            try { ch->write(packet); return false; }
            catch(...) { return true; }
        });
    }
    void lanHost(bool loopback) {
        const auto deadline=Clock::now()+15min;
        lan::Socket discovery, listener;
        discovery.open(false,true,loopback);
        listener.open(true,true,loopback);
        const lan::Host card{0,hostName,data.level,!hostedStage.empty(),data.mode};
        std::vector<Download> downloads;
        const auto admit=[&](int slot,std::unique_ptr<lan::Channel> ch) {
            if(slot) links[slot].channel=std::move(ch);
            else viewers.push_back(std::move(ch));
        };
        { std::lock_guard guard(lock); data.code="LAN"; }
        const auto free=[&]{
            for(int i=1;i<data.size;++i)
                if(!links[i].channel && std::none_of(downloads.begin(),downloads.end(),[i](auto& d){return d.slot==i;})) return i;
            return 0;
        };
        while(true) {
            // Somebody who leaves while we wait gives their place back.
            for(int i=1;i<data.size;++i) if(links[i].channel && !links[i].channel->alive()) links[i].channel.reset();
            std::erase_if(viewers,[](auto& ch){return !ch->alive();});
            std::erase_if(downloads,[&](Download& d){
                if(Clock::now()>=d.deadline) return true;
                try {
                    if(!d.complete(hostedStage)) return false;
                    admit(d.slot,std::move(d.channel));
                } catch(const std::runtime_error&) { /* interrupted download frees its slot */ }
                return true;
            });
            int here=1;
            for(int i=1;i<data.size;++i) here+=links[i].channel!=nullptr;
            { std::lock_guard guard(lock);
              data.connected=here;
              if(!downloads.empty()) data.status="Sharing the stage...";
              else if(here>1 || !viewers.empty()) data.status=std::to_string(viewers.size())+" watching. Waiting for players...";
              else data.status="Open on your network. Viewers join before the last player."; }
            const int slot=free();
            // Spectators never hold up the last player.
            if(here==data.size) return;
            wait(deadline,"Nobody joined. Host the room again.");
            if(!slot) continue;
            discovery.reply(card);
            auto ch=std::make_unique<lan::Channel>();
            if(!ch->acceptFrom(listener)) continue;
            try {
                std::string hello;
                const auto end=Clock::now()+2s;
                while((hello=ch->read()).empty() && Clock::now()<end) wait(deadline);
                // Unextended LAN2 clients keep the original installed-stage handshake.
                const auto sep=hello.find(':');
                const auto role=hello.substr(0,sep);
                const bool watch=role==greeting(data.mode,true);
                if(!watch && role!=greeting(data.mode,false)) continue;
                if(data.mode==LanMode::Challenge && sep==std::string::npos) continue;
                if(watch && viewers.size()+std::count_if(downloads.begin(),downloads.end(),[](auto& d){return !d.slot;})>=4) continue;
                const int assigned=watch?0:slot;
                const bool send=sep!=std::string::npos && !hostedStage.empty() && hello.substr(sep+1)!=data.digest;
                Json welcome{{"v",2},{"level",data.level},{"hash",data.digest},{"size",data.size},{"slot",assigned}};
                if(data.mode!=LanMode::Coop) welcome["race"]=int(data.mode);
                if(send) {
                    welcome["bytes"]=hostedStage.size();
                    welcome["flags"]=data.stageFlags;
                }
                ch->write(welcome.dump());
                if(send) downloads.push_back({std::move(ch),assigned});
                else admit(assigned,std::move(ch));
            } catch(const std::runtime_error&) { /* left in the middle of joining */ }
        }
    }
    void lanFind(bool loopback) {
        const auto deadline=Clock::now()+10min;
        lan::Socket discovery;
        discovery.open(false,false,loopback);
        std::map<uint32_t,std::pair<lan::Host,Clock::time_point>> seen;
        auto next=Clock::now();
        while(!accepted) {
            const auto now=Clock::now();
            if(now>=next) { discovery.query(loopback); next=now+800ms; }
            discovery.answers([&](lan::Host h){
                if(seen.size()<16 || seen.contains(h.ip)) { const auto ip=h.ip; seen[ip]={std::move(h),now}; }
            });
            std::erase_if(seen,[&](auto& e){return now-e.second.second>4s;});  // closed or full
            { std::lock_guard guard(lock);
              data.hosts.clear();
              for(auto& [ip,e]:seen) data.hosts.push_back({ip,nameFor(e.first.name,0),e.first.level,e.first.sharesStage,e.first.mode});
              data.found=!data.hosts.empty();
              data.code=data.found?lan::dotted(data.hosts[0].ip):"";
              data.status=data.found?"Pick a game on your network":"Looking for games. Use the same Wi-Fi as the host."; }
            wait(deadline,"No game found. Host one, or check that both use the same Wi-Fi.");
        }
        { std::lock_guard guard(lock); data.found=false; data.hosts.clear(); data.status="Joining..."; }
        const auto until=Clock::now()+8s;
        const char* late="The host did not answer. Its firewall may block the game.";
        auto ch=std::make_unique<lan::Channel>();
        ch->dial(accepted,[&]{wait(until,late);});
        std::string role=greeting(data.mode,data.watching);
        if(requestStage) role+=":"+installedDigest;
        ch->write(role);
        std::string hello;
        while((hello=ch->read()).empty()) wait(until,late);
        const auto j=Json::parse(hello);
        require(j.value("race",0)==int(data.mode),"Room mode changed. Choose the room again.");
        require(data.mode!=LanMode::Challenge || j.contains("bytes"),"Missing Challenge course.");
        const int size=j.at("size"), slot=j.at("slot");
        require(j.at("v")==2 && size>=2 && size<=4 && slot<size && (data.watching?slot==0:slot>0));
        const auto level=j.at("level").get<std::string>(), digest=j.at("hash").get<std::string>();
        require(level.size()<=512 && digest.size()==64);
        if(j.contains("bytes")) {
            require(requestStage && digest!=installedDigest && j.at("bytes").is_number_unsigned());
            const auto length=j.at("bytes").get<uint64_t>();
            require(length>0 && length<=maxLanStage,"LAN stage is too large.");
            const auto end=Clock::now()+30s;
            auto bytes=std::make_shared<std::vector<uint8_t>>();
            bytes->reserve(size_t(length));
            while(bytes->size()<length) {
                require(!cancel && Clock::now()<end,"Stage transfer timed out.");
                const auto chunk=ch->read();
                if(chunk.empty()) {
                    { std::lock_guard guard(lock);
                      data.status="Receiving stage... "+std::to_string(bytes->size()*100/length)+"%"; }
                    wait(end,"Stage transfer timed out.");
                    continue;
                }
                require(chunk.size()<=length-bytes->size(),"Invalid LAN stage size.");
                bytes->insert(bytes->end(),chunk.begin(),chunk.end());
            }
            packs::Sha256 sha;
            sha.update(bytes->data(),bytes->size());
            require(sha.hex()==digest,"Stage transfer failed verification.");
            const auto flags=j.at("flags").get<unsigned>();
            require((flags & ~(legacyAbilities|classicPhysics))==0);
            ch->write("stage-ok");
            std::lock_guard guard(lock);
            data.stage=std::move(bytes);
            data.stageFlags=flags;
        }
        std::lock_guard guard(lock);
        data.level=level; data.digest=digest;
        data.size=size;data.slot=slot;
        links[0].channel=std::move(ch);
    }
    void lanConnect(bool host,bool loopback) {
        try {
            if(host) {
                lanHost(loopback);
                std::vector<uint8_t>().swap(hostedStage);
            }
            else lanFind(loopback);
            std::lock_guard guard(lock);
            data.linked=true;
            data.connected=data.size;
            data.status=data.watching?"Watching. Waiting for players to start...":"Choosing characters...";
            data.platforms[data.slot]=localPlatform();
            last=Clock::now();
        } catch(const Issue& e) { fail(e.what); }
          catch(...) { fail(host?"Cannot open a room here. Is another copy hosting?":"Cannot join. Check Wi-Fi and try again."); }
        finished=true;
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
                const auto msg=Json{{"version",3},{"level",data.level},{"digest",data.digest},{"size",data.size}}.dump();
                for(int i=1;i<data.size;++i) links[i].send(msg);
            } else {
                std::string s;
                while((s=links[0].read()).empty()) wait(until);
                auto j=Json::parse(s);
                require(j.at("version")==3,"Your friend has another version of the game. Update both.");
                require(j.at("size")==data.size);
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
        if(data.slot || data.watching) {
            if(!data.watching && !sent) {
                links[0].send(Json{{"stage",localDigest},{"pick",entry(data.slot)}}.dump());
                sent=true;
            }
            const auto s=links[0].read();
            if(s.empty()) return;
            const auto j=Json::parse(s);
            require(j.at("stage")==localDigest,"Different stage or game settings.");
            const auto& list=j.at("players");
            require(int(list.size())==data.size);
            for(int i=0;i<data.size;++i) if((data.watching || i!=data.slot) && !list[i].is_null()) receiveEntry(i,list[i]);
            if(!j.at("start").get<bool>()) return;
            if(data.watching) {
                for(int i=0;i<data.size;++i) require(data.ready[i]);
            } else require(data.ready[data.slot] && list[data.slot]==entry(data.slot));
        } else {
            bool changed=!sent, all=data.ready[0];
            for(int i=1;i<data.size;++i) {
                require(!links[i].channel || links[i].channel->alive(),"A player left the room.");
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
            share(msg);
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
        // The host needs no queue: its own buttons are read when everybody else's are here.
        const bool guest=data.slot!=0;
        if(!guest && !data.watching) pending.clear();
        // Every push without a frame in return makes the guest's queue, and its delay, one tick longer.
        const bool stalled=guest && waiting && !pending.empty();
        bool push=pending.size()<10;
        if(stalled) { push=push && grow; if(push) --grow; }
        else if(giveBack && pending.size()>1) { push=false; giveBack=false; }
        if(push) {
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
        if(data.slot || data.watching) {
            const auto s=links[0].read();
            waiting=s.empty();
            if(waiting) return false;
            require(s.size()==12u+4u*data.size && get(s,0)==frame);
            if(guest) hint(get(s,8+4*data.size)>>(4*data.slot)&15);
            require(get(s,4)==local.check,"Game state diverged. Rejoin the room.");
            for(int i=0;i<data.size;++i) {
                auto mask=get(s,8+4*i);
                require(mask<=511 || (data.mode!=LanMode::Coop && i>0 && mask==departed));
                out[i]=uint16_t(mask);
            }
            if(!data.watching) require(out[data.slot]==local.buttons);
        } else {
            out[0]=local.buttons;
            bool all=true;
            for(int i=1;i<data.size;++i) {
                auto& queue=received[i];
                // In a race each runner owns an independent world. Report a departure on the
                // ordered stream so all remaining players eliminate that lane on the same tick.
                if(data.mode!=LanMode::Coop && !links[i].channel) continue;
                try {
                    while(queue.size()<12) {
                        auto s=links[i].read();
                        if(s.empty()) break;
                        queue.push_back(std::move(s));
                    }
                } catch(const std::runtime_error&) {
                    if(data.mode==LanMode::Coop) throw;
                    links[i].channel.reset();
                    queue.clear();
                    continue;
                }
                if(queue.empty()) { late[i]=true; all=false; }
            }
            if(!all) return false;
            uint32_t hints=0;
            for(int i=1;i<data.size;++i) {
                if(data.mode!=LanMode::Coop && !links[i].channel) { out[i]=departed; continue; }
                const auto s=std::move(received[i].front());
                received[i].pop_front();
                require(s.size()==12 && get(s,0)==frame && get(s,4)<=511);
                require(get(s,8)==local.check,"Game state diverged. Rejoin the room.");
                out[i]=uint16_t(get(s,4));
                hints|=(late[i]?lateHint:uint32_t(received[i].size()))<<(4*i);
                late[i]=false;
            }
            std::string s;
            put(s,frame); put(s,local.check);
            for(int i=0;i<data.size;++i) put(s,out[i]);
            put(s,hints);
            for(int i=1;i<data.size;++i) {
                if(out[i]==departed) continue;
                try { links[i].send(s); }
                catch(const std::runtime_error&) {
                    if(data.mode==LanMode::Coop) throw;
                    links[i].channel.reset(); // announce the departure on the next frame
                }
            }
            share(s);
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
void FriendRoom::hostLan(int size,std::string label,std::string digest,std::string name,bool loopback,
                         std::vector<uint8_t> stage,unsigned stageFlags,LanMode mode) {
    auto& v=state->data;
    if(size<2 || size>4) {v.error="Choose two to four players.";return;}
    if(mode==LanMode::Challenge && (stage.empty() || stage.size()>maxLanStage)) {
        v.error="Choose a Challenge course of at most 16 MiB."; return;
    }
    v.mode=mode;
    v.lan=true;v.size=size;v.connected=1;v.level=std::move(label);v.digest=std::move(digest);
    state->hostName=State::nameFor(std::move(name),0);
    if(stage.size()<=maxLanStage) state->hostedStage=std::move(stage);
    v.stageFlags=stageFlags;
    std::thread([s=state,loopback]{s->lanConnect(true,loopback);}).detach();
}
void FriendRoom::findLan(bool watch,bool loopback) {
    auto& v=state->data;
    v.lan=true;v.watching=watch;v.status="Looking for games...";
    std::thread([s=state,loopback]{s->lanConnect(false,loopback);}).detach();
}
void FriendRoom::acceptLan(int which,std::string installedDigest) {
    std::lock_guard guard(state->lock);
    const auto& hosts=state->data.hosts;
    if(!state->accepted && which>=0 && which<int(hosts.size())) {
        state->data.mode=hosts[which].mode;
        state->requestStage=hosts[which].sharesStage;
        if(hosts[which].mode!=LanMode::Challenge) state->installedDigest=std::move(installedDigest);
        state->accepted=hosts[which].ip;
    }
}
unsigned FriendRoom::inputDelay() const { return state->finished?unsigned(state->pending.size()):0; }
FriendRoom::View FriendRoom::view() {
    std::lock_guard guard(state->lock);
    auto& v=state->data;
    if(state->finished) try { state->lobby(); }
    catch(const Issue& e) { v.error=e.what; }
    catch(const std::runtime_error&) { v.error="A player left the room."; }  // the connection closed
    catch(...) { v.error="Incompatible room."; }
    return v;
}
void FriendRoom::choose(const std::string& digest,const std::string& name,int hero,bool ready) {
    std::lock_guard guard(state->lock);
    auto& data=state->data;
    if(!data.linked || data.running || data.ready[data.slot]) return;
    state->localDigest=digest;
    if(data.watching) return;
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
    catch(const std::runtime_error&) { v.error="A player left the game."; }
    catch(...) { v.error="Connection interrupted."; }
    return false;
}
} // namespace mvr
#endif // MVR_FRIEND_ROOMS
