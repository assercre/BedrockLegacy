#pragma once
#include <cmath>
#include <string_view>
#include <string>
#include "Features.h"
namespace legacy {
inline bool isPlant(std::string_view n){
    return (enabled(Feature::azalea) && n=="minecraft:azalea") ||
           (enabled(Feature::floweringAzalea) && n=="minecraft:flowering_azalea");
}
inline bool protectJungleBlock(std::string_view id){
    return id!="minecraft:air" && !id.ends_with("_leaves") &&
           id!="minecraft:vine" && id!="minecraft:jungle_sapling" &&
           id!="minecraft:water" && id!="minecraft:flowing_water" && id!="minecraft:short_grass" &&
           id!="minecraft:tall_grass" && id!="minecraft:fern" && id!="minecraft:large_fern";
}
// Only full faces strictly between the shulker's feet and top count.
template<class SolidAt>
inline bool shellThroughFloor(float bottom,float top,int minHeight,SolidAt solidAt){
    if(top-bottom<=1.f)return false;
    for(int y=int(std::ceil(top))-2;y>=minHeight && float(y+1)>bottom;--y)
        if(solidAt(y))return true;
    return false;
}
// A downward ray may first touch the projectile collision margin. Locate
// the crossing of the actual top plane before checking horizontal bounds.
inline float shellTopFraction(float start,float delta,float top){
    if(delta>=0 || start<top || start+delta>top)return -1.f;
    float t=(top-start)/delta;
    return t>1.f?1.f:t;
}
enum class ShellContact { normal, passMargin, lift };
inline ShellContact shellContact(bool supported,float contactY,float topY,float vertical,float endY){
    if(!supported || contactY<topY-.001f || vertical==0.f)return ShellContact::normal;
    // A hit can be reported at the start of a segment within the projectile
    // contact margin, even while the arrow moves away from the shell.
    if(vertical>0.f || endY>topY)return ShellContact::passMargin;
    return ShellContact::lift;
}
inline bool canKeep(unsigned effect,bool undead){
    return (effect==7 && !undead && enabled(Feature::A1)) || (effect==6 && undead && enabled(Feature::A2));
}
// 26.60 also uses block + 0.49 to avoid exact center ties. The cluster scope
// guarantees this is a grid spawn, including distant coordinates with coarse precision.
inline bool isMiddle(float n) { const float d=n-std::floor(n); return d>=.45f && d<=.55f; }
inline bool atCenter(float x,float z,bool natural,bool cage,bool cluster){
    return enabled(Feature::S1) && cluster && natural && !cage && isMiddle(x) && isMiddle(z);
}
inline bool airEnabled(){
    return enabled(Feature::infiniteBlock) || enabled(Feature::airBedrock) || enabled(Feature::portalBlock);
}
inline bool isTwin(std::string_view id){
    if(!id.starts_with("minecraft:"))return false;
    id.remove_prefix(10);
    return id=="tall_grass" || id=="large_fern" || id=="sunflower" || id=="lilac" ||
           id=="peony" || id=="rose_bush" || (id.ends_with("_door") && id!="iron_door" && id.find("copper")==id.npos);
}
inline bool isBox(std::string_view id){
    return id.starts_with("minecraft:") && (id=="minecraft:shulker_box" || id.ends_with("_shulker_box"));
}
inline bool copyable(std::string_view id){
    // Only ordinary block states. Block entities are checked separately at the source.
    if(!id.starts_with("minecraft:") || isTwin(id) || isBox(id))return false;
    id.remove_prefix(10);
    for(auto fragment:{"portal","gateway","piston","structure","command_block","moving_block","water","lava","bedrock",
                       "barrier","jigsaw","light_block","allow","deny","border_block","bubble_column","fire","slime","honey_block","reserved","invisible"})
        if(id.find(fragment)!=id.npos)return false;
    return !id.empty() && id!="air" && id!="unknown" && id!="info_update" && id!="invisible_bedrock";
}
inline bool isSand(std::string_view n){return n=="minecraft:sand" || n=="minecraft:red_sand";}
// Only the main-island -> outer-island route is a block lottery.
inline bool outerGatePair(int x,int y,int z,int ex,int ey,int ez){
    return y>=0 && y<256 && ey>=0 && ey<256 &&
           double(x)*x+double(z)*z<=256.*256 &&
           double(ex)*ex+double(ez)*ez>=512.*512;
}
inline bool acceptsGateInput(int ready,int fresh,int incoming){
    return ready>=0 && ready<=4096 && fresh>=0 && fresh<=4096 &&
           incoming>0 && incoming<=255 && ready+fresh+incoming<=4096;
}
inline bool pairedInstantEffects(uint64_t t1,uint64_t t2,unsigned first,unsigned second){
    return t1==t2 && ((first==6 && second==7) || (first==7 && second==6));
}
// A live transfer may be resumed only after this stroke returned the
// same seed to the piston head. The caller tracks one actor by unique ID.
enum class SandStep { discard, observe, resume };
struct SandStroke {
    char seed=0;
    SandStep step(uint64_t age,std::string_view block,bool onHead,bool waiting,
                  bool atSource,bool transferred,bool loaded){
        if(age>4 || !isSand(block) || !onHead || !waiting || !loaded)return SandStep::discard;
        char type=block=="minecraft:red_sand"?'r':'s';
        if(seed && seed!=type)return SandStep::discard;
        if(atSource){seed=type;return SandStep::observe;}
        return seed==type && transferred?SandStep::resume:SandStep::discard;
    }
};
inline constexpr size_t maxGateQueue=256;
inline bool validSandQueue(std::string_view s){
    return s.size()<=maxGateQueue && s.find_first_not_of("sr")==std::string_view::npos;
}
inline bool queueSand(std::string& queue,bool red){
    if(!enabled(Feature::gatewaySand) || queue.size()>=maxGateQueue)return false;
    queue.push_back(red?'r':'s');
    return true;
}
// Lowercase entries keep the original piston delivery height. Uppercase
// entries carry a gravity block which still has to fall on the End side.
// Separate from gateway cooldown queues. Each character is still the v1
// wire format, so smaller queues from existing worlds need no conversion.
inline constexpr size_t maxEndSandQueue=4096;
inline constexpr size_t endSandBatch=8;
inline bool validEndSandQueue(std::string_view s){
    return s.size()<=maxEndSandQueue && s.find_first_not_of("srSR")==std::string_view::npos;
}
enum class LandingCell { air, sand, blocked };
// Keep loose sand in the first air pocket above the deposit. Leave the
// queue intact if its base is obstructed. The upper limit is exclusive.
template<class CellAt>
inline int looseSandHeight(int base,int limit,CellAt cellAt){
    int y=base;
    while(y<limit && cellAt(y)==LandingCell::sand)++y;
    if(y>=limit || cellAt(y)!=LandingCell::air)return limit;
    for(int i=0;i<2 && y+1<limit && cellAt(y+1)==LandingCell::air;++i)++y;
    return y;
}
inline bool looseEndSand(char c){return c=='S' || c=='R';}
inline bool redEndSand(char c){return c=='r' || c=='R';}
inline bool queueEndSand(std::string& queue,bool red,bool loose=false){
    if(!enabled(Feature::endPortalSand) || queue.size()>=maxEndSandQueue)return false;
    queue.push_back(loose?(red?'R':'S'):(red?'r':'s'));
    return true;
}
enum class EndSandResult { sent, blocked, offline, failed };
struct EndSandFlow {
    uint64_t retry=0;
    EndSandResult status=EndSandResult::sent;
    bool due(std::string const& q,uint64_t now)const{return !q.empty() && now>=retry;}
    template<class Emit>
    size_t drain(std::string& q,uint64_t now,Emit emit){
        if(!due(q,now))return 0;
        // Snapshot this tick's batch. New arrivals during a spawn cannot
        // increase the budget. Commit only the successful prefix, once.
        size_t limit=q.size()<endSandBatch?q.size():endSandBatch;
        size_t n=0;
        for(;n<limit;++n){
            status=emit(char(q[n]));
            if(status!=EndSandResult::sent)break;
        }
        if(n)q.erase(0,n);
        retry=now+(status==EndSandResult::sent?1:status==EndSandResult::offline?5:2);
        return n;
    }
};
inline float difficultyHit(float damage,int difficulty){
    if(!std::isfinite(damage) || damage<=0.f)return damage;
    if(difficulty==0)return 0.f;
    if(difficulty==1)return damage<2.f?damage:damage*.5f+1.f;
    if(difficulty==3)return damage*1.5f;
    return damage;
}
inline bool isFire(std::string_view n){
    return n=="minecraft:campfire" || n=="minecraft:soul_campfire";
}
// On 26.60 the stock low-tier computation stays at -45 even when
// max_cured_discount changes. The high tier tracks completed cures.
inline int correctedDiscount(int low,int high){
    if(low!=-45 || high> -20 || high< -100 || high%20!=0)return low;
    return (high/20)*25;
}
// At ServerLevelTickEvent a simulated chunk has completed at least
// the previous tick. A resident chunk may have stopped ticking long ago.
inline bool exitTicked(uint64_t now,uint64_t last){
    return last!=0 && now>=last && now-last<=1;
}
inline bool rideDimensions(int64_t from,int64_t to){
    return (from==0 && (to==1 || to==2)) || ((from==1 || from==2) && to==0);
}
inline bool isPortalSpawn(std::string_view name) {
    return name=="zombie_pigman" || name=="zombified_piglin";
}
struct ScopedFlag {
    bool& flag;
    bool saved;
    ScopedFlag(bool& f,bool v=true):flag(f),saved(f){ flag=v; }
    ~ScopedFlag(){flag=saved;}
};
}
