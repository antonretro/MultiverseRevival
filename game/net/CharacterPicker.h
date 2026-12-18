#pragma once
#include <algorithm>
#include <vector>

namespace mvr {
// Feed the same directional and confirm actions to the lobby on every platform.
template<class Available, class Publish>
void characterInput(const std::vector<int>& roster,int& hero,bool locked,int step,
                    bool confirm,Available available,Publish publish) {
    if(locked || roster.empty()) return;
    if(!step) {
        if(confirm) publish(true);
        return;
    }
    const int n=int(roster.size());
    int i=int(std::find(roster.begin(),roster.end(),hero)-roster.begin());
    i=(i+step%n+n)%n;
    for(int k=0;k<n;++k) {
        if(available(roster[i])) { hero=roster[i]; break; }
        i=(i+(step<0?-1:1)+n)%n;
    }
    publish(false);
}
} // namespace mvr
