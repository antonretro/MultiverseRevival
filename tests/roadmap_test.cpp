#include "game/levels/RoadmapData.h"
#include "game/objects/SpikeTop.h"
#include "game/objects/Enemy.h"
#include <cstdio>
#include <set>
using namespace mvr;
static int failures=0,checks=0;
#define CHECK(c) do{++checks;if(!(c)){++failures;std::printf("FAIL line %d: %s\n",__LINE__,#c);}}while(0)
int main(){
    roadmap::Track t; t.points={{0,0},{10,0},{10,10}};t.speed=1;
    t.distance=5;CHECK(std::abs(t.position().x-5)<.001f);
    t.distance=15;CHECK(std::abs(t.position().y-5)<.001f);
    t.distance=25;CHECK(std::abs(t.position().y-5)<.001f);
    t.distance=40;CHECK(std::abs(t.position().x)<.001f);
    t.points={{0,0},{0,0},{10,0}};t.distance=5;CHECK(std::abs(t.position().x-5)<.001f);
    t.loop=true;t.distance=15;CHECK(std::abs(t.position().x-5)<.001f);
    const auto restored=roadmap::Track::load(t.json());CHECK(restored.points.size()==3&&restored.loop);
    try{roadmap::Track::load({{"Points",{{1,2}}}});CHECK(false);}catch(...){CHECK(true);}
    roadmap::WorldMap w;w.nodes={{0,0,"a",false},{2,0,"b",false},{2,2,"c",false}};w.connect(0,1);w.connect(1,2);w.connect(1,1);w.connect(0,1);w.connect(99,0);
    CHECK(w.links.size()==2);CHECK(w.unlocked(0)&&!w.unlocked(1));w.nodes[0].cleared=true;CHECK(w.unlocked(1)&&!w.unlocked(2));CHECK(w.neighbor(0,1,0)==1);CHECK(w.neighbor(0,-1,0)==0);
    w.nodes[1].cleared=true;CHECK(w.neighbor(1,0,1)==2);
    auto copy=roadmap::WorldMap::load(w.json());CHECK(copy.nodes[1].cleared&&copy.links.size()==2);copy.erase(1);CHECK(copy.nodes.size()==2&&copy.links.empty());
    roadmap::GhostRun g;g.enabled=true;g.record({1,2,16,0,1});g.record({3,4,16,0,1});CHECK(g.finish());CHECK(g.frame()&&g.frame()->x==3);
    auto json=g.json();roadmap::GhostRun other;other.load(json);CHECK(other.best.size()==2);g.reset();g.record({1,2,16,0,1});CHECK(g.finish());CHECK(g.best.size()==1);
    g.reset();g.record({1,2,16,0,1});g.record({2,2,16,0,1});CHECK(!g.finish()&&g.best.size()==1);
    auto bad=json;bad["Hz"]=30;try{other.load(bad);CHECK(false);}catch(...){CHECK(true);}CHECK(other.best.size()==2);
    bad=json;bad["Frames"][0][2]=-1;try{other.load(bad);CHECK(false);}catch(...){CHECK(true);}
    auto ground=[](int,int y){return y>=10?TileCollision::Solid:TileCollision::None;};
    Enemy shell(Enemy::Kind::GreenKoopa,100,160);shell.activate();shell.stomp(90);shell.freeze(2);CHECK(!shell.harmful());shell.tick(ground,.33f);shell.tick(ground,.33f);CHECK(shell.state()==Enemy::State::Shell&&!shell.frozen());
    Enemy spike(Enemy::Kind::SpikeTop,200,160);spike.activate();CHECK(!spike.stomp(0)&&spike.fireproof());
    // Crawl all four sides of an isolated 2x2 block without drifting away.
    auto island=[](int x,int y){return x>=10&&x<12&&y>=10&&y<12?TileCollision::Solid:TileCollision::None;};
    SpikeTopCrawler s;s.x=176;s.y=160;std::set<int> sides;
    for(int i=0;i<300;++i){s.tick(island);sides.insert(s.direction);CHECK(s.x>=159&&s.x<=193&&s.y>=159&&s.y<=193);}
    CHECK(sides.size()==4);
    std::printf("%d checks, %d failures\n",checks,failures);return failures?1:0;
}
