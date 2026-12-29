#include "../src/GateRouting.h"
#include <cassert>
#include <cstdio>
#include <map>
using namespace legacy;

int main(){
    // The same portal can have a queued sand machine and a player dropping
    // sand stacks simultaneously. Check every combination of independent toggles.
    constexpr std::string_view ids[]={"minecraft:sand","minecraft:red_sand","minecraft:gravel",""};
    for(unsigned i=0;i<8;++i){
        auto flags=(i&1?bit(Feature::gatewayBlocks):0) |
                   (i&2?bit(Feature::gatewaySand):0) |
                   (i&4?bit(Feature::endPortalSand):0);
        activeFeatures.store(flags);
        int issued=0,draws=0;
        std::string q;
        for(unsigned j=0;j<100000;++j){
            auto id=ids[j%4];
            bool loose=lotteryAcceptsBlock(flags,true,id);
            assert(loose==bool((i&1) && (!(i&2) || j%4==2)));
            assert(lotteryAcceptsBlock(flags,false,id)==bool(i&1));
            if(i&2){
                assert(queueSand(q,bool(j&1)));
                assert(!lotteryAcceptsBlock(flags,true,q.front()=='r'?ids[1]:ids[0]));
                q.erase(0,1);
                ++issued;
            }
            if(lotteryAcceptsBlock(flags,false,ids[j%2]))++draws;
        }
        assert(draws==(i&1?100000:0) && issued==(i&2?100000:0));
    }
    // Mix long-lived gates, unloaded exits and one-shot rewards. No entry
    // may issue twice per tick or starve behind eight busy lower keys.
    for(int count=1;count<=128;++count){
        std::map<int,int> q;
        std::optional<int> cursor;
        for(int k=0;k<count;++k)q[k]=4096;
        for(int t=0;t<16;++t){
            int sent=0;bool seen[128]{};
            visitGateBatches(q,cursor,[&](auto it){
                assert(!seen[it->first]);seen[it->first]=true;
                ++sent;--it->second;return true;
            });
            assert(sent==(count<8?count:8));
        }
        for(auto const& [k,n]:q)assert(n<4096);
        for(int t=0;t<32;++t){
            int sent=0;
            visitGateBatches(q,cursor,[&](auto it){
                if(t<16 && it->first%3==0)return false;
                q.erase(it);++sent;return true;
            });
            assert(sent<=8);
            if(t==15)for(auto const& [k,n]:q)assert(k%3==0);
        }
        assert(q.empty() && !cursor);
    }
    puts("PASS 800000 mixed gate inputs, all switch combinations, bounded fair dispatch for 1-128 gates");
}
