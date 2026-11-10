#pragma once
#include <algorithm>
#include <cmath>
#include <fstream>
#include <limits>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

namespace mvr::roadmap {
// Revival additions: neoarc listed these ideas, but no usable implementation was
// recovered. All rules and formats here are ours, not claims of original parity.
struct Point { float x = 0, y = 0; };
struct Track {
    std::vector<Point> points;
    float speed = 1, width = 48, distance = 0;
    bool loop = false;
    Point position(float offset = 0) const {
        if (points.empty()) return {};
        if (points.size() == 1) return points.front();
        float length = 0;
        const size_t edges = loop ? points.size() : points.size()-1;
        for (size_t i=0;i<edges;++i) length += std::hypot(points[(i+1)%points.size()].x-points[i].x, points[(i+1)%points.size()].y-points[i].y);
        if (length < .001f) return points.front();
        float d = std::fmod(std::max(0.0f, distance+offset), loop ? length : length*2);
        if (!loop && d>length) d = length*2-d;
        for(size_t i=0;i<edges;++i) {
            const auto a=points[i], b=points[(i+1)%points.size()];
            const float n=std::hypot(b.x-a.x,b.y-a.y);
            if(n>.001f && d<=n) return {a.x+(b.x-a.x)*d/n,a.y+(b.y-a.y)*d/n};
            d-=n;
        }
        return points.back();
    }
    void tick() { distance += speed; }
    nlohmann::json json() const {
        auto p=nlohmann::json::array(); for(auto v:points) p.push_back({v.x,v.y});
        return {{"Points",p},{"Speed",speed},{"Width",width},{"Loop",loop}};
    }
    static Track load(const nlohmann::json& j) {
        Track t; t.speed=std::clamp(j.value("Speed",1.0f),.1f,8.0f); t.width=std::clamp(j.value("Width",48.0f),16.0f,256.0f); t.loop=j.value("Loop",false);
        for(const auto& p:j.at("Points")) {
            if(!p.is_array() || p.size()!=2 || !p[0].is_number() || !p[1].is_number()) throw std::runtime_error("Invalid track point");
            Point v{p[0].get<float>(),p[1].get<float>()};
            if(!std::isfinite(v.x)||!std::isfinite(v.y)) throw std::runtime_error("Invalid track coordinate");
            t.points.push_back(v); if(t.points.size()>256) throw std::runtime_error("Too many track points");
        }
        if(t.points.size()<2) throw std::runtime_error("Track needs two points");
        return t;
    }
};

struct WorldNode { int x=0,y=0; std::string level; bool cleared=false; };
struct WorldMap {
    int style=0;
    std::vector<WorldNode> nodes;
    std::vector<std::pair<int,int>> links;
    bool connected(int a,int b) const { return std::any_of(links.begin(),links.end(),[&](auto e){return(e.first==a&&e.second==b)||(e.first==b&&e.second==a);}); }
    void connect(int a,int b) {
        if(a>=0&&b>=0&&a!=b&&a<(int)nodes.size()&&b<(int)nodes.size()&&!connected(a,b)) links.emplace_back(a,b);
    }
    bool unlocked(int n) const {
        if(n<0||n>=(int)nodes.size()) return false;
        if(n==0||nodes[n].cleared) return true;
        for(auto [a,b]:links) if((a==n&&nodes[b].cleared)||(b==n&&nodes[a].cleared)) return true;
        return false;
    }
    int neighbor(int n,int dx,int dy) const {
        if(n<0||n>=(int)nodes.size()) return n;
        int best=n; float cost=std::numeric_limits<float>::max();
        for(int i=0;i<(int)nodes.size();++i) if(connected(n,i)&&unlocked(i)) {
            const float x=float(nodes[i].x-nodes[n].x),y=float(nodes[i].y-nodes[n].y);
            const float forward=x*dx+y*dy, side=std::abs(x*dy-y*dx);
            if(forward>0 && side<=forward && forward+side*2<cost) {cost=forward+side*2;best=i;}
        }
        return best;
    }
    void erase(int n) {
        if(n<0||n>=(int)nodes.size()) return;
        nodes.erase(nodes.begin()+n);
        links.erase(std::remove_if(links.begin(),links.end(),[&](auto e){return e.first==n||e.second==n;}),links.end());
        for(auto& [a,b]:links){if(a>n)--a;if(b>n)--b;}
    }
    nlohmann::json json() const {
        auto n=nlohmann::json::array(); for(auto v:nodes)n.push_back({{"X",v.x},{"Y",v.y},{"Level",v.level},{"Cleared",v.cleared}});
        return {{"Format","MVRWorld1"},{"Style",style},{"Nodes",n},{"Links",links}};
    }
    static WorldMap load(const nlohmann::json& j) {
        if(j.value("Format",std::string())!="MVRWorld1") throw std::runtime_error("Unsupported world map");
        WorldMap m; m.style=std::clamp(j.value("Style",0),0,2);
        for(auto& n:j.at("Nodes")){if(m.nodes.size()>=256)throw std::runtime_error("Too many world nodes");m.nodes.push_back({std::clamp(n.at("X").get<int>(),0,24),std::clamp(n.at("Y").get<int>(),0,9),n.at("Level").get<std::string>(),n.value("Cleared",false)});}
        for(auto& e:j.at("Links")){if(!e.is_array()||e.size()!=2)throw std::runtime_error("Invalid world link");m.connect(e[0].get<int>(),e[1].get<int>());}
        return m;
    }
};

struct GhostFrame { float x=0,y=0,height=16; int stage=0,facing=1; };
class GhostRun {
public:
    static constexpr size_t kMaxFrames=60*60*30; // 30 minute bounded recording.
    std::vector<GhostFrame> best, current;
    bool enabled=false, overflow=false;
    void reset(){current.clear();overflow=false;}
    void record(GhostFrame f){if(!enabled||overflow)return;if(current.size()>=kMaxFrames){overflow=true;return;}current.push_back(f);}
    bool finish(){if(!enabled||overflow||current.empty()||(!best.empty()&&best.size()<=current.size()))return false;best=current;return true;}
    const GhostFrame* frame() const {const size_t n=current.size();return enabled&&n>0&&n<=best.size()?&best[n-1]:nullptr;}
    nlohmann::json json()const {auto a=nlohmann::json::array();for(auto f:best)a.push_back({f.x,f.y,f.height,f.stage,f.facing});return {{"Format","MVRGhost1"},{"Hz",60},{"Frames",a}};}
    void load(const nlohmann::json& j){
        if(j.value("Format",std::string())!="MVRGhost1"||j.value("Hz",0)!=60)throw std::runtime_error("Unsupported ghost");
        std::vector<GhostFrame> frames;
        for(auto& a:j.at("Frames")){if(frames.size()>=kMaxFrames||!a.is_array()||a.size()!=5)throw std::runtime_error("Invalid ghost");GhostFrame f{a[0].get<float>(),a[1].get<float>(),a[2].get<float>(),a[3].get<int>(),a[4].get<int>()};if(!std::isfinite(f.x)||!std::isfinite(f.y)||!std::isfinite(f.height)||f.height<1||f.height>256)throw std::runtime_error("Invalid ghost coordinates");frames.push_back(f);}
        best=std::move(frames);
    }
};
} // namespace mvr::roadmap
