#pragma once
#include <cmath>
#include <functional>
#include "game/physics/TileCollision.h"
namespace mvr {
// Original: SpikeTop/SpikeTopGuide types 3049/3050 are compiled out in the
// recovered factories (docs/v78_findings.md). Status: Revival addition, inferred
// surface-crawler design; speed, contact radius and corner rules are ours.
struct SpikeTopCrawler {
    float x=0,y=0;
    int direction=0; // left, up, right, down; surface stays on the right.
    bool attached=false;
    static constexpr int dx[4]={-1,0,1,0},dy[4]={0,-1,0,1};
    using Collision=std::function<TileCollision(int,int)>;
    void tick(const Collision& c) {
        auto solid=[&](float px,float py){return c((int)std::floor(px/16),(int)std::floor(py/16))==TileCollision::Solid;};
        int d=direction, nx=dy[d], ny=-dx[d];
        if(!attached){if(!solid(x,y+.5f)){y+=.5f;return;}attached=true;}
        if(solid(x+dx[d]*.5f-nx*.5f,y+dy[d]*.5f-ny*.5f)) direction=(d+1)%4;
        else if(!solid(x+dx[d]*.5f+nx*.5f,y+dy[d]*.5f+ny*.5f)) direction=(d+3)%4;
        d=direction;x+=dx[d]*.5f;y+=dy[d]*.5f;
    }
    float centerX()const{return x-dy[direction]*7;}
    float feetY()const{return y+dx[direction]*7+7;}
};
}
