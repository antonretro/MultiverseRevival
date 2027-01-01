#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstddef>
#include <utility>
#include <string>
#include <vector>

namespace mvr {

enum class LanMode : uint8_t { Coop, Royale, Challenge };
inline const char* lanModeName(LanMode m) {
    return m==LanMode::Royale ? "Royale" : m==LanMode::Challenge ? "Challenge" : "Co-op";
}

// A Challenge uses the existing size-limited, verified stage transfer. Only
// raw stage bytes and the two legacy physics flags travel, never file paths.
struct RaceCourse {
    using Bytes=std::vector<uint8_t>;
    struct Stage { Bytes bytes; unsigned flags=0; };
    std::array<Stage,3> stages;
    int difficulty=1;
    bool oneLife=false;

    Bytes pack(size_t limit) const {
        if(difficulty<0 || difficulty>3) return {};
        Bytes out{'R','C',1,uint8_t(difficulty),uint8_t(oneLife)};
        for(const auto& stage:stages) {
            const auto n=stage.bytes.size();
            if(!n || stage.flags>3 || n>limit || out.size()+5>limit-n) return {};
            out.push_back(uint8_t(stage.flags));
            for(int i=0;i<4;++i) out.push_back(uint8_t(n>>(8*i)));
            out.insert(out.end(),stage.bytes.begin(),stage.bytes.end());
        }
        return out;
    }
    bool unpack(const Bytes& in,size_t limit) {
        if(in.size()<5 || in.size()>limit || in[0]!='R' || in[1]!='C' || in[2]!=1 || in[3]>3 || in[4]>1) return false;
        RaceCourse course;
        course.difficulty=in[3];
        course.oneLife=in[4]!=0;
        size_t pos=5;
        for(auto& stage:course.stages) {
            if(in.size()-pos<5 || in[pos]>3) return false;
            stage.flags=in[pos++];
            uint32_t n=0;
            for(int i=0;i<4;++i) n|=uint32_t(in[pos++])<<(8*i);
            if(!n || n>in.size()-pos) return false;
            stage.bytes.assign(in.begin()+pos,in.begin()+pos+n);
            pos+=n;
        }
        if(pos!=in.size()) return false;
        *this=std::move(course);
        return true;
    }
};

// Port of #86's Royale and Challenge rules. A tick is an ordered FriendRoom
// frame, so ties and all simultaneous eliminations are settled together.
// Loading, the ready vote and the countdown never advance the race clock.
struct LanRace {
    struct Runner {
        int lives=0;
        unsigned total=0, split=0;
        bool left=false;
        bool active() const { return !left && lives>0 && !split; }
    };
    std::array<Runner,4> runners{};
    int count=0, planet=0, initialLives=3;
    unsigned clock=0;
    LanMode mode=LanMode::Coop;
    bool complete=false, final=false;
    enum Event { Nothing, Death, Goal, Leave };

    void start(LanMode type,int players,int lives) {
        *this={};
        mode=type;
        count=std::clamp(players,0,int(runners.size()));
        initialLives=type==LanMode::Royale?3:std::max(1,lives);
        for(int i=0;i<count;++i) runners[i].lives=initialLives;
    }
    void restart(bool replay) {
        planet=replay?0:planet+1;
        clock=0;
        complete=final=false;
        for(auto& p:runners) {
            p.split=0;
            if(replay && !p.left) { p.lives=initialLives; p.total=0; }
        }
    }
    void advance(const std::array<Event,4>& events) {
        if(complete) return;
        ++clock;
        int alive=0,finished=0;
        for(int i=0;i<count;++i) {
            auto& p=runners[i];
            if(events[i]==Leave) p.left=true;
            if(p.active()) {
                if(events[i]==Goal) { p.split=clock; p.total+=clock; }
                else if(events[i]==Death) --p.lives;
            }
            if(p.lives && !p.left) {
                ++alive;
                if(p.split) ++finished;
            }
        }
        complete=alive<=1 || finished==alive || (mode==LanMode::Royale && finished);
        final=complete && (alive<=1 || mode==LanMode::Royale || planet==2);
    }
    int rank(int i) const {
        const auto& p=runners[i];
        if(!p.lives || p.left) return 0;
        int place=1;
        for(int j=0;j<count;++j) {
            const auto& q=runners[j];
            if(!q.lives || q.left) continue;
            if(bool(p.split)!=bool(q.split) ? q.split!=0 : q.total<p.total) ++place;
        }
        return place;
    }
    int winner() const {
        int best=-1;
        for(int i=0;i<count;++i) if(rank(i)==1) {
            if(best>=0) return -1;
            best=i;
        }
        return best;
    }
    static std::string time(unsigned ticks) {
        const auto two=[](unsigned n){return (n<10?"0":"")+std::to_string(n);};
        return std::to_string(ticks/3600)+":"+two(ticks/60%60)+"."+two(ticks%60*100/60);
    }
};
} // namespace mvr
